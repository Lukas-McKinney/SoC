#include "renderer_tiles.h"

#include <math.h>
#include <raylib.h>
#include <rlgl.h>

#define HEX_CORNERS 6

static void BuildHexPoints(Vector2 center, float radius, Vector2 points[HEX_CORNERS])
{
    for (int i = 0; i < HEX_CORNERS; i++)
    {
        const float angle = DEG2RAD * (60.0f * (float)i - 30.0f);
        points[i] = (Vector2){
            center.x + cosf(angle) * radius,
            center.y + sinf(angle) * radius};
    }
}

// Artwork uses a 360 x 416 point-up hex. Keep the centre clear for the number token.
static Color Ink(unsigned int rgb)
{
    return GetColor((rgb << 8) | 255u);
}

static void Facet(Image *canvas, int x, int y, int a, int b, int c, int d, unsigned int rgb)
{
    ImageDrawTriangle(canvas, (Vector2){x, y}, (Vector2){a, b}, (Vector2){c, d}, Ink(rgb));
}

static void Ridge(Image *canvas, int level, int relief, float phase, unsigned int rgb)
{
    for (int x = 0; x < canvas->width; x++)
    {
        int y = level + (int)(relief * sinf(0.014f * x + phase));
        ImageDrawRectangle(canvas, x, y, 1, canvas->height - y, Ink(rgb));
    }
}

static void Pine(Image *canvas, int x, int y, int height, unsigned int light, unsigned int dark)
{
    ImageDrawRectangle(canvas, x - 4, y - height / 3, 8, height / 3, Ink(0x46392e));
    for (int i = 3; i >= 1; --i)
    {
        int tip = y - height + (i - 1) * height / 5;
        int base = tip + height / 2;
        int spread = height * (4 + i) / 25;
        Facet(canvas, x, tip, x - spread, base, x + spread, base, light);
        Facet(canvas, x, tip, x - spread / 5, base, x + spread, base, dark);
    }
}

static void DrawWheatFields(Image *canvas)
{
    Ridge(canvas, 128, 24, 1, 0xc98a30);
    Ridge(canvas, 166, 29, 4, 0xffc343);
    for (int x = -480; x < 820; x += 90)
    {
        Facet(canvas, 150, 162, x, 416, x + 36, 416, 0xd48623);
    }
    // A whitewashed mill with four broad sails.
    Facet(canvas, 110, 30, 75, 171, 146, 171, 0xfff1c5);
    Facet(canvas, 110, 30, 113, 171, 146, 171, 0xe7b575);
    Facet(canvas, 110, 59, 75, 108, 146, 108, 0x984425);
    ImageDrawRectangle(canvas, 98, 141, 13, 30, Ink(0x693c29));
    for (int i = 0; i < 4; ++i)
    {
        float angle = 0.6f + i * PI / 2;
        int dx = (int)(cosf(angle) * 62), dy = (int)(sinf(angle) * 62);
        ImageDrawLineEx(canvas, (Vector2){110, 105}, (Vector2){110 + dx, 105 + dy}, 6, Ink(0x683923));
        Facet(canvas, 110, 105, 110 + dx, 105 + dy, 110 + dx - dy / 4, 105 + dy + dx / 4, 0x693921);
    }
    ImageDrawCircle(canvas, 110, 105, 9, Ink(0xffedb5));
    Ridge(canvas, 281, 33, 5, 0xb7661c);
    for (int i = 0; i < 13; ++i)
    {
        int x = 12 + i * 28, y = 266 + (i * 37) % 66;
        ImageDrawLineEx(canvas, (Vector2){x + 10, y + 100}, (Vector2){x, y}, 5, Ink(0xffcc48));
        for (int j = 0; j < 4; ++j)
        {
            int side = j % 2 ? 1 : -1;
            Facet(canvas, x + j, y + j * 13 + 19, x + j, y + j * 13, x + side * 16, y + j * 13 - 9, 0xffe98a);
        }
    }
}

static void Sheep(Image *canvas, int x, int y, int facing)
{
    for (int i = -1; i <= 1; i += 2)
        ImageDrawRectangle(canvas, x + i * 17 - 4, y + 8, 8, 24, Ink(0x393638));
    ImageDrawCircle(canvas, x, y + 4, 24, Ink(0xdacdb0));
    for (int i = -1; i <= 1; ++i)
        ImageDrawCircle(canvas, x + i * 17, y - (i ? 0 : 11), 18, Ink(0xfffcec));
    int head = x + facing * 28;
    ImageDrawCircle(canvas, head, y, 15, Ink(0x333038));
    ImageDrawCircle(canvas, head + facing * 13, y - 10, 7, Ink(0x333038));
    ImageDrawCircle(canvas, head + facing * 4, y - 3, 3, WHITE);
}

