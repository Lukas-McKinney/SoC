#include "game_logic.h"
#include "map_snapshot.h"
#include "match_session.h"
#include "renderer_internal.h"
#include "ui_state.h"

#include <assert.h>
#include <stdio.h>

static void check_restore(struct MatchSession *session, const struct Map *before)
{
    assert(matchSessionCanUndoPlacement(session));
    assert(matchSessionUndoPlacement(session));
    assert(session->stateHash == mapComputeSnapshotHash(before));
    assert(mapComputeSnapshotHash(&session->map) == session->stateHash);
    assert(!matchSessionUndoPlacement(session));
}

static bool submit(struct MatchSession *session, struct GameAction action)
{
    return matchSessionSubmitAction(session, &action, NULL, NULL);
}

static void check_setup(struct MatchSession *session)
{
    struct Map before = session->map;
    struct GameAction settlement = {.type = GAME_ACTION_PLACE_SETTLEMENT, .tileId = 0, .cornerIndex = 0};
    updateUiState(&session->map);
    assert(submit(session, settlement));
    updateUiState(&session->map);
    assert(uiGetPlayerNotificationCount(before.currentPlayer) > 0);
    assert(gameIsSetupRoadTurn(&session->map));
    check_restore(session, &before);
    assert(uiGetPlayerNotificationCount(before.currentPlayer) == 0);
    assert(submit(session, settlement));
    for (int side = 0; side < 6; side++)
    {
        if (submit(session, (struct GameAction){.type = GAME_ACTION_PLACE_ROAD, .tileId = 0, .sideIndex = side}))
        {
            assert(before.currentPlayer != session->map.currentPlayer);
            assert(!matchSessionUndoPlacement(session));
            return;
        }
    }
    assert(false);
}

static void check_road(struct MatchSession *session)
{
    struct Map *map = &session->map;
    for (int side = 0; side < 4; side++)
    {
        PlaceRoadOnSharedEdge(map, 0, side, PLAYER_RED);
    }
    gameRefreshAwards(map);
    assert(gameGetLongestRoadLength(map) == 4);
    struct Map before = *map;
    struct GameAction road = {.type = GAME_ACTION_PLACE_ROAD, .tileId = 0, .sideIndex = 4};
    assert(submit(session, road));
    assert(gameGetLongestRoadOwner(map) == PLAYER_RED);
    assert(gameComputeVictoryPoints(map, PLAYER_RED) == 2);
    assert(map->players[PLAYER_RED].resources[RESOURCE_WOOD] == 4);
    assert(map->players[PLAYER_RED].resources[RESOURCE_CLAY] == 4);
    check_restore(session, &before);
    assert(gameGetLongestRoadOwner(map) == PLAYER_NONE && gameGetLongestRoadLength(map) == 4);
    assert(gameComputeVictoryPoints(map, PLAYER_RED) == 0);
    map->freeRoadPlacementsRemaining = 2;
    before = *map;
    assert(submit(session, road));
    assert(map->freeRoadPlacementsRemaining == 1);
    check_restore(session, &before);

    // A roll reveals information, even if it distributes nothing.
    map->rolledThisTurn = false;
    map->freeRoadPlacementsRemaining = 1;
    assert(submit(session, road) && matchSessionCanUndoPlacement(session));
    assert(submit(session, (struct GameAction){.type = GAME_ACTION_ROLL_DICE, .diceRoll = 6}));
    assert(!matchSessionUndoPlacement(session));
}

static void check_city(struct MatchSession *session)
{
    struct Map *map = &session->map;
    PlaceSettlementOnSharedCorner(map, 0, 0, PLAYER_RED, STRUCTURE_TOWN);
    struct Map before = *map;
    struct GameAction city = {.type = GAME_ACTION_PLACE_CITY, .tileId = 0, .cornerIndex = 0};
    assert(submit(session, city));
    assert(map->tiles[0].corners[0].structure == STRUCTURE_CITY);
    assert(map->players[PLAYER_RED].resources[RESOURCE_STONE] == 2);
    assert(gameComputeVictoryPoints(map, PLAYER_RED) == 2);
    check_restore(session, &before);
    assert(map->tiles[0].corners[0].structure == STRUCTURE_TOWN);
    assert(gameComputeVictoryPoints(map, PLAYER_RED) == 1);

    // External changes (including inactivity actions) must not be overwritten.
    assert(submit(session, city));
    map->players[PLAYER_BLUE].resources[RESOURCE_WOOD]++;
    assert(!matchSessionUndoPlacement(session));

    *map = before;
    map->players[PLAYER_RED].controlMode = PLAYER_CONTROL_AI;
    assert(submit(session, city));
    assert(!matchSessionUndoPlacement(session));

    *map = before;
    map->players[PLAYER_RED].developmentCards[DEVELOPMENT_CARD_VICTORY_POINT] = 8;
    assert(submit(session, city) && gameHasWinner(map));
    assert(!matchSessionUndoPlacement(session));

    struct GameAction barriers[] = {
        {.type = GAME_ACTION_BUY_DEVELOPMENT},
        {.type = GAME_ACTION_TRADE_WITH_PLAYER, .player = PLAYER_BLUE, .resourceA = RESOURCE_WOOD,
         .resourceB = RESOURCE_CLAY, .amountA = 1, .amountB = 1},
        {.type = GAME_ACTION_END_TURN}
    };
    for (size_t i = 0; i < sizeof(barriers) / sizeof(barriers[0]); i++)
    {
        *map = before;
        map->players[PLAYER_BLUE].resources[RESOURCE_CLAY] = 1;
        assert(submit(session, city));
        assert(matchSessionCanUndoPlacement(session));
        assert(submit(session, barriers[i]));
        assert(!matchSessionUndoPlacement(session));
    }
}

int main(void)
{
    struct MatchSession session;
    matchSessionInit(&session);
    matchSessionSetActive(&session);
    assert(matchSessionNewLocalBoard(&session));
    check_setup(&session);
    assert(matchSessionNewLocalBoard(&session));
    session.map.phase = GAME_PHASE_PLAY;
    session.map.currentPlayer = PLAYER_RED;
    session.map.rolledThisTurn = true;
    for (int i = 0; i < 5; i++)
    {
        session.map.players[PLAYER_RED].resources[i] = 5;
    }
    struct Map base = session.map;
    check_road(&session);
    session.map = base;
    check_city(&session);
    matchSessionShutdown(&session);
    puts("Placement undo checks passed");
    return 0;
}
