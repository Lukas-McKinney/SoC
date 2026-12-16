#include "map.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SAMPLE_SIZE 1000

struct Distribution
{
    int adjacent;
    int fallbacks;
    int resourceSpread[SAMPLE_SIZE];
    int bestIntersection[SAMPLE_SIZE];
    uint32_t fingerprint;
};

static int compare_ints(const void *left, const void *right)
{
    return *(const int *)left - *(const int *)right;
}

static void measure(const struct MapSetupConfig *setup, struct Distribution *stats, int seed)
{
    // Integer coordinates of a point-up hexagon, in half-widths and half-radii.
    const int dx[] = {0, 1, 1, 0, -1, -1};
    const int dy[] = {-2, -1, 1, 2, 1, -1};
    int corners[11][17] = {0};
    int red[11][17] = {0};
    int terrain[6] = {0};
    int numbers[13] = {0};
    int production[6] = {0};
    bool adjacent = false;
    int i = 0;
    for (int r = -2; r <= 2; r++)
    {
        for (int q = -2; q <= 2; q++)
        {
            if (abs(q + r) > 2)
            {
                continue;
            }
            int type = setup->tileTypes[i];
            int roll = setup->diceNumbers[i++];
            assert(type >= 0 && type <= TILE_DESERT && roll >= 0 && roll <= 12);
            assert((roll == 0) == (type == TILE_DESERT));
            terrain[type]++;
            numbers[roll]++;
            stats->fingerprint = (stats->fingerprint ^ (unsigned)(type * 16 + roll)) * UINT32_C(16777619);
            int pips = roll ? 6 - abs(roll - 7) : 0;
            production[type] += pips;
            for (int k = 0; k < 6; k++)
            {
                int x = 5 + 2*q + r + dx[k];
                int y = 8 + 3*r + dy[k];
                corners[x][y] += pips;
                if (pips == 5 && ++red[x][y] > 1)
                {
                    adjacent = true;
                }
                if (corners[x][y] > stats->bestIntersection[seed])
                {
                    stats->bestIntersection[seed] = corners[x][y];
                }
            }
        }
    }
    const int expectedTerrain[] = {4, 4, 3, 4, 3, 1};
    const int expectedNumbers[] = {1, 0, 1, 2, 2, 2, 2, 0, 2, 2, 2, 2, 1};
    assert(i == MAX_TILES && setup->tileTypes[9] == TILE_DESERT);
    assert(!memcmp(terrain, expectedTerrain, sizeof(terrain)));
    assert(!memcmp(numbers, expectedNumbers, sizeof(numbers)));
    stats->adjacent += adjacent;
    qsort(production, 5, sizeof(int), compare_ints);
    stats->resourceSpread[seed] = production[4] - production[0];
}

static void report(const char *label, int values[SAMPLE_SIZE])
{
    qsort(values, SAMPLE_SIZE, sizeof(int), compare_ints);
    printf("%s p10/50/90 = %d/%d/%d\n", label, values[99], values[499], values[899]);
}

int main(void)
{
    struct BoardLayout layout;
    assert(mapParseLayout("v1-balanced-4294967295", &layout));
    assert(layout.seed == UINT32_MAX && layout.preset == BOARD_BALANCED);
    assert(mapParseLayout("v1-classic-0", &layout) && layout.seed == 0);
    assert(!mapParseLayout("v1-balanced-4294967296", &layout));
    assert(!mapParseLayout("v1-classic-1x", &layout));
    assert(!mapParseLayout("v1-classic-", &layout));
    assert(!mapParseLayout("v2-classic-0", &layout));

    for (int preset = BOARD_CLASSIC; preset <= BOARD_BALANCED; preset++)
    {
        struct Distribution stats = {.fingerprint = UINT32_C(2166136261)};
        for (int seed = 0; seed < SAMPLE_SIZE; seed++)
        {
            layout = (struct BoardLayout){.seed = seed, .preset = preset};
            struct MapSetupConfig a = {0}, b = {0};
            srand(123);
            int next = rand();
            srand(123);
            assert(mapGenerateLayout(&a, &layout));
            assert(next == rand());
            assert(mapCreateSeededSetup(&b, &layout));
            assert(!memcmp(a.tileTypes, b.tileTypes, sizeof(a.tileTypes)));
            assert(!memcmp(a.diceNumbers, b.diceNumbers, sizeof(a.diceNumbers)));
            stats.fallbacks += layout.usedFallback;
            measure(&a, &stats, seed);
        }
        printf("%s fingerprint %08x, adjacent %d, fallback %d\n",
               preset == BOARD_CLASSIC ? "Classic" : "Balanced",
               stats.fingerprint, stats.adjacent, stats.fallbacks);
        // Lock the ordered terrain/token pairs for all v1 seeds in this sample.
        const uint32_t expected = preset == BOARD_CLASSIC ? UINT32_C(0x85f21c3b) : UINT32_C(0x85538e5d);
        assert(stats.fingerprint == expected);
        assert(preset == BOARD_CLASSIC || stats.adjacent == 0);
        report("Resource spread", stats.resourceSpread);
        report("Best opening", stats.bestIntersection);
    }
    return 0;
}
