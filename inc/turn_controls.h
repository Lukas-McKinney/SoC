#ifndef TURN_CONTROLS_H
#define TURN_CONTROLS_H

#include "match_session.h"

enum TurnShortcut
{
    SHORTCUT_BUILD,
    SHORTCUT_PLAYER_TRADE,
    SHORTCUT_WATER_TRADE,
    SHORTCUT_ROLL,
    SHORTCUT_COUNT
};

struct TurnControls
{
    char keys[SHORTCUT_COUNT + 1];
    bool autoRoll;
    bool reminders;
    bool reduceMotion;
    bool lowEffects;
    int boardTheme;
    int textPercent;
};

#define DEFAULT_TURN_CONTROLS ((struct TurnControls){.keys = "BTWE", .reminders = true, .textPercent = 100})

extern struct TurnControls gTurnControls;

bool turnKeysValid(const char *keys);
bool turnShortcutPressed(enum TurnShortcut shortcut);
void turnControlsReset(void);
bool turnControlsOpen(void);
bool turnControlsHandlePanel(const struct MatchSession *session);
void turnControlsDraw(void);
bool turnAutoRollAllowed(const struct MatchSession *session);
bool turnReminderVisible(void);
bool turnControlsUpdate(struct MatchSession *session, double now);

#endif
