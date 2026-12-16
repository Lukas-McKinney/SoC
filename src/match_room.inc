// Room messages consist of a one-byte opcode followed by explicit byte fields.
enum RoomMessage
{
    ROOM_JOIN = 1, ROOM_WATCH, ROOM_READY, ROOM_COLOR, ROOM_CHAT, ROOM_BOARD, ROOM_DENIED
};

static bool token_present(const unsigned char token[16])
{
    static const unsigned char empty[16];
    return memcmp(token, empty, sizeof(empty)) != 0;
}

static void join_room(struct MatchSession *session)
{
    struct MatchRoom *room = &session->room;
    unsigned char request[49] = {ROOM_JOIN};
    if (room->watching)
    {
        request[0] = ROOM_WATCH;
        netplayQueueRoom(session->netplay, 0, request, 1);
        return;
    }
    if (!token_present(room->token))
    {
#ifdef _WIN32
        if (BCryptGenRandom(NULL, room->token, sizeof(room->token), BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
#else
        if (RAND_bytes(room->token, sizeof(room->token)) != 1)
#endif
        {
            set_connection_error(session, "Could not create a private seat key");
            return;
        }
    }
    memcpy(request + 1, room->token, 16);
    snprintf((char *)request + 17, 32, "%s", uiGetProfileName());
    netplayQueueRoom(session->netplay, 0, request, sizeof(request));
}

static void room_changed(struct MatchSession *session)
{
    memset(session->room.confirmed, 0, sizeof(session->room.confirmed));
    session->room.revision++;
    broadcast_lobby_state(session);
}

static bool room_confirmed(const struct MatchSession *session)
{
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (session->map.players[i].controlMode == PLAYER_CONTROL_HUMAN &&
            (!session->room.confirmed[i] ||
             (i != session->localPlayer && session->remotePeerForPlayer[i] < 0)))
        {
            return false;
        }
    }
    return true;
}

static bool confirm_player(struct MatchSession *session, int player)
{
    if (player < 0 || player >= MAX_PLAYERS || (session->matchStarted && !gameHasWinner(&session->map)))
    {
        return false;
    }
    session->room.confirmed[player] ^= 1;
    broadcast_lobby_state(session);
    if (session->matchStarted && room_confirmed(session) && matchSessionRestartNetplayMatch(session))
    {
        session->pendingUiResetForMatchInit = true;
    }
    return true;
}

bool matchSessionToggleReady(struct MatchSession *session)
{
    if (!session || session->room.watching || !session->ready || session->localPlayer == PLAYER_NONE)
    {
        return false;
    }
    uint32_t rev = session->room.revision;
    unsigned char request[] = {ROOM_READY, rev >> 24, rev >> 16, rev >> 8, rev};
    return session->isHost ? confirm_player(session, session->localPlayer)
                           : netplayQueueRoom(session->netplay, 0, request, sizeof(request));
}

static bool change_color(struct MatchSession *session, int from, int to)
{
    if (session->matchStarted || from < 0 || to < 0 || to >= MAX_PLAYERS || from == to ||
        session->remotePeerForPlayer[to] >= 0 || to == session->localPlayer)
    {
        return false;
    }
    struct MatchRoom *room = &session->room;
    const int peer = session->remotePeerForPlayer[from];
    session->map.players[from].controlMode = session->map.players[to].controlMode;
    session->map.players[from].aiDifficulty = session->map.players[to].aiDifficulty;
    session->map.players[to].controlMode = PLAYER_CONTROL_HUMAN;
    session->seatAuthority[to] = session->seatAuthority[from];
    session->seatAuthority[from] = session->map.players[from].controlMode == PLAYER_CONTROL_HUMAN ? MATCH_SEAT_REMOTE : MATCH_SEAT_AI;
    session->remotePeerForPlayer[to] = peer;
    session->remotePeerForPlayer[from] = -1;
    memcpy(room->names[to], room->names[from], 32);
    room->names[from][0] = 0;
    memcpy(room->owners[to], room->owners[from], 16);
    memset(room->owners[from], 0, 16);
    if (peer < 0)
    {
        session->localPlayer = to;
    }
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (session->remotePeerForPlayer[i] >= 0)
        {
            send_hello_to_peer(session, session->remotePeerForPlayer[i], i);
        }
    }
    room_changed(session);
    return true;
}

