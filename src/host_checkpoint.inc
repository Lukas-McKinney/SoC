// Keep the v0.2.0 prefix readable. Pending offers are never committed here.
struct HostCheckpoint
{
    char magic[8];
    uint32_t version;
    uint32_t checksum;
    unsigned char host;
    char names[MAX_PLAYERS][32];
    unsigned char owners[MAX_PLAYERS][16];
    struct Map map;
};

struct HostSave
{
    struct HostCheckpoint board;
    uint32_t privateRandom;
    uint32_t generator;
    uint32_t seed;
    uint8_t preset, fallback, fixedLayout, layoutAvailable;
    _Alignas(8) struct TradeMarket market;
};

static uint32_t checkpoint_checksum(const struct HostSave *save, size_t size)
{
    const unsigned char *bytes = (const unsigned char *)save;
    uint32_t hash = 2166136261u;
    for (size_t i = offsetof(struct HostCheckpoint, host); i < size; i++)
    {
        hash = (hash ^ bytes[i]) * 16777619u;
    }
    return hash;
}

static bool read_checkpoint(const char *path, struct HostSave *data)
{
    FILE *file = fopen(path, "rb");
    if (!file)
    {
        return false;
    }
    memset(data, 0, sizeof(*data));
    size_t size = fread(data, 1, sizeof(*data), file);
    bool exact = fgetc(file) == EOF && !ferror(file);
    fclose(file);
    const struct HostCheckpoint *board = &data->board;
    bool legacy = size == sizeof(*board) && !memcmp(board->magic, "SoCHost", 8);
    bool current = (size == sizeof(*data) || size == offsetof(struct HostSave, market)) &&
                   !data->market.active && tradeMarketValid(&data->market) && !memcmp(board->magic, "SoCHst2", 8) &&
                   data->generator == BOARD_GENERATOR_VERSION && data->preset <= BOARD_BALANCED;
    if (!exact || (!legacy && !current) || (board->version != 5 && board->version != NETPLAY_PROTOCOL_VERSION) ||
        board->checksum != checkpoint_checksum(data, size) || board->host >= MAX_PLAYERS ||
        !gameIsPlayerActive(&board->map, board->map.currentPlayer) ||
        board->map.players[board->host].controlMode != PLAYER_CONTROL_HUMAN ||
        board->map.developmentDeckCount < 0 || board->map.developmentDeckCount > DEVELOPMENT_DECK_SIZE ||
        board->map.thiefTileId < 0 || board->map.thiefTileId >= MAX_TILES)
    {
        return false;
    }
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (!memchr(board->names[i], 0, sizeof(board->names[i])) ||
            (i == board->host && token_present(board->owners[i])) ||
            (i != board->host && board->map.players[i].controlMode == PLAYER_CONTROL_HUMAN &&
             !token_present(board->owners[i])))
        {
            return false;
        }
    }
    return true;
}

static bool validate_host_file(const char *path, const void *expected)
{
    struct HostSave check;
    return read_checkpoint(path, &check) && !memcmp(&check, expected, sizeof(check));
}

bool matchSessionWriteCheckpoint(const struct MatchSession *session, const char *path)
{
    if (!session || !path || session->networkMode != MATCH_NETWORK_PRIVATE_HOST ||
        !session->matchStarted || session->pendingTradeOfferActive || session->market.active || session->localPlayer < 0 ||
        session->localPlayer >= MAX_PLAYERS || uiIsDiceRolling())
    {
        return false;
    }
    struct HostSave data = {
        .board = {.magic = "SoCHst2", .version = NETPLAY_PROTOCOL_VERSION, .host = session->localPlayer},
        .privateRandom = session->privateRandom, .generator = BOARD_GENERATOR_VERSION,
        .seed = session->layout.seed, .preset = session->layout.preset,
        .fallback = session->layout.usedFallback, .fixedLayout = session->fixedLayout,
        .layoutAvailable = session->layoutAvailable
    };
    data.market = session->market;
    data.board.map = session->map;
    data.board.map.turnStartTime = 0;
    memcpy(data.board.names, session->room.names, sizeof(data.board.names));
    memcpy(data.board.owners, session->room.owners, sizeof(data.board.owners));
    data.board.checksum = checkpoint_checksum(&data, sizeof(data));
    return saveFileReplace(path, &data, sizeof(data), validate_host_file);
}

bool matchSessionAutosaveHost(struct MatchSession *session, const char *path)
{
    if (!session || session->networkMode != MATCH_NETWORK_PRIVATE_HOST || !session->matchStarted)
    {
        return false;
    }
    if (session->market.active || session->pendingTradeOfferActive || uiIsDiceRolling() || gameHasWinner(&session->map) ||
        session->stateHash == session->room.checkpointHash)
    {
        return true;
    }
    // On failure warn once, then retry on the next change.
    session->room.checkpointHash = session->stateHash;
    return matchSessionWriteCheckpoint(session, path);
}

bool matchSessionRestoreCheckpoint(struct MatchSession *session, const char *path)
{
    struct HostSave data;
    if (!session || !path || session->networkMode != MATCH_NETWORK_PRIVATE_HOST || session->matchStarted ||
        !read_checkpoint(path, &data) || (!data.generator && !random_seed(&data.privateRandom)))
    {
        return false;
    }
    const struct HostCheckpoint save = data.board;

    // Reconcile already connected guests by token, regardless of lobby color.
    int peers[MAX_PLAYERS];
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        peers[i] = -1;
    }
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (session->remotePeerForPlayer[i] < 0)
        {
            continue;
        }
        int seat = 0;
        while (seat < MAX_PLAYERS && memcmp(save.owners[seat], session->room.owners[i], 16))
        {
            seat++;
        }
        if (seat == MAX_PLAYERS || !token_present(save.owners[seat]))
        {
            return false;
        }
        peers[seat] = session->remotePeerForPlayer[i];
    }

    session->layoutAvailable = data.layoutAvailable;
    session->fixedLayout = data.fixedLayout;
    session->layout = (struct BoardLayout){data.seed, data.preset, data.fallback};
    session->privateRandom = data.privateRandom;
    session->map = save.map;
    session->market = data.market;
    session->localPlayer = save.host;
    memcpy(session->room.names, save.names, sizeof(save.names));
    memcpy(session->room.owners, save.owners, sizeof(save.owners));
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        session->remotePeerForPlayer[i] = peers[i];
        if (peers[i] >= 0)
        {
            session->map.players[i].controlMode = PLAYER_CONTROL_HUMAN;
        }
        session->seatAuthority[i] = i == save.host ? MATCH_SEAT_LOCAL :
            session->map.players[i].controlMode == PLAYER_CONTROL_HUMAN ? MATCH_SEAT_REMOTE : MATCH_SEAT_AI;
        if (session->seatAuthority[i] == MATCH_SEAT_REMOTE && peers[i] < 0)
        {
            session->room.takeoverAt[i] = netplaySeconds() + 30;
        }
    }
    session->matchStarted = true;
    session->ready = true;
    session->room.publicDirty = true;
    matchSessionRefreshStateHash(session);
    session->room.checkpointHash = session->stateHash;
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (peers[i] >= 0)
        {
            send_hello_to_peer(session, peers[i], i);
        }
    }
    room_changed(session);
    broadcast_host_snapshot(session);
    tradeSync(session);
    return true;
}
