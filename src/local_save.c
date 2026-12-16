#include "local_save.h"
#include "game_logic.h"
#include "map_snapshot.h"
#include "renderer_ui.h"
#include "ui_state.h"

#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <windows.h>
#else
#include <unistd.h>
#include <stdlib.h>
#endif

// The embedded snapshot uses the native Map ABI. Reject different sizes and versions.
struct LocalSave
{
    char magic[8];
    uint32_t version;
    uint32_t checksum;
    int64_t savedAt;
    uint32_t turn, random, seed, generator;
    int32_t preset, localPlayer;
    uint8_t fixedLayout, fallback, buildOpen, tradeOpen;
    int32_t target, give, receive, giveCount, receiveCount;
    int32_t discard[5];
    unsigned char snapshot[sizeof(struct Map) + 32];
};

static uint32_t checksum(const struct LocalSave *save)
{
    const unsigned char *data = (const unsigned char *)save;
    uint32_t hash = 2166136261u;
    for (size_t i = offsetof(struct LocalSave, savedAt); i < sizeof(*save); i++)
    {
        hash = (hash ^ data[i]) * 16777619u;
    }
    return hash;
}

static bool valid_map(const struct Map *map)
{
    if (!gameIsPlayerActive(map, map->currentPlayer) || gameGetActivePlayerCount(map) < 2 ||
        map->phase > GAME_PHASE_PLAY || map->setupStep < 0 || map->setupStep > MAX_PLAYERS * 2 ||
        map->setupStartPlayer < PLAYER_RED || map->setupStartPlayer > PLAYER_BLACK ||
        map->thiefTileId < 0 || map->thiefTileId >= MAX_TILES ||
        map->developmentDeckCount < 0 || map->developmentDeckCount > DEVELOPMENT_DECK_SIZE ||
        map->freeRoadPlacementsRemaining < 0 || map->freeRoadPlacementsRemaining > 2 ||
        (map->setupNeedsRoad && (map->setupSettlementTileId < 0 || map->setupSettlementTileId >= MAX_TILES ||
                                 map->setupSettlementCornerIndex < 0 || map->setupSettlementCornerIndex >= 6)))
    {
        return false;
    }
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        const struct PlayerState *p = &map->players[i];
        if (p->type != i || p->controlMode > PLAYER_CONTROL_DISABLED || p->aiDifficulty > AI_DIFFICULTY_HARD ||
            map->discardRemaining[i] < 0 || map->discardRemaining[i] > 95)
        {
            return false;
        }
        for (int j = 0; j < 5; j++)
        {
            if (p->resources[j] < 0 || p->resources[j] > 19)
            {
                return false;
            }
        }
        for (int j = 0; j < DEVELOPMENT_CARD_COUNT; j++)
        {
            if (p->developmentCards[j] < 0 || p->developmentCards[j] > DEVELOPMENT_DECK_SIZE ||
                p->newlyPurchasedDevelopmentCards[j] < 0 || p->newlyPurchasedDevelopmentCards[j] > p->developmentCards[j])
            {
                return false;
            }
        }
    }
    for (int i = 0; i < map->developmentDeckCount; i++)
    {
        if (map->developmentDeck[i] >= DEVELOPMENT_CARD_COUNT)
        {
            return false;
        }
    }
    for (int i = 0; i < MAX_TILES; i++)
    {
        const struct Tile *tile = &map->tiles[i];
        if (tile->type > TILE_DESERT || tile->diceNumber < 0 || tile->diceNumber > 12)
        {
            return false;
        }
        for (int j = 0; j < 6; j++)
        {
            if (tile->corners[j].owner < PLAYER_NONE || tile->corners[j].owner > PLAYER_BLACK ||
                tile->corners[j].structure > STRUCTURE_CITY ||
                tile->sides[j].player < PLAYER_NONE || tile->sides[j].player > PLAYER_BLACK)
            {
                return false;
            }
        }
    }
    return true;
}

static bool read_save(const char *path, struct LocalSave *save, struct Map *map)
{
    FILE *file = fopen(path, "rb");
    if (!file)
    {
        return false;
    }
    bool exact = fread(save, sizeof(*save), 1, file) == 1 && fgetc(file) == EOF && !ferror(file);
    fclose(file);
    bool valid = exact && !memcmp(save->magic, "SoCLocal", 8) && save->version == 1 &&
           save->checksum == checksum(save) && save->generator == BOARD_GENERATOR_VERSION &&
           save->turn && save->preset >= BOARD_CLASSIC && save->preset <= BOARD_BALANCED &&
           save->localPlayer >= PLAYER_NONE && save->localPlayer <= PLAYER_BLACK &&
           (!save->tradeOpen || (save->target >= PLAYER_NONE && save->target <= PLAYER_BLACK &&
             save->give >= 0 && save->give < 5 && save->receive >= 0 && save->receive < 5 &&
             save->giveCount >= 1 && save->giveCount <= 19 && save->receiveCount >= 1 && save->receiveCount <= 9)) &&
           mapSnapshotSerializedSize() <= sizeof(save->snapshot) &&
           mapDeserializeSnapshot(map, save->snapshot, mapSnapshotSerializedSize()) && valid_map(map);
    if (!valid)
    {
        return false;
    }
    const enum PlayerType discarding = gameGetCurrentDiscardPlayer(map);
    int remaining = gameGetDiscardAmountForPlayer(map, discarding);
    for (int i = 0; i < 5; i++)
    {
        if (save->discard[i] < 0 || save->discard[i] > remaining ||
            (discarding != PLAYER_NONE && save->discard[i] > map->players[discarding].resources[i]))
        {
            return false;
        }
        remaining -= save->discard[i];
    }
    return true;
}

