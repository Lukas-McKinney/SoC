#ifndef RENDERER_TILES_H
#define RENDERER_TILES_H

#include "tile.h"
#include <raylib.h>

Texture2D BuildTerrainTexture(enum TileType type, int variant);
Texture2D BuildOceanTexture(int width, int height);
void DrawTexturedHex(Texture2D texture, Vector2 center, float radius);

#endif
