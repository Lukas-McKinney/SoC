#include "turn_controls.h"
#include "game_logic.h"
#include "renderer_ui.h"
#include "settings_store.h"
#include "ui_state.h"

#include <string.h>

struct TurnControls gTurnControls = DEFAULT_TURN_CONTROLS;
static bool *const toggles[] = {&gTurnControls.autoRoll, &gTurnControls.reminders, &gTurnControls.reduceMotion};
enum { CONTROL_COUNT = SHORTCUT_COUNT + sizeof(toggles) / sizeof(toggles[0]) };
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
            uiShowCenteredWarning("Could not save turn controls.");
        }
        return true;
    }
    if (!gPanel && (IsKeyPressed(KEY_F1) ||
        (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(GetMousePosition(), GetControlsButtonBounds()))))
    {
        gPanel = true;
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
        for (int i = 0; i < CONTROL_COUNT; i++)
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
    DrawRectangleRounded((Rectangle){first.x - 24, first.y - 66, 460, 444}, 0.06f, 8, (Color){248, 240, 223, 255});
    DrawUiText("Turn controls", first.x, first.y - 49, 28, ink);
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
    DrawUiText("F1 or Esc saves and closes.", first.x, first.y + 346, 16, ink);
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