bool matchSessionChooseColor(struct MatchSession *session, enum PlayerType color)
{
    if (!session || session->room.watching || session->matchStarted || color < 0 || color >= MAX_PLAYERS)
    {
        return false;
    }
    unsigned char request[] = {ROOM_COLOR, color};
    return session->isHost ? change_color(session, session->localPlayer, color)
                           : netplayQueueRoom(session->netplay, 0, request, sizeof(request));
}

static bool relay_chat(struct MatchSession *session, const char *name, const char *text)
{
    unsigned char message[129] = {ROOM_CHAT};
    snprintf((char *)message + 1, 128, "%.31s: %.79s", name, text);
    if (!session->room.muted)
    {
        memcpy(session->room.chat, message + 1, 128);
    }
    if (session->room.galleryConnected)
    {
        netplayQueueRoom(session->room.gallery, 0, message, sizeof(message));
    }
    return netplayQueueRoom(session->netplay, -1, message, sizeof(message));
}

bool matchSessionChat(struct MatchSession *session, const char *text)
{
    if (!session || !text || !*text || !session->ready)
    {
        return false;
    }
    unsigned char request[81] = {ROOM_CHAT};
    snprintf((char *)request + 1, 80, "%s", text);
    return session->isHost ? relay_chat(session, uiGetProfileName(), text)
                           : netplayQueueRoom(session->netplay, 0, request, sizeof(request));
}

// This allowlist is intentionally independent of the private snapshot format.
struct PublicBoard
{
    unsigned char opcode, turn, phase, dice, thief, winner;
    unsigned char terrain[MAX_TILES], numbers[MAX_TILES];
    unsigned char roads[MAX_TILES][6], buildings[MAX_TILES][6];
};

static void publish_board(struct MatchSession *session)
{
    const struct Map *map = &session->map;
    struct MatchRoom *room = &session->room;
    if (!session->isHost || !session->matchStarted ||
        (!room->publicDirty && room->publicHash == session->stateHash))
    {
        return;
    }
    struct PublicBoard board = { .opcode = ROOM_BOARD, .turn = map->currentPlayer,
        .phase = map->phase, .dice = map->lastDiceRoll, .thief = map->thiefTileId, .winner = map->winner + 1 };
    for (int i = 0; i < MAX_TILES; i++)
    {
        const struct Tile *tile = &map->tiles[i];
        board.terrain[i] = tile->type;
        board.numbers[i] = tile->diceNumber;
        for (int j = 0; j < 6; j++)
        {
            board.roads[i][j] = tile->sides[j].isset ? tile->sides[j].player + 1 : 0;
            board.buildings[i][j] = tile->corners[j].structure * 8 + tile->corners[j].owner + 1;
        }
    }
    room->publicDirty = room->galleryConnected &&
        !netplayQueueRoom(room->gallery, 0, &board, sizeof(board));
    room->publicHash = session->stateHash;
    for (int i = 0; i < NETPLAY_MAX_HOST_REMOTE_PLAYERS; i++)
    {
        if (room->spectators[i] && !netplayQueueRoom(session->netplay, i, &board, sizeof(board)))
        {
            room->publicDirty = true;
        }
    }
}