static bool replace_file(const char *path, const struct LocalSave *data)
{
    char temp[1200];
#ifdef _WIN32
    int length = snprintf(temp, sizeof(temp), "%s.tmp.%lu", path, (unsigned long)GetCurrentProcessId());
#else
    int length = snprintf(temp, sizeof(temp), "%s.tmp.XXXXXX", path);
#endif
    if (length < 0 || length >= (int)sizeof(temp))
    {
        return false;
    }
#ifdef _WIN32
    FILE *file = fopen(temp, "wbx");
#else
    int fd = mkstemp(temp);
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
    bool ok = fwrite(data, sizeof(*data), 1, file) == 1 && fflush(file) == 0;
#ifndef _WIN32
    ok = ok && fsync(fd) == 0;
#endif
    ok = fclose(file) == 0 && ok;
    struct LocalSave check;
    struct Map map;
    ok = ok && read_save(temp, &check, &map) && !memcmp(data, &check, sizeof(check));
#ifdef _WIN32
    ok = ok && MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
    ok = ok && rename(temp, path) == 0;
#endif
    if (!ok)
    {
        remove(temp);
    }
    return ok;
}

bool localSaveWrite(const struct MatchSession *session, const char *path)
{
    if (!session || !path || matchSessionIsNetplay(session) || !session->matchStarted ||
        !session->layoutAvailable || uiIsDiceRolling() || !valid_map(&session->map))
    {
        return false;
    }
    struct LocalSave save = {
        .magic = "SoCLocal", .version = 1, .savedAt = time(NULL),
        .turn = session->localTurn, .random = session->localRandom,
        .seed = session->layout.seed, .preset = session->layout.preset,
        .generator = BOARD_GENERATOR_VERSION, .fallback = session->layout.usedFallback,
        .fixedLayout = session->fixedLayout, .localPlayer = session->localPlayer,
        .buildOpen = uiIsBuildPanelOpen(), .tradeOpen = uiIsPlayerTradeMenuOpen(),
        .target = gPlayerTradeTarget, .give = gPlayerTradeGiveResource, .receive = gPlayerTradeReceiveResource,
        .giveCount = gPlayerTradeGiveAmount, .receiveCount = gPlayerTradeReceiveAmount
    };
    if (gDiscardSelectionPlayer != PLAYER_NONE &&
        gDiscardSelectionPlayer == gameGetCurrentDiscardPlayer(&session->map))
    {
        for (int i = 0; i < 5; i++)
        {
            save.discard[i] = gDiscardSelection[i];
        }
    }
    if (!mapSerializeSnapshot(&session->map, save.snapshot, sizeof(save.snapshot)))
    {
        return false;
    }
    save.checksum = checksum(&save);
    struct LocalSave previous;
    struct Map map;
    if (read_save(path, &previous, &map))
    {
        char backup[1150];
        if (snprintf(backup, sizeof(backup), "%s.bak", path) >= (int)sizeof(backup) ||
            !replace_file(backup, &previous))
        {
            return false;
        }
    }
    return replace_file(path, &save);
}

bool localSaveReadInfo(const char *path, struct LocalSaveInfo *info)
{
    struct LocalSave save;
    struct Map map;
    if (!path || !info || !read_save(path, &save, &map))
    {
        return false;
    }
    *info = (struct LocalSaveInfo){.savedAt = save.savedAt, .turn = save.turn, .player = map.currentPlayer,
                                   .setupStep = map.phase == GAME_PHASE_SETUP ? map.setupStep : -1};
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        info->humans += map.players[i].controlMode == PLAYER_CONTROL_HUMAN;
        info->bots += map.players[i].controlMode == PLAYER_CONTROL_AI;
    }
    return true;
}

bool localSaveLoad(struct MatchSession *session, const char *path)
{
    struct LocalSave save;
    struct Map map;
    if (!session || !path || matchSessionIsNetplay(session) || !read_save(path, &save, &map))
    {
        return false;
    }
    if (save.localPlayer == PLAYER_NONE)
    {
        matchSessionConfigureHotseat(session);
        for (int i = 0; i < MAX_PLAYERS; i++)
        {
            if (map.players[i].controlMode == PLAYER_CONTROL_AI)
            {
                matchSessionSetSeatAuthority(session, i, MATCH_SEAT_AI);
            }
        }
    }
    else
    {
        matchSessionConfigureSinglePlayer(session, save.localPlayer);
    }
    session->map = map;
    session->localRandom = save.random;
    session->localTurn = save.turn;
    session->layout = (struct BoardLayout){save.seed, save.preset, save.fallback};
    session->layoutAvailable = true;
    session->fixedLayout = save.fixedLayout;
    matchSessionRefreshStateHash(session);
    uiResumeMatch(map.lastDiceRoll);
    gDiscardSelectionPlayer = gameGetCurrentDiscardPlayer(&map);
    gDiscardRevealPlayer = PLAYER_NONE;
    gThiefVictimRevealPlayer = PLAYER_NONE;
    gBuildMode = BUILD_MODE_NONE;
    for (int i = 0; i < 5; i++)
    {
        gDiscardSelection[i] = save.discard[i];
    }
    uiSetBuildPanelOpen(save.buildOpen);
    if (save.tradeOpen)
    {
        uiSetPlayerTradeMenuOpen(true);
        gPlayerTradeTarget = save.target;
        gPlayerTradeGiveResource = save.give;
        gPlayerTradeReceiveResource = save.receive;
        gPlayerTradeGiveAmount = save.giveCount;
        gPlayerTradeReceiveAmount = save.receiveCount;
    }
    return true;
}