static void DrawPasture(Image *canvas)
{
    Ridge(canvas, 102, 27, 0, 0x779c50);
    Ridge(canvas, 144, 30, 4, 0xbad954);
    Ridge(canvas, 214, 39, 1, 0x72ac41);
    Ridge(canvas, 283, 32, 4, 0x468942);
    for (int i = 0; i < 54; ++i)
    {
        int x = (i * 109) % 360, y = 161 + (i * 71) % 220;
        Facet(canvas, x, y, x - 7, y - 15, x + 4, y - 3, 0xa2cf52);
        if (i % 3 == 0) ImageDrawCircle(canvas, x + 7, y - 7, 5, Ink(0xffe97a));
    }
    Sheep(canvas, 91, 157, 1);
    Sheep(canvas, 272, 245, -1);
    Sheep(canvas, 136, 310, 1);
}

static void DrawClayPit(Image *canvas)
{
    Ridge(canvas, 122, 18, 1, 0xd57247);
    for (int i = 0; i < 5; ++i)
    {
        int x = i * 82 - 25, y = 79 + (i * 37) % 56;
        ImageDrawRectangle(canvas, x, y, 88, 160, Ink(0xa04531));
        ImageDrawRectangle(canvas, x, y, 56, 160, Ink(0xda6742));
        ImageDrawRectangle(canvas, x, y, 88, 13, Ink(0xffb16e));
    }
    Ridge(canvas, 204, 19, 3, 0xf58d50);
    Ridge(canvas, 249, 19, 6, 0xb65436);
    Ridge(canvas, 291, 17, 3, 0x80362c);
    for (int row = 0; row < 3; ++row)
    {
        for (int i = 0; i < 4 - row; ++i)
        {
            int x = 36 + i * 70 + row * 35, y = 309 - row * 33;
            ImageDrawRectangle(canvas, x, y, 66, 30, Ink(0xb54128));
            ImageDrawRectangle(canvas, x, y, 48, 30, Ink(0xed7142));
            ImageDrawRectangle(canvas, x, y, 66, 8, Ink(0xffbc79));
        }
    }
}

static void DrawPineValley(Image *canvas)
{
    Ridge(canvas, 98, 32, 4, 0x549380);
    Ridge(canvas, 146, 31, 1, 0x216659);
    Ridge(canvas, 239, 42, 4, 0x428e51);
    for (int i = 0; i < 9; ++i)
        Pine(canvas, 12 + i * 43, 161 + (i * 17) % 47, 105 + (i * 31) % 62, 0x388556, 0x195348);
    for (int y = 198; y < 416; ++y)
    {
        int x = 164 + (int)(50 * sinf(y * 0.029f)), width = (y - 180) / 5;
        ImageDrawRectangle(canvas, x - width, y, width * 2, 1, Ink(0x77c8b7));
        ImageDrawRectangle(canvas, x - width, y, 6, 1, Ink(0xc3e6ba));
    }
    Pine(canvas, 52, 293, 206, 0x72b455, 0x185c42);
    Pine(canvas, 303, 289, 179, 0x86b752, 0x1d6547);
    Pine(canvas, 246, 366, 149, 0x2d7647, 0x113d35);
    Pine(canvas, 91, 359, 166, 0x2d7647, 0x113d35);
}

static void Peak(Image *canvas, int x, int y, int height)
{
    int w = height * 3 / 4, snow = height / 3;
    Facet(canvas, x, y, x - w, y + height, x + w, y + height, 0x869bb6);
    Facet(canvas, x, y, x - w / 6, y + height, x + w, y + height, 0x414769);
    Facet(canvas, x, y, x - w / 3, y + snow, x + w / 3, y + snow, 0xfffbef);
    Facet(canvas, x, y, x - w / 15, y + snow, x + w / 3, y + snow, 0xc5deed);
    Facet(canvas, x - w / 4, y + snow - 2, x - w / 7, y + snow * 3 / 2, x, y + snow - 2, 0xfffbef);
    Facet(canvas, x, y + snow - 2, x + w / 5, y + snow * 4 / 3, x + w / 4, y + snow - 2, 0xc5deed);
}

static void DrawDunes(Image *canvas)
{
    ImageDrawCircle(canvas, 219, 92, 48, Ink(0xfff8d2));
    for (int i = 0; i < 4; ++i)
    {
        Ridge(canvas, 144 + i * 60, 33, i * 3, 0xffedaa);
        Ridge(canvas, 153 + i * 60, 33, i * 3, i % 2 ? 0xd59656 : 0xe9b86c);
    }
    for (int i = 0; i < 2; ++i)
    {
        int x = 92 + i * 53, y = 178 + i * 50;
        Facet(canvas, x, y, 97 + i * 23, 300, 112 + i * 23, 300, 0x754632);
        Facet(canvas, x, y, x - 18, y - 48, x + 9, y - 34, 0x395b3b);
        for (int j = -2; j <= 2; ++j)
        {
            if (j == 0) continue;
            int dx = j * 32;
            Facet(canvas, x, y + 6, x + dx / 2, y - 53 + j * j * 8, x + dx, y - 56 + j * j * 19, 0x527043);
        }
    }
    Ridge(canvas, 303, 14, 3, 0xffdc90);
}

