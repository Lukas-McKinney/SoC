#include "turn_controls.h"
#include "game_logic.h"
#include "game_audio.h"
#include "renderer_ui.h"
#include "settings_store.h"
#include "ui_state.h"

#include <string.h>

struct TurnControls gTurnControls = DEFAULT_TURN_CONTROLS;
static bool *const toggles[] = {&gTurnControls.autoRoll, &gTurnControls.reminders, &gTurnControls.reduceMotion};
enum { CONTROL_COUNT = SHORTCUT_COUNT + sizeof(toggles) / sizeof(toggles[0]) };
enum PanelTab { TAB_TURN, TAB_DISPLAY, TAB_AUDIO, TAB_COUNT };
static enum PanelTab gTab;
static bool gPanel;
static int gBinding = -1;
static enum PlayerType gActor = PLAYER_NONE;
static double gRollAt = -1;
static double gRemindAt = -1;
static bool gReminder;
static bool gDismissed;

bool turnKeysValid(const char *keys)
{
    if (!keys || strlen(keys) != SHORTCUT_COUNT)
    {
        return false;
    }
    for (int i = 0; i < SHORTCUT_COUNT; i++)
    {
        if (keys[i] < 'A' || keys[i] > 'Z' || strchr(keys + i + 1, keys[i]))
        {
            return false;
        }
    }
    return true;
}

bool turnShortcutPressed(enum TurnShortcut shortcut)
{
    const int alternate[] = {KEY_ONE, KEY_TWO, KEY_THREE, KEY_ENTER};
    const struct MatchSession *session = matchSessionGetActive();
    return !gPanel && !uiIsSettingsMenuOpen() && !(session && session->room.typing) &&
           !IsKeyDown(KEY_LEFT_CONTROL) && !IsKeyDown(KEY_RIGHT_CONTROL) &&
           !IsKeyDown(KEY_LEFT_SUPER) && !IsKeyDown(KEY_RIGHT_SUPER) &&
           (IsKeyPressed(gTurnControls.keys[shortcut]) || IsKeyPressed(alternate[shortcut]));
}

void turnControlsReset(void)
{
    gPanel = gReminder = gDismissed = false;
    gActor = PLAYER_NONE;
    gBinding = -1;
    gRollAt = gRemindAt = -1;
}

bool turnControlsOpen(void)
{
    return gPanel;
}

static Rectangle control_row(int index)
{
    return (Rectangle){GetScreenWidth() / 2 - 206, GetScreenHeight() / 2 - 150 + 42 * index, 412, 37};
}

static Rectangle tab_bounds(int index)
{
    return (Rectangle){GetScreenWidth() / 2 - 250 + 168 * index, GetScreenHeight() / 2 - 204, 164, 40};
}

static Rectangle panel_body(void)
{
    return (Rectangle){GetScreenWidth() / 2 - 250, GetScreenHeight() / 2 - 150, 500, 350};
}

static void display_click(Vector2 mouse)
{
    if (CheckCollisionPointRec(mouse, control_row(0)))
    {
        gTurnControls.boardTheme = (gTurnControls.boardTheme + 1) % 5;
    }
    else if (CheckCollisionPointRec(mouse, control_row(1)))
    {
        gTurnControls.textPercent = gTurnControls.textPercent == 120 ? 100 : gTurnControls.textPercent + 10;
    }
    else if (CheckCollisionPointRec(mouse, control_row(2)))
    {
        gTurnControls.lowEffects = !gTurnControls.lowEffects;
    }
    else if (CheckCollisionPointRec(mouse, control_row(3)))
    {
        gTurnControls.reduceMotion = !gTurnControls.reduceMotion;
    }
}