static void receive_board(struct MatchSession *session, const struct PublicBoard *board)
{
    if (!session->room.watching || board->turn >= MAX_PLAYERS || board->winner > MAX_PLAYERS ||
        board->thief >= MAX_TILES || board->phase > GAME_PHASE_GAME_OVER)
    {
        return;
    }
    struct Map map = {0};
    map.currentPlayer = board->turn;
    map.phase = board->phase;
    map.lastDiceRoll = board->dice;
    map.thiefTileId = board->thief;
    map.winner = board->winner - 1;
    map.largestArmyOwner = map.longestRoadOwner = PLAYER_NONE;
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        map.players[i].type = i;
        map.players[i].controlMode = session->map.players[i].controlMode;
    }
    for (int i = 0; i < MAX_TILES; i++)
    {
        struct Tile *tile = &map.tiles[i];
        if (board->terrain[i] > TILE_DESERT || board->numbers[i] > 12)
        {
            return;
        }
        tile->id = i;
        tile->type = board->terrain[i];
        tile->diceNumber = board->numbers[i];
        for (int j = 0; j < 6; j++)
        {
            int building = board->buildings[i][j];
            int road = board->roads[i][j];
            if (road > MAX_PLAYERS || building % 8 > MAX_PLAYERS || building / 8 > STRUCTURE_CITY)
            {
                return;
            }
            tile->sides[j] = (struct Side){j, road != 0, road - 1};
            tile->corners[j] = (struct Corner){j, building / 8, building % 8 - 1};
        }
    }
    session->pendingUiResetForMatchInit = !session->matchStarted ||
        (session->map.phase == GAME_PHASE_GAME_OVER && map.phase == GAME_PHASE_SETUP);
    session->map = map;
    session->matchStarted = true;
    session->ready = true;
}

static void accept_join(struct MatchSession *session, int peer, const unsigned char *request)
{
    struct MatchRoom *room = &session->room;
    int player = PLAYER_NONE;
    if (!token_present(request + 1))
    {
        return;
    }
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (memcmp(room->owners[i], request + 1, 16) == 0)
        {
            if (session->remotePeerForPlayer[i] >= 0)
            {
                return;
            }
            player = i;
            break;
        }
    }
    if (player == PLAYER_NONE && !session->matchStarted)
    {
        player = assign_remote_player_to_peer(session, peer);
    }
    if (player == PLAYER_NONE)
    {
        const unsigned char denied = ROOM_DENIED;
        netplayQueueRoom(session->netplay, peer, &denied, 1);
        return;
    }
    // Called between game actions, before the next AI decision.
    session->seatAuthority[player] = MATCH_SEAT_REMOTE;
    session->map.players[player].controlMode = PLAYER_CONTROL_HUMAN;
    session->remotePeerForPlayer[player] = peer;
    room->takeoverAt[player] = 0;
    memcpy(room->owners[player], request + 1, 16);
    snprintf(room->names[player], 32, "%.31s", (const char *)request + 17);
    room->revision++;
    memset(room->confirmed, 0, sizeof(room->confirmed));
    session->connectionStatus = MATCH_CONNECTION_CONNECTED;
    session->ready = true;
    clear_connection_error(session);
    netplayAllowGame(session->netplay, peer, true);
    matchSessionRefreshStateHash(session);
    sync_state_to_connected_peer(session, peer, player);
    if (session->matchStarted)
    {
        tradeSync(session);
    }
}

