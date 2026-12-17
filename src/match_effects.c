#include "match_effects.h"
#include "game_audio.h"
#include "renderer_internal.h"
#include "turn_controls.h"
#include "ui_state.h"
#include <math.h>

struct Effect
{
    int tile;
    enum PlayerType player;
    double start;
    int amount;
    enum ResourceType resource;
};
static struct Effect production[MAX_TILES * MAX_PLAYERS];
static int productionCount;
static Vector2 destinations[MAX_PLAYERS];
static int robberFrom = -1;
static int robberTo = -1;
static double robberStart;
static double awardStart;
static enum PlayerType awardPlayer = PLAYER_NONE;
static bool victory;

void matchEffectsClear(void)
{
    productionCount = 0;
    robberFrom = robberTo = -1;
    awardPlayer = PLAYER_NONE;
}

static bool enabled(void)
{
    return !gTurnControls.reduceMotion && !gTurnControls.lowEffects;
}

void matchEffectsConfirm(const struct Map *before, const struct Map *after, const struct GameAction *action)
{
    gameAudioConfirm(before, after, action);
    if (!IsWindowReady()) return;
    if (!enabled()) return;
    const double now = GetTime();
    if (action->type == GAME_ACTION_PLACE_ROAD || action->type == GAME_ACTION_PLACE_SETTLEMENT || action->type == GAME_ACTION_PLACE_CITY)
    {
        Vector2 origin = {GetScreenWidth() * BOARD_ORIGIN_X_FACTOR, GetScreenHeight() * BOARD_ORIGIN_Y_FACTOR};
        Vector2 center = AxialToWorld(kLandCoords[action->tileId], origin, BOARD_HEX_RADIUS);
        int x, y, bx, by;
        if (action->type == GAME_ACTION_PLACE_ROAD)
        {
            RendererGetRoadEdgeKey(center, BOARD_HEX_RADIUS, action->sideIndex, &x, &y, &bx, &by);
            uiRecordRoadPlacement(x, y, bx, by);
        }
        else
        {
            RendererGetCornerKey(center, BOARD_HEX_RADIUS, action->cornerIndex, &x, &y);
            uiRecordStructurePlacement(x, y);
        }
    }
    if (action->type == GAME_ACTION_ROLL_DICE)
    {
        productionCount = 0;
        for (int tile = 0; tile < MAX_TILES; tile++)
        {
            const struct Tile *source = &after->tiles[tile];
            if (source->diceNumber != after->lastDiceRoll || source->id == after->thiefTileId || source->type == TILE_DESERT)
                continue;
            const enum ResourceType resources[] = {RESOURCE_WHEAT, RESOURCE_SHEEP, RESOURCE_CLAY, RESOURCE_WOOD, RESOURCE_STONE};
            const enum ResourceType resource = resources[source->type];
            for (int player = 0; player < MAX_PLAYERS; player++)
            {
                if (after->players[player].resources[resource] <= before->players[player].resources[resource])
                    continue;
                int amount = 0;
                for (int corner = 0; corner < 6; corner++)
                    if (source->corners[corner].owner == (enum PlayerType)player)
                        amount += source->corners[corner].structure == STRUCTURE_CITY ? 2 :
                                  source->corners[corner].structure == STRUCTURE_TOWN ? 1 : 0;
                if (amount)
                    production[productionCount++] = (struct Effect){tile, player, now, amount, resource};
            }
        }
    }
    if (before->thiefTileId != after->thiefTileId)
    {
        robberFrom = before->thiefTileId;
        robberTo = after->thiefTileId;
        robberStart = now;
    }
    if (before->winner != after->winner || before->largestArmyOwner != after->largestArmyOwner ||
        before->longestRoadOwner != after->longestRoadOwner)
    {
        victory = before->winner != after->winner && after->winner != PLAYER_NONE;
        awardPlayer = victory ? after->winner :
            before->largestArmyOwner != after->largestArmyOwner ? after->largestArmyOwner : after->longestRoadOwner;
        awardStart = now;
    }
}

void matchEffectsSetDestination(enum PlayerType player, Vector2 position)
{
    if (player >= PLAYER_RED && player <= PLAYER_BLACK)
        destinations[player] = position;
}

Vector2 matchEffectsRobberPosition(Vector2 origin, float radius, int tile)
{
    Vector2 end = AxialToWorld(kLandCoords[tile], origin, radius);
    const float t = (float)(GetTime() - robberStart) / 0.65f;
    if (!enabled() || robberFrom < 0 || robberTo != tile || t >= 1.0f)
        return end;
    Vector2 start = AxialToWorld(kLandCoords[robberFrom], origin, radius);
    Vector2 point = LerpVec2(start, end, t * t * (3.0f - 2.0f * t));
    point.y -= sinf(t * PI) * radius * 0.5f;
    return point;
}

void matchEffectsDraw(const struct Map *map, Vector2 origin, float radius)
{
    const struct MatchSession *session = matchSessionGetActive();
    if (!enabled() || (IsKeyPressed(KEY_BACKSPACE) && !(session && session->room.typing)))
    {
        matchEffectsClear();
        if (enabled()) uiSkipActionAnimations();
        return;
    }
    const double now = GetTime();
    for (int i = 0; i < productionCount; i++)
    {
        const struct Effect *effect = &production[i];
        const float t = (float)(now - effect->start) / 0.9f;
        if (t >= 1.0f) continue;
        Vector2 start = GetWorldToScreen2D(AxialToWorld(kLandCoords[effect->tile], origin, radius), GetBoardCamera());
        Vector2 point = LerpVec2(start, destinations[effect->player], t);
        point.y -= sinf(t * PI) * 55.0f;
        DrawCircleV(point, 12.0f, RAYWHITE);
        DrawResourceIcon(effect->resource, point, 16);
        DrawPlayerMark((Vector2){point.x + 8, point.y + 8}, 5.0f, effect->player);
        if (effect->amount > 1)
            DrawText(TextFormat("+%d", effect->amount), (int)point.x + 10, (int)point.y - 7, 14, DARKGRAY);
    }
    if (awardPlayer != PLAYER_NONE)
    {
        const float t = (float)(now - awardStart) / 1.4f;
        if (t < 1.0f)
        {
            Vector2 center = destinations[awardPlayer];
            if (victory && map->winner == awardPlayer && uiIsVictoryOverlayVisible())
            {
                center = (Vector2){GetScreenWidth() * 0.5f, GetScreenHeight() * 0.5f - 85};
            }
            DrawRing(center, 14 + t * 38, 17 + t * 38, 0, 360, 48, Fade(GOLD, 1 - t));
            if (victory)
                DrawRing(center, 22 + t * 65, 26 + t * 65, 0, 360, 48, Fade(GOLD, 1 - t));
        }
    }
}
