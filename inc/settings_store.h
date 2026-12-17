#ifndef SETTINGS_STORE_H
#define SETTINGS_STORE_H

#include <stdbool.h>

#include "game_audio.h"
#include "localization.h"
#include "player.h"
#include "ui_state.h"
#include "turn_controls.h"

struct PersistedSettings
{
    enum UiTheme theme;
    enum UiWindowMode windowMode;
    enum UiLanguage language;
    int aiSpeed;
    struct TurnControls controls;
    struct GameAudioSettings audio;
    enum AiDifficulty aiDifficulty;
    enum PlayerType humanColor;
    unsigned long long totalPlaytimeSeconds;
    unsigned long long totalWins;
    unsigned long long totalLosses;
    char profileName[32];
    char relayHost[128];
    unsigned short relayPort;
    char multiplayerHostAddress[128];
    unsigned short multiplayerPort;
};

void settingsStoreLoadDefaults(struct PersistedSettings *settings);
bool settingsStoreLoad(struct PersistedSettings *settings);
bool settingsStoreSave(const struct PersistedSettings *settings);
void settingsStoreRememberRelay(const char *host, unsigned short port);
bool settingsStoreSaveCurrent(void);
const char *settingsStorePath(void);

#endif