static void handle_room(struct MatchSession *session, const struct NetplayEvent *event)
{
    const unsigned char *data = event->payload;
    const size_t size = event->payloadSize;
    const int peer = event->peerId;
    struct MatchRoom *room = &session->room;
    if (!session->isHost)
    {
        tradeReceive(session, PLAYER_NONE, data, size);
        if (data[0] == ROOM_CHAT && size == 129 && !room->muted)
        {
            snprintf(room->chat, sizeof(room->chat), "%.127s", (const char *)data + 1);
        }
        else if (data[0] == ROOM_BOARD && size == sizeof(struct PublicBoard))
        {
            struct PublicBoard board;
            memcpy(&board, data, size);
            receive_board(session, &board);
        }
        else if (data[0] == ROOM_DENIED)
        {
            set_connection_error(session, "No available seat. Join as a spectator.");
            session->connectionStatus = MATCH_CONNECTION_ERROR;
        }
        return;
    }
    if (peer < 0 || peer >= NETPLAY_MAX_HOST_REMOTE_PLAYERS)
    {
        return;
    }
    int player = find_assigned_remote_player_for_peer(session, peer);
    if (player == PLAYER_NONE && !room->spectators[peer])
    {
        if (data[0] == ROOM_WATCH && size == 1)
        {
            room->spectators[peer] = true;
            room->publicDirty = true;
            send_lobby_state_to_peer(session, peer);
        }
        else if (data[0] == ROOM_JOIN && size == 49)
        {
            accept_join(session, peer, data);
        }
        return;
    }
    tradeReceive(session, player, data, size);
    if (data[0] == ROOM_CHAT && size == 81)
    {
        relay_chat(session, player == PLAYER_NONE ? "Spectator" : room->names[player], (const char *)data + 1);
    }
    else if (player != PLAYER_NONE && data[0] == ROOM_READY && size == 5)
    {
        uint32_t rev = ((uint32_t)data[1] << 24) | (data[2] << 16) | (data[3] << 8) | data[4];
        if (rev == room->revision)
        {
            confirm_player(session, player);
        }
    }
    else if (player != PLAYER_NONE && data[0] == ROOM_COLOR && size == 2)
    {
        change_color(session, player, data[1]);
    }
}

bool matchSessionTakeover(struct MatchSession *session)
{
    if (!session || !session->isHost || !session->matchStarted || session->pendingTradeOfferActive)
    {
        return false;
    }
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (session->room.takeoverAt[i] > 0 && netplaySeconds() >= session->room.takeoverAt[i])
        {
            session->room.takeoverAt[i] = 0;
            session->seatAuthority[i] = MATCH_SEAT_AI;
            session->map.players[i].controlMode = PLAYER_CONTROL_AI;
            session->ready = true;
            matchSessionRefreshStateHash(session);
            broadcast_host_snapshot(session);
            return true;
        }
    }
    return false;
}

// The relay pairs sockets. A separate pair carries only public spectator traffic.
static void spectator_code(char code[32], const char *room)
{
    // Include all characters even for custom room names at the length limit.
    uint64_t hash = UINT64_C(14695981039346656037);
    for (const unsigned char *p = (const unsigned char *)room; *p; p++)
    {
        hash = (hash ^ *p) * UINT64_C(1099511628211);
    }
    snprintf(code, 32, "watch-%016llx", (unsigned long long)hash);
}

static void update_gallery(struct MatchSession *session)
{
    struct MatchRoom *room = &session->room;
    if (!session->isHost || !session->relayTransport || !room->gallery)
    {
        return;
    }
    if (!netplayIsConnected(room->gallery))
    {
        if (netplaySeconds() < room->galleryRetryAt)
        {
            return;
        }
        char code[32];
        spectator_code(code, session->relayRoomCode);
        room->galleryRetryAt = netplaySeconds() + 5;
        room->galleryConnected = false;
        if (!netplayStartRelayHost(room->gallery, session->reconnectHost, session->relayServerPort, code))
        {
            return;
        }
    }
    netplayUpdate(room->gallery);
    struct NetplayEvent event;
    while (netplayPollEvent(room->gallery, &event))
    {
        if (event.type == NETPLAY_EVENT_DISCONNECTED)
        {
            room->galleryConnected = false;
        }
        else if (event.type == NETPLAY_EVENT_ROOM && event.payloadSize == 1 && event.payload[0] == ROOM_WATCH)
        {
            struct NetplayLobbyStateInfo info;
            build_lobby_state_info(session, &info);
            netplayQueueLobbyState(room->gallery, &info);
            room->galleryConnected = true;
            room->publicDirty = true;
        }
        else if (room->galleryConnected && event.type == NETPLAY_EVENT_ROOM &&
                 event.payloadSize == 81 && event.payload[0] == ROOM_CHAT)
        {
            relay_chat(session, "Spectator", (const char *)event.payload + 1);
        }
    }
}
