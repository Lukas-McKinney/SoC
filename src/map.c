#include "map.h"
#include <stdlib.h>
#include <string.h>

static int random_int(int min, int max);
static void createRandomizedDevelopmentDeck(enum DevelopmentCardType deck[DEVELOPMENT_DECK_SIZE]);
const int centerIndex = 9;

// Generator v1 uses fixed-width unsigned arithmetic. No libc PRNG state is
// consumed by a seeded shuffle, including rejected balanced candidates.
static int shuffle_index(uint32_t *state, int count)
{
  if (!state)
  {
    return random_int(0, count);
  }
  *state += UINT32_C(0x9e3779b9);
  uint32_t x = *state;
  x = (x ^ (x >> 16)) * UINT32_C(0x21f0aaad);
  x = (x ^ (x >> 15)) * UINT32_C(0x735a2d97);
  return (int)((x ^ (x >> 15)) % (uint32_t)count);
}

static void shuffle_terrain(enum TileType types[MAX_TILES], uint32_t *state)
{
  enum TileType temp[MAX_TILES - 1] = {
      TILE_FOREST, TILE_FOREST, TILE_FOREST, TILE_FOREST,
      TILE_SHEEPMEADOW, TILE_SHEEPMEADOW, TILE_SHEEPMEADOW, TILE_SHEEPMEADOW,
      TILE_FARMLAND, TILE_FARMLAND, TILE_FARMLAND, TILE_FARMLAND,
      TILE_MOUNTAIN, TILE_MOUNTAIN, TILE_MOUNTAIN, TILE_MINE,
      TILE_MINE, TILE_MINE};

  for (int i = MAX_TILES - 2; i > 0; i--)
  {
    int swap_index = shuffle_index(state, i + 1);

    enum TileType tmp = temp[i];
    temp[i] = temp[swap_index];
    temp[swap_index] = tmp;
  }

  int j = 0;
  for (int i = 0; i < MAX_TILES; i++)
  {
    if (i == centerIndex)
    {
      types[i] = TILE_DESERT;
    }
    else
    {
      types[i] = temp[j];
      j++;
    }
  }
}

static void shuffle_numbers(int diceNumbers[MAX_TILES], uint32_t *state)
{
  int temp[MAX_TILES - 1] = {
      2,
      3, 3,
      4, 4,
      5, 5,
      6, 6,
      8, 8,
      9, 9,
      10, 10,
      11, 11,
      12};

  for (int i = MAX_TILES - 2; i > 0; i--)
  {
    int swap_index = shuffle_index(state, i + 1);

    int tmp = temp[i];
    temp[i] = temp[swap_index];
    temp[swap_index] = tmp;
  }

  int j = 0;
  for (int i = 0; i < MAX_TILES; i++)
  {
    if (i == centerIndex)
    {
      diceNumbers[i] = 0;
    }
    else
    {
      diceNumbers[i] = temp[j];
      j++;
    }
  }
}

void createRandomizedTileTypes(enum TileType types[MAX_TILES])
{
  shuffle_terrain(types, NULL);
}

void createRandomizedDiceNumbers(int diceNumbers[MAX_TILES])
{
  shuffle_numbers(diceNumbers, NULL);
}

static bool red_token(int number)
{
  return number == 6 || number == 8;
}

static bool separated(const int numbers[MAX_TILES])
{
  // Rows of 3, 4, 5, 4, 3. Check right and both downward neighbors once.
  const int starts[] = {0, 3, 7, 12, 16, MAX_TILES};
  for (int row = 0; row < 5; row++)
  {
    const int end = starts[row + 1];
    for (int i = starts[row]; i < end; i++)
    {
      if (!red_token(numbers[i]))
      {
        continue;
      }
      if (i + 1 < end && red_token(numbers[i + 1]))
      {
        return false;
      }
      if (row < 4)
      {
        int left = end + i - starts[row] - (row >= 2);
        for (int j = left; j <= left + 1; j++)
        {
          if (j >= end && j < starts[row + 2] && red_token(numbers[j]))
          {
            return false;
          }
        }
      }
    }
  }
  return true;
}