bool turnControlsHandlePanel(const struct MatchSession *session)
{
    if (session->room.typing || uiNeedsHandoff(session) || uiIsSettingsMenuOpen() ||
        gameHasPendingDiscards(&session->map) || gameHasWinner(&session->map))
    {
        gPanel = false;
        return false;
    }
    if (gPanel && (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_F1)))
    {
        gPanel = false;
        if (!settingsStoreSaveCurrent())
        {
            uiShowCenteredWarning("Could not save settings.");
        }
        return true;
    }
    if (!gPanel && (IsKeyPressed(KEY_F1) ||
        (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), GetControlsButtonBounds()))))
    {
        gPanel = true;
        gTab = TAB_TURN;
        gBinding = -1;
        gRollAt = -1;
        return true;
    }
    if (!gPanel)
    {
        return false;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        const Vector2 mouse = GetMousePosition();
        for (int i = 0; i < TAB_COUNT; i++)
        {
            if (CheckCollisionPointRec(mouse, tab_bounds(i)))
            {
                gTab = (enum PanelTab)i;
                gBinding = -1;
                return true;
            }
        }
        if (gTab == TAB_DISPLAY)
        {
            display_click(mouse);
        }
        for (int i = 0; gTab == TAB_TURN && i < CONTROL_COUNT; i++)
        {
            if (!CheckCollisionPointRec(GetMousePosition(), control_row(i)))
            {
                continue;
            }
            gBinding = i < SHORTCUT_COUNT ? i : -1;
            if (i >= SHORTCUT_COUNT)
            {
                bool *toggle = toggles[i - SHORTCUT_COUNT];
                *toggle = !*toggle;
            }
        }
    }
    if (gTab == TAB_AUDIO)
    {
        gameAudioPanel(panel_body(), false);
    }
    if (gBinding >= 0)
    {
        for (int key = KEY_A; key <= KEY_Z; key++)
        {
            if (IsKeyPressed(key))
            {
                char *other = strchr(gTurnControls.keys, key);
                if (other)
                {
                    *other = gTurnControls.keys[gBinding];
                }
                gTurnControls.keys[gBinding] = key;
                gBinding = -1;
                break;
            }
        }
    }
    return true;
}

void turnControlsDraw(void)
{
    const char *names[] = {"Build", "Player trade", "Water trade", "Roll dice", "Automatic rolls", "End-turn reminders", "Reduce motion"};
    const Rectangle first = control_row(0);
    const Color ink = {54, 39, 29, 255};
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.6f));
    const Rectangle body = panel_body();
    DrawRectangleRounded((Rectangle){body.x - 20, body.y - 72, 540, 468}, 0.06f, 8, (Color){248, 240, 223, 255});
    const char *tabs[] = {"Turn controls", "Display", "Audio"};
    for (int i = 0; i < TAB_COUNT; i++)
    {
        const Rectangle tab = tab_bounds(i);
        const bool selected = (enum PanelTab)i == gTab;
        DrawRectangleRounded(tab, 0.15f, 6, selected ? ink : Fade(ink, 0.08f));
        DrawUiText(tabs[i], tab.x + (tab.width - MeasureUiText(tabs[i], 20)) / 2, tab.y + 9, 20, selected ? WHITE : ink);
    }
    DrawUiText("F1 or Esc saves and closes.", first.x, first.y + 360, 16, ink);
    if (gTab == TAB_AUDIO)
    {
        gameAudioPanel(body, true);
        return;
    }
    if (gTab == TAB_DISPLAY)
    {
        const char *themes[] = {"Classic", "Medieval", "Winter", "Desert", "Fantasy"};
        const char *labels[] = {"Board theme", "Game text", "Low effects", "Reduce motion"};
        const char *values[] = {themes[gTurnControls.boardTheme], TextFormat("%d%%", gTurnControls.textPercent),
                                gTurnControls.lowEffects ? "On" : "Off", gTurnControls.reduceMotion ? "On" : "Off"};
        for (int i = 0; i < 4; i++)
        {
            const Rectangle row = control_row(i);
            DrawRectangleRounded(row, 0.15f, 6, Fade(ink, CheckCollisionPointRec(GetMousePosition(), row) ? 0.16f : 0.08f));
            DrawUiText(labels[i], row.x + 12, row.y + 8, 20, ink);
            DrawUiText(values[i], row.x + row.width - 12 - MeasureUiText(values[i], 20), row.y + 8, 20, ink);
        }
        DrawUiText("Click a row to change its setting.", first.x, first.y + 180, 17, ink);
        DrawUiText("Low effects hides extra scenery and shadows.", first.x, first.y + 212, 17, ink);
        DrawUiText("Reduce motion keeps the board still.", first.x, first.y + 238, 17, ink);
        DrawUiText("Sample game text", first.x, first.y + 290, 20 * gTurnControls.textPercent / 100, ink);
        return;
    }
    for (int i = 0; i < CONTROL_COUNT; i++)
    {
        const Rectangle row = control_row(i);
        const char *value = i < SHORTCUT_COUNT ? TextFormat("%c", gTurnControls.keys[i]) :
            *toggles[i - SHORTCUT_COUNT] ? "On" : "Off";
        const bool hover = CheckCollisionPointRec(GetMousePosition(), row);
        DrawRectangleRounded(row, 0.15f, 6, Fade(ink, gBinding == i ? 0.24f : hover ? 0.16f : 0.08f));
        DrawUiText(names[i], row.x + 12, row.y + 8, 20, ink);
        DrawUiText(gBinding == i ? "A-Z" : value, row.x + 352, row.y + 8, 20, ink);
    }
    DrawUiText("Click a shortcut, then press a letter to bind it.", first.x, first.y + 300, 16, ink);
    DrawUiText("Auto-roll waits if you can play a Knight.", first.x, first.y + 323, 16, ink);
}

