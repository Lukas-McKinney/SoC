#ifndef LOCAL_SAVE_H
#define LOCAL_SAVE_H

#include "match_session.h"
#include <time.h>

struct LocalSaveInfo
{
    time_t savedAt;
    uint32_t turn;
    enum PlayerType player;
    int humans;
    int bots;
    int setupStep;
};

bool localSaveWrite(const struct MatchSession *session, const char *path);
bool localSaveReadInfo(const char *path, struct LocalSaveInfo *info);
bool localSaveLoad(struct MatchSession *session, const char *path);

#endif
