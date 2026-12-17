#include "local_save.h"
#include "settings_store.h"
#include "game_logic.h"
#include "map_snapshot.h"
#include "renderer_ui.h"
#include "ui_state.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void round_trip(struct MatchSession *session)
{
    uint32_t hash = mapComputeSnapshotHash(&session->map);
    uint32_t state = session->privateRandom;
    assert(localSaveWrite(session, "slot"));
    memset(&session->map, 0, sizeof(session->map));
    session->privateRandom = 0;
    assert(localSaveLoad(session, "slot"));
    assert(session->stateHash == hash && session->privateRandom == state);
    assert(session->map.turnStartTime == 0);
}

static void reject_damage(struct MatchSession *session, long offset)
{
    assert(localSaveWrite(session, "slot"));
    FILE *file = fopen("slot", "r+b");
    assert(file && fseek(file, offset, SEEK_SET) == 0);
    int byte = fgetc(file);
    assert(byte != EOF && fseek(file, offset, SEEK_SET) == 0);
    assert(fputc(byte ^ 1, file) != EOF && fclose(file) == 0);
    struct MatchSession before = *session;
    assert(!localSaveLoad(session, "slot"));
    assert(!memcmp(&before, session, sizeof(before)));
}

static void check_preferences(void)
{
    struct PersistedSettings saved, loaded;
    settingsStoreLoadDefaults(&saved);
    assert(saved.controls.textPercent == 100 && !saved.controls.lowEffects);
    saved.controls.boardTheme = 4;
    saved.controls.textPercent = 120;
    saved.controls.reduceMotion = saved.controls.lowEffects = true;
    for (int i = 0; i < 4; i++)
    {
        saved.audio.volumes[i] = 15 * i;
        saved.audio.muted[i] = i % 2;
    }
    assert(settingsStoreSave(&saved) && settingsStoreLoad(&loaded));
    assert(loaded.controls.boardTheme == 4 && loaded.controls.textPercent == 120);
    assert(loaded.controls.reduceMotion && loaded.controls.lowEffects);
    for (int i = 0; i < 4; i++)
    {
        assert(loaded.audio.volumes[i] == saved.audio.volumes[i]);
        assert(loaded.audio.muted[i] == saved.audio.muted[i]);
    }
    FILE *file = fopen(settingsStorePath(), "w");
    assert(file);
    fputs("reduce_motion=1\nboard_theme=9\ntext_percent=-1\naudio_music_volume=101\n", file);
    assert(fclose(file) == 0 && settingsStoreLoad(&loaded));
    assert(loaded.controls.reduceMotion && !loaded.controls.lowEffects);
    assert(loaded.controls.boardTheme == 0 && loaded.controls.textPercent == 100);
    assert(loaded.audio.volumes[3] == DEFAULT_GAME_AUDIO_SETTINGS.volumes[3]);
    assert(remove(settingsStorePath()) == 0);
}

