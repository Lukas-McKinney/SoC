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

static void Windmill(Image *canvas, int x, int y, float angle)
{
    Facet(canvas, x, y - 74, x - 35, y + 66, x + 36, y + 66, 0xf6eccd);
    Facet(canvas, x, y - 74, x + 3, y + 66, x + 36, y + 66, 0xcaba91);
    Facet(canvas, x, y - 46, x - 35, y + 3, x + 36, y + 3, 0x91543a);
    ImageDrawRectangle(canvas, x - 12, y + 36, 13, 30, Ink(0x594330));
    for (int i = 0; i < 4; ++i)
    {
        float a = angle + i * PI / 2;
        int dx = (int)(cosf(a) * 58), dy = (int)(sinf(a) * 58);
        Facet(canvas, x, y, x + dx, y + dy, x + dx - dy / 4, y + dy + dx / 4, 0x58432a);
    }
    ImageDrawCircle(canvas, x, y, 9, Ink(0xffedb5));
}

static void DrawWheatFields(Image *canvas, int variant)
{
    static const int horizonX[] = {153, 64, 284, 199};
    const int focus = horizonX[variant];
    Ridge(canvas, 126, 19, variant + 1, 0x9b924d);
    Ridge(canvas, 150, 15, variant + 4, 0xdec061);
    for (int x = -480; x < 820; x += 125)
        Facet(canvas, focus, 166, x, 416, x + 48, 416, 0xc29839);

    if (variant == 0 || variant == 3)
        Windmill(canvas, variant == 0 ? 127 : 208, variant == 0 ? 121 : 99, variant == 0 ? 0.6f : 0.2f);
    else if (variant == 2)
    {
        // Rolled hay at the edge of the harvested field.
        for (int i = 0; i < 3; ++i)
        {
            int x = i == 2 ? 110 : 73 + i * 74;
            int y = i == 2 ? 103 : 148;
            ImageDrawRectangle(canvas, x, y - 25, 30, 50, Ink(0xb08534));
            ImageDrawCircle(canvas, x + 30, y, 25, Ink(0xb08534));
            ImageDrawCircle(canvas, x, y, 25, Ink(0x926728));
            ImageDrawCircle(canvas, x, y, 19, Ink(0xf1d17b));
            ImageDrawCircle(canvas, x, y, 8, Ink(0xb08534));
        }
    }
    else
    {
        // A low farmhouse with a shaded gable and a pair of tall cypresses.
        int x = 223;
        ImageDrawRectangle(canvas, x - 43, 119, 86, 42, Ink(0xf2e5be));
        ImageDrawRectangle(canvas, x + 13, 119, 30, 42, Ink(0xcbb68c));
        ImageDrawRectangle(canvas, x - 22, 135, 14, 26, Ink(0x634736));
        Facet(canvas, x - 52, 126, x - 23, 91, x + 52, 126, 0x90472c);
        Facet(canvas, x - 23, 91, x + 24, 91, x + 52, 126, 0x90472c);
        for (int i = 0; i < 2; ++i)
            Facet(canvas, x + 61 + i * 22, 60 + i * 29, x + 48 + i * 22, 161, x + 74 + i * 22, 161, 0x5c663c);
    }

    Ridge(canvas, 286, 26, 5 + variant, 0x9f742c);
    for (int i = 0; i < 10; ++i)
    {
        int x = 14 + i * 37, y = 273 + (i * 37 + variant * 17) % 58;
        ImageDrawLineEx(canvas, (Vector2){x + 8, y + 100}, (Vector2){x, y}, 5, Ink(0xead084));
        for (int j = 0; j < 4; ++j)
        {
            int side = j % 2 ? 1 : -1;
            Facet(canvas, x + j, y + j * 13 + 19, x + j, y + j * 13, x + side * 16, y + j * 13 - 9, 0xe7ce88);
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

static void DrawPasture(Image *canvas, int variant)
{
    float phase = variant * 1.45f;
    Ridge(canvas, 102, 27, phase, 0x8c9f69);
    Ridge(canvas, 144, 30, 4 + phase, 0xbbca87);
    Ridge(canvas, 214, 39, 1 + phase, 0x91ad67);
    Ridge(canvas, 283, 32, 4 + phase, 0x668c56);
    for (int i = 0; i < 54; ++i)
    {
        int x = (i * 109 + variant * 53) % 360, y = 161 + (i * 71) % 220;
        Facet(canvas, x, y, x - 7, y - 15, x + 4, y - 3, 0xb3c884);
        if (i % 3 == 0) ImageDrawCircle(canvas, x + 7, y - 7, 5, Ink(0xead592));
    }
    static const int flock[][3][3] = {
        {{85, 151, 1}, {282, 245, -1}, {153, 300, 1}},
        {{230, 114, -1}, {74, 240, 1}, {203, 311, 1}},
        {{131, 117, 1}, {278, 185, -1}, {107, 282, -1}},
        {{263, 140, 1}, {107, 276, -1}, {227, 302, -1}}};
    for (int i = 0; i < 3; ++i)
    {
        const int *sheep = flock[variant][i];
        Sheep(canvas, sheep[0], sheep[1], sheep[2]);
    }
}

static void DrawClayPit(Image *canvas, int variant)
{
    Ridge(canvas, 122, 18, 1, 0xbc765d);
    for (int i = 0; i < 5; ++i)
    {
        int x = i * 82 - 25, y = 79 + (i * 37 + variant * 23) % 77;
        ImageDrawRectangle(canvas, x, y, 88, 160, Ink(0x884f41));
        ImageDrawRectangle(canvas, x, y, 56, 160, Ink(0xb96e53));
        ImageDrawRectangle(canvas, x, y, 88, 13, Ink(0xe7aa7a));
    }
    Ridge(canvas, 204, 19, 3 + variant, 0xd38a67);
    Ridge(canvas, 249, 19, 6 + variant, 0xa05b46);
    Ridge(canvas, 291, 17, 3 + variant, 0x744136);
    for (int row = 0; row < 3; ++row)
    {
        for (int i = 0; i < (variant == 0 ? 4 : 3) - row; ++i)
        {
            int x = (variant == 2 ? 119 : 36) + i * 70 + row * 35;
            int y = (variant == 0 ? 309 : 293) - row * 33;
            ImageDrawRectangle(canvas, x, y, 66, 30, Ink(0x994631));
            ImageDrawRectangle(canvas, x, y, 48, 30, Ink(0xc9674c));
            ImageDrawRectangle(canvas, x, y, 66, 8, Ink(0xeba57a));
        }
    }
}

static void DrawPineValley(Image *canvas, int variant)
{
    Ridge(canvas, 98, 32, 4 + variant, 0x6b9282);
    Ridge(canvas, 146, 31, 1 + variant, 0x366859);
    Ridge(canvas, 239, 42, 4 + variant, 0x547f57);
    for (int i = 0; i < 9; ++i)
    {
        const int x = 12 + i * 43;
        const int height = 82 + (i * 31 + variant * 29) % 60;
        const int ground = 174 + (i * 17) % 47;
        if (x < 32 || x > 328 || (variant == 1 && x > 188) || (variant == 3 && x < 166))
            continue;
        Pine(canvas, x, ground, height, 0x467856, 0x264d42);
    }

    if (variant == 0 || variant == 2)
    {
        // Only two of the valleys have a stream. The others have a wooded clearing.
        for (int y = 198; y < 416; ++y)
        {
            int x = 164 + (int)(60 * sinf(y * 0.026f + variant * 1.4f));
            int width = (y - 180) / (5 + variant);
            ImageDrawRectangle(canvas, x - width, y, width * 2, 1, Ink(0x8ebbb1));
            ImageDrawRectangle(canvas, x - width, y, 6, 1, Ink(0xc3e6ba));
        }
    }
    else
    {
        Ridge(canvas, 272, 37, variant, 0x77935d);
        Ridge(canvas, 325, 29, variant + 2, 0x426449);
        Pine(canvas, variant == 1 ? 206 : 155, 364, 132, 0x5c865e, 0x27483a);
    }

    static const int trees[][4][3] = {
        {{54, 293, 192}, {298, 289, 170}, {260, 355, 126}, {91, 359, 166}},
        {{93, 267, 137}, {263, 286, 211}, {306, 324, 122}, {51, 304, 171}},
        {{49, 239, 105}, {277, 266, 134}, {307, 327, 196}, {101, 341, 187}},
        {{118, 258, 182}, {313, 240, 136}, {245, 329, 176}, {56, 292, 116}}};
    for (int i = 0; i < 4; ++i)
    {
        const int *tree = trees[variant][i];
        Pine(canvas, tree[0], tree[1], tree[2],
             i < 2 ? 0x7c9f60 : 0x416e52, i < 2 ? 0x305843 : 0x203e36);
    }
}

static void Peak(Image *canvas, int x, int y, int height)
{
    int w = height * 3 / 4, snow = height / 3;
    Facet(canvas, x, y, x - w, y + height, x + w, y + height, 0x909baa);
    Facet(canvas, x, y, x - w / 6, y + height, x + w, y + height, 0x51586b);
    Facet(canvas, x, y, x - w / 3, y + snow, x + w / 3, y + snow, 0xfffbef);
    Facet(canvas, x, y, x - w / 15, y + snow, x + w / 3, y + snow, 0xc5deed);
    Facet(canvas, x - w / 4, y + snow - 2, x - w / 7, y + snow * 3 / 2, x, y + snow - 2, 0xfffbef);
    Facet(canvas, x, y + snow - 2, x + w / 5, y + snow * 4 / 3, x + w / 4, y + snow - 2, 0xc5deed);
}

static void Cactus(Image *canvas, int x, int y, int size)
{
    const Color green = Ink(0x526755);
    int w = size / 8;
    ImageDrawRectangle(canvas, x - w / 2, y - size, w, size, green);
    ImageDrawCircle(canvas, x, y - size, w / 2, green);
    for (int side = -1; side <= 1; side += 2)
    {
        int arm = x + side * size / 5;
        int base = y - size / 2 - side * w;
        ImageDrawLineEx(canvas, (Vector2){x, base}, (Vector2){arm, base}, w, green);
        ImageDrawRectangle(canvas, arm - w / 2, base - size / 4, w, size / 4, green);
        ImageDrawCircle(canvas, arm, base, w / 2, green);
        ImageDrawCircle(canvas, arm, base - size / 4, w / 2, green);
    }
}

static void DrawDunes(Image *canvas)
{
    // Bleached pink sand, a low sun and sparse silhouettes leave the desert open.
    ImageDrawCircle(canvas, 195, 106, 57, Ink(0xfffaeb));
    Ridge(canvas, 171, 27, 1, 0xc39985);
    Ridge(canvas, 190, 33, 4, 0xefd6bb);
    Ridge(canvas, 244, 36, 1, 0xd4ad97);
    Cactus(canvas, 97, 287, 146);
    Cactus(canvas, 156, 300, 65);
    Ridge(canvas, 302, 26, 3, 0xf8e4c9);
    Ridge(canvas, 351, 29, 0, 0xe7c7ac);
}

// Keep resource-specific silhouettes recognizable across all palettes.
static void ApplyTheme(Image *canvas, int theme, bool ocean)
{
    static const Color tints[] = {
        {255, 255, 255, 255}, {240, 218, 180, 255},
        {186, 218, 242, 255}, {250, 199, 144, 255},
        {190, 160, 252, 255}
    };
    if (theme <= 0 || theme >= (int)(sizeof(tints) / sizeof(tints[0])))
        return;

    Color tint = tints[theme];
    for (int y = 0; y < canvas->height; ++y)
    {
        for (int x = 0; x < canvas->width; ++x)
        {
            Color pixel = GetImageColor(*canvas, x, y);
            pixel.r = (unsigned char)((pixel.r * 3 + tint.r) / 4);
            pixel.g = (unsigned char)((pixel.g * 3 + tint.g) / 4);
            pixel.b = (unsigned char)((pixel.b * 3 + tint.b) / 4);
            ImageDrawPixel(canvas, x, y, pixel);
        }
    }

    if (ocean) return;
    if (theme == 1)
    {
        // Weathered engraving texture on the medieval illustrations.
        for (int y = 9; y < canvas->height; y += 14)
            for (int x = (y * 17) % 31; x < canvas->width; x += 31)
                ImageDrawLine(canvas, x, y, x + 7, y + 3, (Color){80, 56, 38, 42});
    }
    else if (theme == 2)
    {
        for (int i = 0; i < 80; ++i)
        {
            int x = (i * 97 + 31) % canvas->width;
            int y = 145 + (i * 53) % (canvas->height - 145);
            ImageDrawCircle(canvas, x, y, 3 + i % 5, (Color){237, 247, 255, 180});
        }
    }
    else if (theme == 3)
    {
        for (int i = 0; i < 18; ++i)
        {
            int x = (i * 73) % canvas->width;
            int y = 260 + (i * 41) % 156;
            ImageDrawLineEx(canvas, (Vector2){x, y}, (Vector2){x + 22, y + 4}, 2,
                            (Color){255, 220, 160, 140});
        }
    }
    else if (theme == 4)
    {
        for (int i = 0; i < 6; ++i)
        {
            int x = 25 + (i * 61) % 300, y = 265 + (i * 43) % 120;
            Facet(canvas, x, y - 16, x - 8, y, x, y + 9, 0xc3b7ff);
            Facet(canvas, x, y - 16, x + 8, y, x, y + 9, 0x8570db);
        }
    }
}

Texture2D BuildTerrainTexture(enum TileType type, int variant, int theme)
{
    static const unsigned int sky[] = {0xe7ce88, 0xd3dbb3, 0xdeb494, 0xa2c1ac, 0xc2cfda, 0xe2c8bc};
    Image canvas = GenImageColor(360, 416, Ink(sky[type]));
    if (type != TILE_DESERT && type != TILE_FOREST && variant % 2 == 0)
    {
        int x = type == TILE_MOUNTAIN ? 93 : 219 - variant * 37;
        ImageDrawCircle(&canvas, x, 71, 20, Ink(0xfff9df));
        ImageDrawCircle(&canvas, x - 19, 76, 13, Ink(0xfff9df));
        ImageDrawCircle(&canvas, x + 20, 77, 12, Ink(0xfff9df));
        ImageDrawRectangle(&canvas, x - 20, 74, 40, 16, Ink(0xfff9df));
    }
    switch (type)
    {
    case TILE_FARMLAND: DrawWheatFields(&canvas, variant); break;
    case TILE_SHEEPMEADOW: DrawPasture(&canvas, variant); break;
    case TILE_MINE: DrawClayPit(&canvas, variant); break;
    case TILE_FOREST: DrawPineValley(&canvas, variant); break;
    case TILE_MOUNTAIN:
        if (variant == 0)
        {
            Peak(&canvas, 48, 132, 173);
            Peak(&canvas, 187, 39, 266);
            Peak(&canvas, 298, 148, 157);
        }
        else if (variant == 1)
        {
            Peak(&canvas, 235, 98, 207);
            Peak(&canvas, 117, 69, 236);
            Pine(&canvas, 42, 289, 107, 0x647774, 0x3c5458);
        }
        else
        {
            Peak(&canvas, 37, 166, 139);
            Peak(&canvas, 137, 111, 194);
            Peak(&canvas, 231, 66, 239);
            Peak(&canvas, 310, 194, 111);
        }
        Ridge(&canvas, 281, 26, 4 + variant, 0x697385);
        Ridge(&canvas, 330, 29, 1 + variant, 0x424c60);
        break;
    case TILE_DESERT: DrawDunes(&canvas); break;
    }
    ApplyTheme(&canvas, theme, false);
    Texture2D texture = LoadTextureFromImage(canvas);
    UnloadImage(canvas);
    GenTextureMipmaps(&texture);
    SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
    return texture;
}

Texture2D BuildOceanTexture(int width, int height, int theme)
{
    Image sea = GenImageColor(width, height, Ink(0x648e9a));
    for (int i = 0; i < 6; ++i)
    {
        Ridge(&sea, i * height / 6, 14, i * 0.8f, i % 2 ? 0x6495a0 : 0x618f9c);
    }
    for (int i = 0; i < 17; ++i)
    {
        int x = (i * 97 + 41) % width, y = (i * 59 + 19) % height;
        Color foam = Ink(i % 3 ? 0x8ab1b5 : 0xafcccb);
        ImageDrawLineEx(&sea, (Vector2){x, y}, (Vector2){x + 14, y - 6}, 4, foam);
        ImageDrawLineEx(&sea, (Vector2){x + 14, y - 6}, (Vector2){x + 32, y}, 4, foam);
    }
    ApplyTheme(&sea, theme, true);
    Texture2D texture = LoadTextureFromImage(sea);
    UnloadImage(sea);
    GenTextureMipmaps(&texture);
    SetTextureFilter(texture, TEXTURE_FILTER_TRILINEAR);
    return texture;
}

void DrawTexturedHex(Texture2D texture, Vector2 center, float radius)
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
        rlTexCoord2f(au, av);
        rlVertex2f(a.x, a.y);
        rlTexCoord2f(bu, bv);
        rlVertex2f(b.x, b.y);
    }

    rlEnd();
    rlSetTexture(0);
}


void DrawCoastalWaves(Vector2 center, float radius, float phase)
{
    for (int i = 0; i < 5; ++i)
    {
        float x = center.x + radius * (0.25f * sinf(phase + i * 2.4f));
        float y = center.y + radius * (0.22f * i - 0.44f);
        float width = radius * 0.28f;
        Vector2 a = {x - width, y}, b = {x, y - radius * 0.05f};
        Vector2 c = {x + width, y};
        Color foam = Fade(RAYWHITE, 0.28f + 0.12f * sinf(phase + i));
        DrawLineEx(a, b, 1.5f, foam);
        DrawLineEx(b, c, 1.5f, foam);
    }
}

void DrawCloudShadow(Vector2 center, float radius, float phase)
{
    float x = center.x + radius * 0.25f * sinf(phase);
    float y = center.y - radius * 0.38f;
    DrawEllipse((int)x, (int)y, radius * 0.29f, radius * 0.10f, Fade(BLACK, 0.10f));
    DrawEllipse((int)(x + radius * 0.17f), (int)(y + radius * 0.04f),
                radius * 0.18f, radius * 0.09f, Fade(BLACK, 0.08f));
}