Texture2D BuildTerrainTexture(enum TileType type)
{
    static const unsigned int sky[] = {0xffe399, 0xd8ea9c, 0xffc28d, 0x9bd5bb, 0xb6d5e9, 0xffd184};
    Image canvas = GenImageColor(360, 416, Ink(sky[type]));
    if (type != TILE_DESERT && type != TILE_FOREST)
    {
        int x = type == TILE_MOUNTAIN ? 93 : 219;
        ImageDrawCircle(&canvas, x, 71, 20, Ink(0xfff9df));
        ImageDrawCircle(&canvas, x - 19, 76, 13, Ink(0xfff9df));
        ImageDrawCircle(&canvas, x + 20, 77, 12, Ink(0xfff9df));
        ImageDrawRectangle(&canvas, x - 20, 74, 40, 16, Ink(0xfff9df));
    }
    switch (type)
    {
    case TILE_FARMLAND: DrawWheatFields(&canvas); break;
    case TILE_SHEEPMEADOW: DrawPasture(&canvas); break;
    case TILE_MINE: DrawClayPit(&canvas); break;
    case TILE_FOREST: DrawPineValley(&canvas); break;
    case TILE_MOUNTAIN:
        Peak(&canvas, 55, 116, 189);
        Peak(&canvas, 187, 38, 267);
        Peak(&canvas, 301, 112, 193);
        Ridge(&canvas, 281, 26, 4, 0x586683);
        Ridge(&canvas, 330, 29, 1, 0x364058);
        break;
    case TILE_DESERT: DrawDunes(&canvas); break;
    }
    Texture2D texture = LoadTextureFromImage(canvas);
    UnloadImage(canvas);
    GenTextureMipmaps(&texture);
    SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
    return texture;
}

Texture2D BuildOceanTexture(int width, int height)
{
    Image sea = GenImageColor(width, height, Ink(0x398fb1));
    for (int i = 0; i < 6; ++i)
    {
        Ridge(&sea, i * height / 6, 14, i * 0.8f, i % 2 ? 0x369bb3 : 0x3093af);
    }
    for (int i = 0; i < 17; ++i)
    {
        int x = (i * 97 + 41) % width, y = (i * 59 + 19) % height;
        Color foam = Ink(i % 3 ? 0x69becc : 0xa2e1de);
        ImageDrawLineEx(&sea, (Vector2){x, y}, (Vector2){x + 14, y - 6}, 4, foam);
        ImageDrawLineEx(&sea, (Vector2){x + 14, y - 6}, (Vector2){x + 32, y}, 4, foam);
    }
    Texture2D texture = LoadTextureFromImage(sea);
    UnloadImage(sea);
    GenTextureMipmaps(&texture);
    SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
    return texture;
}

void DrawTexturedHex(Texture2D texture, Vector2 center, float radius, bool mirror)
{
    Vector2 corners[HEX_CORNERS];
    BuildHexPoints(center, radius, corners);
    float minX = corners[0].x;
    float maxX = corners[0].x;
    float minY = corners[0].y;
    float maxY = corners[0].y;

    for (int i = 1; i < HEX_CORNERS; i++)
    {
        if (corners[i].x < minX)
            minX = corners[i].x;
        if (corners[i].x > maxX)
            maxX = corners[i].x;
        if (corners[i].y < minY)
            minY = corners[i].y;
        if (corners[i].y > maxY)
            maxY = corners[i].y;
    }

    const float width = maxX - minX;
    const float height = maxY - minY;

    rlBegin(RL_TRIANGLES);
    rlSetTexture(texture.id);
    rlColor4ub(255, 255, 255, 255);

    const float centerU = (center.x - minX) / width;
    const float centerV = (center.y - minY) / height;

    for (int i = 0; i < HEX_CORNERS; i++)
    {
        // Raylib culls clockwise screen-space triangles.
        const Vector2 a = corners[(i + 1) % HEX_CORNERS];
        const Vector2 b = corners[i];
        const float au = (a.x - minX) / width;
        const float av = (a.y - minY) / height;
        const float bu = (b.x - minX) / width;
        const float bv = (b.y - minY) / height;

        rlTexCoord2f(centerU, centerV);
        rlVertex2f(center.x, center.y);
        rlTexCoord2f(mirror ? 1 - au : au, av);
        rlVertex2f(a.x, a.y);
        rlTexCoord2f(mirror ? 1 - bu : bu, bv);
        rlVertex2f(b.x, b.y);
    }

    rlEnd();
    rlSetTexture(0);
}
