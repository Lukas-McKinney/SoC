#ifndef GAME_AUDIO_H
#define GAME_AUDIO_H

#include <stdio.h>
#include "match_session.h"

void gameAudioConfirm(const struct Map *before, const struct Map *after, const struct GameAction *action);
void gameAudioUpdate(const struct MatchSession *session);
void gameAudioShutdown(void);
void gameAudioTrade(void);
void gameAudioPanel(Rectangle body, bool draw);
bool gameAudioSettingsPanel(Rectangle panel, bool draw);
struct GameAudioSettings
{
    int volumes[4];
    bool muted[4];
};
#define DEFAULT_GAME_AUDIO_SETTINGS ((struct GameAudioSettings){{65, 30, 30, 40}, {false, true, true, true}})
extern struct GameAudioSettings gGameAudioSettings;
bool gameAudioLoadSetting(struct GameAudioSettings *settings, const char *key, const char *value);
void gameAudioSaveSettings(const struct GameAudioSettings *settings, FILE *file);

#endif