bool mapParseLayout(const char *code, struct BoardLayout *layout)
{
  if (!code || !layout)
  {
    return false;
  }
  struct BoardLayout parsed = {0};
  if (strncmp(code, "v1-classic-", 11) == 0)
  {
    code += 11;
  }
  else if (strncmp(code, "v1-balanced-", 12) == 0)
  {
    code += 12;
    parsed.preset = BOARD_BALANCED;
  }
  else
  {
    return false;
  }
  if (!*code)
  {
    return false;
  }
  while (*code)
  {
    unsigned digit = (unsigned)(*code++ - '0');
    if (digit > 9 || parsed.seed > (UINT32_MAX - digit) / 10)
    {
      return false;
    }
    parsed.seed = parsed.seed * 10 + digit;
  }
  *layout = parsed;
  return true;
}

bool mapGenerateLayout(struct MapSetupConfig *config, struct BoardLayout *layout)
{
  if (!config || !layout || (layout->preset != BOARD_CLASSIC && layout->preset != BOARD_BALANCED))
  {
    return false;
  }
  uint32_t state = layout->seed;
  layout->usedFallback = false;
  shuffle_terrain(config->tileTypes, &state);
  for (int attempt = 0; attempt < 128; attempt++)
  {
    shuffle_numbers(config->diceNumbers, &state);
    if (layout->preset == BOARD_CLASSIC || separated(config->diceNumbers))
    {
      return true;
    }
  }

  // Four nonadjacent outer tiles guarantee a legal result even at the limit.
  const int targets[] = {0, 2, 16, 18};
  int *numbers = config->diceNumbers;
  for (int k = 0; k < 4; k++)
  {
    const int target = targets[k];
    if (!red_token(numbers[target]))
    {
      for (int j = 0; j < MAX_TILES; j++)
      {
        if (j != 0 && j != 2 && j != 16 && j != 18 && red_token(numbers[j]))
        {
          int tmp = numbers[target];
          numbers[target] = numbers[j];
          numbers[j] = tmp;
          break;
        }
      }
    }
  }
  layout->usedFallback = true;
  return true;
}

bool mapCreateSeededSetup(struct MapSetupConfig *config, struct BoardLayout *layout)
{
  if (!mapGenerateLayout(config, layout))
  {
    return false;
  }
  createRandomizedDevelopmentDeck(config->developmentDeck);
  config->setupStartPlayer = (enum PlayerType)random_int(0, MAX_PLAYERS);
  config->thiefTileId = centerIndex;
  return true;
}

bool setupMap(struct Map *map)
{
  struct MapSetupConfig config;

  if (!mapCreateRandomSetupConfig(&config))
  {
    return false;
  }

  return setupMapFromConfig(map, &config);
}

bool mapCreateRandomSetupConfig(struct MapSetupConfig *config)
{
  if (config == NULL)
  {
    return false;
  }

  createRandomizedTileTypes(config->tileTypes);
  createRandomizedDiceNumbers(config->diceNumbers);
  createRandomizedDevelopmentDeck(config->developmentDeck);
  config->setupStartPlayer = (enum PlayerType)random_int(0, MAX_PLAYERS);
  config->thiefTileId = centerIndex;
  return true;
}

