#ifndef RENDERER_TILES_H
#define RENDERER_TILES_H

#include "tile.h"
#include <raylib.h>

Texture2D BuildTerrainTexture(enum TileType type, int variant, int theme);
Texture2D BuildOceanTexture(int width, int height, int theme);
void DrawCoastalWaves(Vector2 center, float radius, float phase);
void DrawCloudShadow(Vector2 center, float radius, float phase);
void DrawTexturedHex(Texture2D texture, Vector2 center, float radius);

#endif
