enum SaveSlot { MANUAL, AUTOMATIC, MANUAL_BACKUP, AUTOMATIC_BACKUP, SLOT_COUNT };

static const char *SavePath(enum SaveSlot slot)
{
    static const char *suffix[] = {".save", ".auto", ".save.bak", ".auto.bak"};
    static char path[1100];
    snprintf(path, sizeof(path), "%s%s", settingsStorePath(), suffix[slot]);
    return path;
}

static Rectangle SaveRow(int slot)
{
    return (Rectangle){GetScreenWidth() / 2 - 344, GetScreenHeight() / 2 - 124 + slot * 72, 688, 62};
}

static Rectangle ContinueButton(void)
{
    return (Rectangle){16, GetScreenHeight() - 54, 220, 38};
}

static bool Clicked(Rectangle rect)
{
    return IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), rect);
}

static void DrawSavePicker(bool open, const char *labels[], const bool available[])
{
    const Color paper = {248, 240, 223, 255};
    const Color ink = {54, 39, 29, 255};
    if (!open)
    {
        Rectangle button = ContinueButton();
        DrawRectangleRounded(button, 0.2f, 6, paper);
        DrawUiText("Continue game (F6)", button.x + 14, button.y + 9, 19, ink);
        return;
    }
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.65f));
    Rectangle row = SaveRow(0);
    DrawRectangleRounded((Rectangle){row.x - 20, row.y - 74, 728, 410}, 0.05f, 8, paper);
    DrawUiText("Continue local game", row.x, row.y - 54, 28, ink);
    const char *names[] = {"Manual", "Autosave", "Manual backup", "Autosave backup"};
    for (int i = 0; i < SLOT_COUNT; i++)
    {
        row = SaveRow(i);
        bool hover = available[i] && CheckCollisionPointRec(GetMousePosition(), row);
        DrawRectangleRounded(row, 0.12f, 6, Fade(ink, hover ? 0.22f : 0.08f));
        DrawUiText(TextFormat("%d   %s", i + 1, names[i]), row.x + 14, row.y + 19, 18, ink);
        DrawUiText(labels[i], row.x + 214, row.y + 20, 17, ink);
    }
    DrawUiText("Click a save or press 1-4.   Esc to close.   F5 saves during play.", row.x, row.y + 82, 17, ink);
}

static void DescribeSave(int slot, char *label, size_t size, bool *available)
{
    struct LocalSaveInfo info;
    const char *path = SavePath(slot);
    *available = localSaveReadInfo(path, &info);
    if (!*available)
    {
        snprintf(label, size, "%s", FileExists(path) ? "Damaged or incompatible" : "Empty");
        return;
    }
    const char *colors[] = {"Red", "Blue", "Green", "Black"};
    char date[32] = "?";
    struct tm *stamp = localtime(&info.savedAt);
    if (stamp)
    {
        strftime(date, sizeof(date), "%Y-%m-%d %H:%M", stamp);
    }
    snprintf(label, size, "%s   %s %u   %s   %d human / %d AI", date,
             info.setupStep < 0 ? "Turn" : "Setup", info.setupStep < 0 ? info.turn : (unsigned)info.setupStep + 1,
             colors[info.player], info.humans, info.bots);
}

static void RestoreLobbyConfig(struct MainMenuLobbyConfig *config, const struct MatchSession *session)
{
    config->primaryHumanColor = session->localPlayer;
    config->aiDifficulty = AI_DIFFICULTY_EASY;
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        const struct PlayerState *p = &session->map.players[i];
        config->seatControl[i] = p->controlMode;
        if (p->controlMode == PLAYER_CONTROL_AI)
        {
            config->aiDifficulty = p->aiDifficulty;
        }
    }
}