bool setupMapFromConfig(struct Map *map, const struct MapSetupConfig *config)
{
  if (map == NULL || config == NULL)
  {
    return false;
  }

  memset(map, 0, sizeof(*map));

  for (int i = 0; i < MAX_SIDES; i++)
  {
    map->sides[i].id = i;
    map->sides[i].isset = false;
    map->sides[i].player = PLAYER_NONE;
  }

  for (int i = 0; i < MAX_CORNERS; i++)
  {
    map->corners[i].id = i;
    map->corners[i].structure = STRUCTURE_NONE;
    map->corners[i].owner = PLAYER_NONE;
  }

  for (int i = 0; i < MAX_PLAYERS; i++)
  {
    map->players[i].type = (enum PlayerType)i;
    map->players[i].controlMode = PLAYER_CONTROL_HUMAN;
    map->players[i].aiDifficulty = AI_DIFFICULTY_EASY;
    for (int resource = 0; resource < 5; resource++)
    {
      map->players[i].resources[resource] = 0;
    }
    for (int card = 0; card < DEVELOPMENT_CARD_COUNT; card++)
    {
      map->players[i].developmentCards[card] = 0;
      map->players[i].newlyPurchasedDevelopmentCards[card] = 0;
    }
    map->players[i].playedKnightCount = 0;
  }

  map->setupStartPlayer = config->setupStartPlayer;
  map->currentPlayer = map->setupStartPlayer;
  map->winner = PLAYER_NONE;
  map->phase = GAME_PHASE_SETUP;
  map->setupStep = 0;
  map->setupNeedsRoad = false;
  map->setupSettlementTileId = -1;
  map->setupSettlementCornerIndex = -1;
  map->lastDiceRoll = 0;
  map->rolledThisTurn = false;
  map->awaitingThiefPlacement = false;
  map->awaitingThiefVictimSelection = false;
  for (int i = 0; i < MAX_PLAYERS; i++)
  {
    map->discardRemaining[i] = 0;
  }
  map->developmentDeckCount = DEVELOPMENT_DECK_SIZE;
  map->playedDevelopmentCardThisTurn = false;
  map->freeRoadPlacementsRemaining = 0;
  map->largestArmyOwner = PLAYER_NONE;
  map->longestRoadOwner = PLAYER_NONE;
  map->longestRoadLength = 0;
 
  for (int i = 0; i < MAX_TILES; i++)
  {
    map->tiles[i].id = i;
    map->tiles[i].diceNumber = config->diceNumbers[i];
    map->tiles[i].type = config->tileTypes[i];

    for (int j = 0; j < 6; j++)
    {
      map->tiles[i].sides[j].id = j;
      map->tiles[i].sides[j].isset = false;
      map->tiles[i].sides[j].player = PLAYER_NONE;

      map->tiles[i].corners[j].id = j;
      map->tiles[i].corners[j].structure = STRUCTURE_NONE;
      map->tiles[i].corners[j].owner = PLAYER_NONE;
    }
  }

  for (int i = 0; i < DEVELOPMENT_DECK_SIZE; i++)
  {
    map->developmentDeck[i] = config->developmentDeck[i];
  }

  map->thiefTileId = config->thiefTileId;

  return true;
}

static int random_int(int min, int max) { return min + rand() % (max - min); }

static void createRandomizedDevelopmentDeck(enum DevelopmentCardType deck[DEVELOPMENT_DECK_SIZE])
{
  enum DevelopmentCardType ordered[DEVELOPMENT_DECK_SIZE] = {
      DEVELOPMENT_CARD_KNIGHT, DEVELOPMENT_CARD_KNIGHT, DEVELOPMENT_CARD_KNIGHT,
      DEVELOPMENT_CARD_KNIGHT, DEVELOPMENT_CARD_KNIGHT, DEVELOPMENT_CARD_KNIGHT,
      DEVELOPMENT_CARD_KNIGHT, DEVELOPMENT_CARD_KNIGHT, DEVELOPMENT_CARD_KNIGHT,
      DEVELOPMENT_CARD_KNIGHT, DEVELOPMENT_CARD_KNIGHT, DEVELOPMENT_CARD_KNIGHT,
      DEVELOPMENT_CARD_KNIGHT, DEVELOPMENT_CARD_KNIGHT, DEVELOPMENT_CARD_VICTORY_POINT,
      DEVELOPMENT_CARD_VICTORY_POINT, DEVELOPMENT_CARD_VICTORY_POINT,
      DEVELOPMENT_CARD_VICTORY_POINT, DEVELOPMENT_CARD_VICTORY_POINT,
      DEVELOPMENT_CARD_ROAD_BUILDING, DEVELOPMENT_CARD_ROAD_BUILDING,
      DEVELOPMENT_CARD_YEAR_OF_PLENTY, DEVELOPMENT_CARD_YEAR_OF_PLENTY,
      DEVELOPMENT_CARD_MONOPOLY, DEVELOPMENT_CARD_MONOPOLY};

  for (int i = DEVELOPMENT_DECK_SIZE - 1; i > 0; i--)
  {
    const int swapIndex = random_int(0, i + 1);
    const enum DevelopmentCardType card = ordered[i];
    ordered[i] = ordered[swapIndex];
    ordered[swapIndex] = card;
  }

  for (int i = 0; i < DEVELOPMENT_DECK_SIZE; i++)
  {
    deck[i] = ordered[i];
  }
}
