#ifndef MATCH_EFFECTS_H
#define MATCH_EFFECTS_H
#include "game_action.h"
void matchEffectsClear(void);
void matchEffectsConfirm(const struct Map *before, const struct Map *after, const struct GameAction *action);
void matchEffectsSetDestination(enum PlayerType player, Vector2 position);
void matchEffectsDraw(const struct Map *map, Vector2 origin, float radius);
Vector2 matchEffectsRobberPosition(Vector2 origin, float radius, int tile);
#endif
