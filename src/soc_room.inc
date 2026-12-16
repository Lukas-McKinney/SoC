static const char *HostSavePath(bool automatic)
{
    static char path[1100];
    snprintf(path, sizeof(path), "%s.host%s", settingsStorePath(), automatic ? ".auto" : "");
    return path;
}

static bool HandleRoomKeys(struct MatchSession *session)
{
    struct MatchRoom *room = &session->room;
    if (!matchSessionIsNetplay(session))
    {
        return false;
    }
    if (session->isHost && !room->typing && (IsKeyPressed(KEY_F7) || IsKeyPressed(KEY_F8) || IsKeyPressed(KEY_F10)))
    {
        const char *path = HostSavePath(!session->matchStarted && IsKeyPressed(KEY_F10));
        if (IsKeyPressed(KEY_F7) && session->matchStarted)
        {
            uiShowCenteredStatus(matchSessionWriteCheckpoint(session, path) ? "Host checkpoint saved." :
                                 "Finish rolls and trades before saving. Check disk access.", UI_NOTIFICATION_NEUTRAL);
        }
        else if ((IsKeyPressed(KEY_F8) || IsKeyPressed(KEY_F10)) && !session->matchStarted && !matchSessionRestoreCheckpoint(session, path))
        {
            snprintf(session->connectionError, sizeof(session->connectionError), "No matching checkpoint. Check guest identities and game version.");
        }
        return true;
    }
    if (!room->typing && IsKeyPressed(KEY_F3))
    {
        room->muted = !room->muted;
        room->chat[0] = 0;
    }
    if (!room->typing && IsKeyPressed(KEY_F4))
    {
        matchSessionChat(session, "🙂");
    }
    if (!room->typing && session->isHost && session->relayTransport && IsKeyPressed(KEY_F6))
    {
        if (room->gallery)
        {
            netplayDestroy(room->gallery);
            room->gallery = NULL;
            room->galleryConnected = false;
        }
        else
        {
            room->gallery = netplayCreate();
        }
    }
    if (!room->typing && IsKeyPressed(KEY_F5))
    {
        matchSessionTakeover(session);
    }
    if (IsKeyPressed(KEY_F2))
    {
        room->typing = !room->typing;
    }
    if (!room->typing)
    {
        return false;
    }
    size_t length = strlen(room->draft);
    for (int c = GetCharPressed(); c; c = GetCharPressed())
    {
        if (c >= 32 && c <= 126 && length + 1 < sizeof(room->draft))
        {
            room->draft[length++] = (char)c;
            room->draft[length] = 0;
        }
    }
    if (IsKeyPressed(KEY_BACKSPACE) && length)
    {
        room->draft[length - 1] = 0;
    }
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER))
    {
        if (IsKeyPressed(KEY_ENTER))
        {
            matchSessionChat(session, room->draft);
        }
        room->draft[0] = 0;
        room->typing = false;
    }
    return true;
}

static void DrawRoomStatus(const struct MatchSession *session, bool lobby)
{
    const struct MatchRoom *room = &session->room;
    char link[96];
    netplayDescribeLink(session->netplay, link, sizeof(link));
    if (session->reconnectAttemptAtSeconds >= 0)
    {
        snprintf(link, sizeof(link), "Host offline / retry %d in %.0fs", session->reconnectAttempts + 1,
                 session->reconnectAttemptAtSeconds - netplaySeconds());
    }
    else if (session->connectionStatus == MATCH_CONNECTION_ERROR)
    {
        snprintf(link, sizeof(link), "%s", session->connectionError);
    }
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (room->takeoverAt[i] > 0)
        {
            double remaining = room->takeoverAt[i] - netplaySeconds();
            snprintf(link, sizeof(link), remaining > 0 ? "%s offline / AI in %.0fs" : "%s offline / F5 for AI",
                     locPlayerName(i), remaining);
            break;
        }
    }
    if (session->isHost && session->relayTransport && lobby)
    {
        DrawUiText(room->gallery ? (netplayIsConnected(room->gallery) ? "F6 Spectators on" : "Spectator relay pending") : "F6 Allow spectators",
                   GetScreenWidth() / 2 + 114, GetScreenHeight() / 2 - 189, 14, GRAY);
    }
    const int width = lobby ? 740 : 500;
    if (room->watching && session->ready)
    {
        snprintf(link, sizeof(link), "Spectating");
    }
    const int x = (GetScreenWidth() - width) / 2;
    const int y = lobby ? GetScreenHeight() / 2 + 277 : (int)(GetPlayerPanelBounds().height * 0.32f);
    const bool message = room->typing || (!room->muted && room->chat[0]);
    DrawRectangle(x, y, width, message ? 50 : 25, Fade(BLACK, 0.86f));
    BeginScissorMode(x, y, width, 50);
    DrawUiText(TextFormat("%s   F2 Chat   F3 %s   F4 Smile", link, room->muted ? "Unmute" : "Mute"), x + 8, y + 5, 14, RAYWHITE);
    if (message)
    {
        char line[132];
        snprintf(line, sizeof(line), "%s", room->typing ? TextFormat("> %s_", room->draft) : room->chat);
        char *smile = strstr(line, "🙂");
        if (smile)
        {
            *smile = 0;
        }
        int start = x + 8;
        int length = MeasureUiText(line, 16);
        if (length > width - 40)
        {
            start = x + width - 32 - length;
        }
        DrawUiText(line, start, y + 27, 16, RAYWHITE);
        if (smile)
        {
            int cx = start + length + 12;
            DrawCircle(cx, y + 35, 10, GOLD);
            DrawCircle(cx - 3, y + 32, 1, BLACK);
            DrawCircle(cx + 3, y + 32, 1, BLACK);
            DrawRing((Vector2){cx, y + 35}, 4, 6, 20, 160, 12, BLACK);
        }
    }
    EndScissorMode();
}
