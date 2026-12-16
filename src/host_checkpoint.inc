// One private, same-build host checkpoint. Pending offers are never committed here.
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

static uint32_t checkpoint_checksum(const struct HostCheckpoint *save)
{
    const unsigned char *bytes = (const unsigned char *)save;
    uint32_t hash = 2166136261u;
    for (size_t i = offsetof(struct HostCheckpoint, host); i < sizeof(*save); i++)
    {
        hash = (hash ^ bytes[i]) * 16777619u;
    }
    return hash;
}

bool matchSessionWriteCheckpoint(const struct MatchSession *session, const char *path)
{
    if (!session || !path || session->networkMode != MATCH_NETWORK_PRIVATE_HOST ||
        !session->matchStarted || session->pendingTradeOfferActive || session->localPlayer < 0)
    {
        return false;
    }
    struct HostCheckpoint save = { .magic = "SoCHost", .version = NETPLAY_PROTOCOL_VERSION };
    save.host = session->localPlayer;
    save.map = session->map;
    save.map.turnStartTime = 0;
    memcpy(save.names, session->room.names, sizeof(save.names));
    memcpy(save.owners, session->room.owners, sizeof(save.owners));
    save.checksum = checkpoint_checksum(&save);

    char temp[1100];
    if (snprintf(temp, sizeof(temp), "%s.tmp", path) >= (int)sizeof(temp))
    {
        return false;
    }
#ifdef _WIN32
    FILE *file = fopen(temp, "wbx");
#else
    int fd = open(temp, O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (fd < 0)
    {
        return false;
    }
    FILE *file = fdopen(fd, "wb");
    if (!file)
    {
        close(fd);
        remove(temp);
        return false;
    }
#endif
    if (!file)
    {
        return false;
    }
    bool written = fwrite(&save, sizeof(save), 1, file) == 1;
    written = fclose(file) == 0 && written;
#ifdef _WIN32
    written = written && MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING);
#else
    written = written && rename(temp, path) == 0;
#endif
    if (!written)
    {
        remove(temp);
    }
    return written;
}

bool matchSessionRestoreCheckpoint(struct MatchSession *session, const char *path)
{
    if (!session || !path || session->networkMode != MATCH_NETWORK_PRIVATE_HOST || session->matchStarted)
    {
        return false;
    }
    FILE *file = fopen(path, "rb");
    if (!file)
    {
        return false;
    }
    struct HostCheckpoint save;
    bool valid = fread(&save, sizeof(save), 1, file) == 1 && fgetc(file) == EOF;
    fclose(file);
    if (!valid || memcmp(save.magic, "SoCHost", 8) || save.version != NETPLAY_PROTOCOL_VERSION ||
        save.checksum != checkpoint_checksum(&save) || save.host >= MAX_PLAYERS ||
        save.map.currentPlayer < 0 || save.map.currentPlayer >= MAX_PLAYERS)
    {
        return false;
    }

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

    session->layoutAvailable = false;
    session->map = save.map;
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
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (peers[i] >= 0)
        {
            send_hello_to_peer(session, peers[i], i);
        }
    }
    room_changed(session);
    broadcast_host_snapshot(session);
    return true;
}