int main(void)
{
    char directory[] = "/tmp/soc-save-XXXXXX";
    assert(mkdtemp(directory) && chdir(directory) == 0);
    assert(setenv("HOME", directory, 1) == 0);
    check_preferences();
    struct MatchSession session;
    matchSessionInit(&session);
    matchSessionSetActive(&session);
    session.fixedLayout = true;
    session.layout = (struct BoardLayout){123, BOARD_BALANCED, false};
    assert(matchSessionNewLocalBoard(&session));
    struct Map *map = &session.map;
    map->players[PLAYER_BLACK].controlMode = PLAYER_CONTROL_AI;
    map->players[PLAYER_BLACK].aiDifficulty = AI_DIFFICULTY_HARD;
    map->turnStartTime = 500;
    uiSetBuildPanelOpen(true);
    round_trip(&session);
    assert(gameIsSetupSettlementTurn(map) && uiIsBuildPanelOpen());
    assert(session.fixedLayout && session.layout.seed == 123 && session.layout.preset == BOARD_BALANCED);
    assert(matchSessionGetSeatAuthority(&session, PLAYER_BLACK) == MATCH_SEAT_AI);
    struct LocalSaveInfo info;
    assert(localSaveReadInfo("slot", &info) && info.humans == 3 && info.bots == 1 && info.setupStep == 0);
    gameHandlePlacedSettlement(map, 0, 0);
    round_trip(&session);
    assert(gameIsSetupRoadTurn(map));
    assert(localSaveLoad(&session, "slot.bak") && gameIsSetupSettlementTurn(map));

    map->phase = GAME_PHASE_PLAY;
    map->currentPlayer = PLAYER_RED;
    map->players[PLAYER_RED].resources[RESOURCE_WOOD] = 8;
    gameRollDice(map, 7);
    gDiscardSelectionPlayer = PLAYER_RED;
    gDiscardSelection[RESOURCE_WOOD] = 2;
    round_trip(&session);
    assert(gDiscardSelection[RESOURCE_WOOD] == 2 && gDiscardRevealPlayer == PLAYER_NONE);
    assert(gameGetCurrentDiscardPlayer(map) == PLAYER_RED && !gameCanEndTurn(map));
    map->discardRemaining[PLAYER_RED] = 0;
    map->awaitingThiefPlacement = false;
    map->awaitingThiefVictimSelection = true;
    map->thiefTileId = 0;
    map->tiles[0].corners[0].owner = PLAYER_BLUE;
    map->tiles[0].corners[0].structure = STRUCTURE_TOWN;
    map->players[PLAYER_BLUE].resources[RESOURCE_WOOD] = 2;
    map->players[PLAYER_BLUE].resources[RESOURCE_WHEAT] = 3;
    round_trip(&session);
    struct GameAction steal = {.type = GAME_ACTION_STEAL_RANDOM_RESOURCE, .player = PLAYER_BLUE};
    struct GameActionResult first, again;
    assert(matchSessionSubmitAction(&session, &steal, NULL, &first));
    int next = gameRollDie(&session.privateRandom);
    assert(localSaveLoad(&session, "slot"));
    assert(matchSessionSubmitAction(&session, &steal, NULL, &again));
    assert(first.stolenResource == again.stolenResource && next == gameRollDie(&session.privateRandom));
    map->freeRoadPlacementsRemaining = 2;
    const bool couldEnd = gameCanEndTurn(map);
    round_trip(&session);
    assert(gameHasFreeRoadPlacements(map) && gameCanEndTurn(map) == couldEnd);
    map->freeRoadPlacementsRemaining = 0;
    assert(tradeSubmit(&session, (struct TradeCommand){.operation = TRADE_WISH, .target = 3}));
    assert(tradeSubmit(&session, (struct TradeCommand){.operation = TRADE_POST, .target = PLAYER_BLUE,
                                                      .terms = {RESOURCE_WOOD, RESOURCE_WHEAT, 1, 1}}));
    round_trip(&session);
    assert(session.market.active && tradeViewer(&session) == PLAYER_BLUE);
    assert(session.market.wishes[PLAYER_RED] == 3);
    tradeCancel(&session);
    uiSetPlayerTradeMenuOpen(true);
    gPlayerTradeTarget = PLAYER_BLUE;
    gPlayerTradeGiveAmount = 2;
    assert(localSaveWrite(&session, "slot"));
    uiSetPlayerTradeMenuOpen(false);
    gPlayerTradeGiveAmount = 1;
    assert(localSaveLoad(&session, "slot"));
    assert(uiIsPlayerTradeMenuOpen() && gPlayerTradeGiveAmount == 2 && uiGetBoardUiFadeProgress() == 1);
    uiSetPlayerTradeMenuOpen(false);

    // Block backup replacement to simulate a failed write before the final rename.
    assert(remove("slot.bak") == 0 && mkdir("slot.bak", 0700) == 0);
    session.localTurn = 42;
    assert(!localSaveWrite(&session, "slot"));
    assert(localSaveReadInfo("slot", &info) && info.turn == 1);
    assert(rmdir("slot.bak") == 0);
    reject_damage(&session, 8);
    reject_damage(&session, 128);
    FILE *truncated = fopen("slot", "wb");
    assert(truncated && fclose(truncated) == 0);
    assert(!localSaveLoad(&session, "slot"));
    assert(localSaveLoad(&session, "slot.bak"));
    matchSessionShutdown(&session);
    assert(remove("slot") == 0 && remove("slot.bak") == 0);
    assert(chdir("/") == 0);
    remove(TextFormat("%s/debug.log", directory));
    assert(rmdir(directory) == 0);
    puts("Local save checks passed");
    return 0;
}