static bool turn_available(const struct MatchSession *session)
{
    return !gPanel && !session->room.typing && !uiNeedsHandoff(session) &&
           matchSessionLocalControlsPlayer(session, session->map.currentPlayer) &&
           !session->pendingTradeOfferActive && !uiIsSettingsMenuOpen() &&
           !uiIsTradeMenuOpen() && !uiIsPlayerTradeMenuOpen() && !uiIsDiceRolling() &&
           !uiIsDevelopmentPlayConfirmOpen() && !uiIsDevelopmentPurchaseConfirmOpen() &&
           !uiIsDevelopmentCardDrawAnimating() && uiGetBoardUiFadeProgress() == 1 &&
           !gameHasFreeRoadPlacements(&session->map);
}

bool turnAutoRollAllowed(const struct MatchSession *session)
{
    return gTurnControls.autoRoll && turn_available(session) && gameCanRollDice(&session->map) &&
           !gameCanPlayDevelopmentCard(&session->map, DEVELOPMENT_CARD_KNIGHT);
}

bool turnReminderVisible(void)
{
    return gReminder;
}

bool turnControlsUpdate(struct MatchSession *session, double now)
{
    const struct Map *map = &session->map;
    if (gActor != map->currentPlayer || !map->rolledThisTurn)
    {
        if (gActor != map->currentPlayer)
        {
            gRollAt = -1;
        }
        gActor = map->currentPlayer;
        gDismissed = false;
        gRemindAt = -1;
    }
    gReminder = false;
    if (turnAutoRollAllowed(session))
    {
        if (gRollAt < 0)
        {
            gRollAt = now + 1.0;
        }
        if (now >= gRollAt && !IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            gRollAt = -1;
            if (matchSessionShouldAnimateLocalRoll(session))
            {
                uiStartDiceRollAnimation();
            }
            else
            {
                matchSessionSubmitAction(session, &(struct GameAction){.type = GAME_ACTION_ROLL_DICE}, NULL, NULL);
            }
            return true;
        }
    }
    else
    {
        gRollAt = -1;
    }
    if (!gTurnControls.reminders || !turn_available(session) || !gameCanEndTurn(map) ||
        gBuildMode != BUILD_MODE_NONE || gDismissed)
    {
        gRemindAt = -1;
        return false;
    }
    const bool clicked = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    if (clicked && gRemindAt >= 0 && now >= gRemindAt &&
        CheckCollisionPointRec(GetMousePosition(), GetBoardNoticeBounds()))
    {
        gDismissed = true;
        return true;
    }
    if (gRemindAt < 0 || clicked || GetMouseWheelMove() != 0)
    {
        gRemindAt = now + 20;
    }
    gReminder = now >= gRemindAt;
    return false;
}
