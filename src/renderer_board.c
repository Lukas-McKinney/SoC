#include "board_rules.h"
#include "debug_log.h"
#include "game_logic.h"
#include "localization.h"
#include "match_session.h"
#include "renderer_internal.h"
#include "match_effects.h"
#include "renderer_tiles.h"
#include "ui_state.h"
#include "turn_controls.h"

#include <math.h>
#include <raylib.h>
#include <raymath.h>
#include <stdio.h>
#include <stdlib.h>

bool gAssetsLoaded = false;
// One composition per occurrence on a standard board. Variants never consume game RNG.
static const int kVariantCount[TILE_DESERT + 1] = {
    [TILE_FARMLAND] = 4, [TILE_SHEEPMEADOW] = 4, [TILE_MINE] = 3,
    [TILE_FOREST] = 4, [TILE_MOUNTAIN] = 3, [TILE_DESERT] = 1};
static Texture2D gTileTextures[TILE_DESERT + 1][4];
static Texture2D gOceanTexture;
static int gLoadedTheme = -1;
static Font gUiFont;
static bool gUiFontLoaded = false;
static RenderTexture2D gUiLayerTexture = {0};
static bool gUiLayerTextureLoaded = false;
static int gUiLayerTextureWidth = 0;
static int gUiLayerTextureHeight = 0;

static void EnsureUiLayerRenderTexture(void);
static void DrawMapUiLayer(const struct Map *map);
static bool HasAxialCoord(const struct AxialCoord *coords, int count, struct AxialCoord target);
static float GetRoadPlacementPopAmount(Vector2 center, float radius, int sideIndex);
static float GetStructurePlacementPopAmount(Vector2 center, float radius, int cornerIndex);
static float ClampAnimation01(float value);
static float EaseOutBack(float t);
static int HexDistance(struct AxialCoord coord);
static bool GetBoardCreationTransform(struct AxialCoord coord, Vector2 origin, Vector2 finalCenter, float finalRadius, Vector2 *animatedCenter, float *animatedRadius);
static Font LoadUiFont(const char *fontPath);

#define UI_FONT_SPACING(fontSize) ((float)(fontSize) * 0.04f)
#define UI_FONT_ASCII_FIRST 32
#define UI_FONT_ASCII_LAST 126
#define UI_FONT_EXTRA_GLYPH_COUNT 7

static Font LoadUiFont(const char *fontPath)
{
    static const int kExtraCodepoints[UI_FONT_EXTRA_GLYPH_COUNT] = {
        0x00C4, /* Ä */
        0x00D6, /* Ö */
        0x00DC, /* Ü */
        0x00DF, /* ß */
        0x00E4, /* ä */
        0x00F6, /* ö */
        0x00FC  /* ü */
    };
    int codepoints[(UI_FONT_ASCII_LAST - UI_FONT_ASCII_FIRST + 1) + UI_FONT_EXTRA_GLYPH_COUNT];
    int index = 0;

    for (int codepoint = UI_FONT_ASCII_FIRST; codepoint <= UI_FONT_ASCII_LAST; codepoint++)
    {
        codepoints[index++] = codepoint;
    }

    for (int i = 0; i < UI_FONT_EXTRA_GLYPH_COUNT; i++)
    {
        codepoints[index++] = kExtraCodepoints[i];
    }

    return LoadFontEx(fontPath, 32, codepoints, index);
}

static void UnloadBoardTextures(void)
{
    if (gLoadedTheme < 0) return;
    for (int type = TILE_FARMLAND; type <= TILE_DESERT; ++type)
        for (int v = 0; v < kVariantCount[type]; ++v)
            UnloadTexture(gTileTextures[type][v]);
    UnloadTexture(gOceanTexture);
    gLoadedTheme = -1;
}

static void RefreshBoardTheme(void)
{
    int theme = gTurnControls.boardTheme;
    if (theme == gLoadedTheme) return;
    UnloadBoardTextures();
    for (int type = TILE_FARMLAND; type <= TILE_DESERT; ++type)
        for (int v = 0; v < kVariantCount[type]; ++v)
            gTileTextures[type][v] = BuildTerrainTexture((enum TileType)type, v, theme);
    gOceanTexture = BuildOceanTexture(384, 332, theme);
    gLoadedTheme = theme;
}

void LoadRendererAssets(void)
{
    if (gAssetsLoaded)
    {
        return;
    }

    RefreshBoardTheme();
#if defined(__linux__)
    const char *fontPath = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
#else
    const char *fontPath = "C:/Windows/Fonts/georgia.ttf";
#endif
    if (FileExists(fontPath))
    {
        gUiFont = LoadUiFont(fontPath);
        if (gUiFont.texture.id != 0)
        {
            SetTextureFilter(gUiFont.texture, TEXTURE_FILTER_BILINEAR);
            gUiFontLoaded = true;
        }
    }
    EnsureUiLayerRenderTexture();
    gAssetsLoaded = true;
}

void UnloadRendererAssets(void)
{
    if (!gAssetsLoaded)
    {
        return;
    }

    UnloadBoardTextures();
    if (gUiFontLoaded)
    {
        UnloadFont(gUiFont);
        gUiFontLoaded = false;
    }
    if (gUiLayerTextureLoaded)
    {
        UnloadRenderTexture(gUiLayerTexture);
        gUiLayerTextureLoaded = false;
        gUiLayerTextureWidth = 0;
        gUiLayerTextureHeight = 0;
    }
    gAssetsLoaded = false;
}

Font RendererGetUiFont(void)
{
    return gUiFontLoaded ? gUiFont : GetFontDefault();
}

void DrawUiText(const char *text, float x, float y, int fontSize, Color color)
{
    DrawTextEx(RendererGetUiFont(), text, (Vector2){x, y}, (float)fontSize, UI_FONT_SPACING(fontSize), color);
}

int MeasureUiText(const char *text, int fontSize)
{
    return (int)MeasureTextEx(RendererGetUiFont(), text, (float)fontSize, UI_FONT_SPACING(fontSize)).x;
}

// Fit the seven-hex island between the HUD panels without changing logical board keys.
static float gBoardZoom = 1.0f;
static Vector2 gBoardPan;

Rectangle GetBoardViewport(void)
{
    const Rectangle log = GetGameLogBounds();
    const Rectangle resources = GetPlayerPanelBounds();
    const float left = log.x + log.width + 10;
    const float right = resources.x - 10;
    const float top = GetBoardNoticeBounds().y + 6;
    // Keep the ports clear of raised cards without shifting the board on a draw.
    const float bottom = GetDevelopmentHandArea().y - 6;
    return (Rectangle){left, top, right - left, bottom - top};
}

void ResetBoardCamera(void)
{
    gBoardZoom = 1.0f;
    gBoardPan = (Vector2){0};
}

Camera2D GetBoardCamera(void)
{
    const Rectangle view = GetBoardViewport();
    const float widthScale = view.width / (7 * sqrtf(3) * BOARD_HEX_RADIUS);
    const float heightScale = view.height / (11 * BOARD_HEX_RADIUS);
    return (Camera2D){
        .offset = {view.x + view.width / 2, view.y + view.height / 2},
        .target = {GetScreenWidth() * BOARD_ORIGIN_X_FACTOR + gBoardPan.x,
                   GetScreenHeight() * BOARD_ORIGIN_Y_FACTOR + gBoardPan.y},
        .zoom = gBoardZoom * fminf(1, fminf(widthScale, heightScale))};
}

void AdjustBoardCamera(Vector2 cursor, float wheel, Vector2 drag)
{
    const Camera2D before = GetBoardCamera();
    const Vector2 anchor = GetScreenToWorld2D(cursor, before);
    gBoardZoom = fminf(3.0f, fmaxf(1.0f, gBoardZoom * powf(1.15f, wheel)));
    if (gBoardZoom == 1.0f)
    {
        ResetBoardCamera();
        return;
    }
    const Camera2D after = GetBoardCamera();
    const Vector2 shifted = GetScreenToWorld2D(cursor, after);
    const float limit = 5 * BOARD_HEX_RADIUS;
    gBoardPan.x = Clamp(gBoardPan.x + anchor.x - shifted.x - drag.x / after.zoom, -limit, limit);
    gBoardPan.y = Clamp(gBoardPan.y + anchor.y - shifted.y - drag.y / after.zoom, -limit, limit);
}

void HandleBoardCameraInput(const struct Map *map)
{
    if (uiIsSettingsMenuOpen() || uiIsTradeMenuOpen() || uiIsPlayerTradeMenuOpen() ||
        uiIsDevelopmentPlayConfirmOpen() || uiIsDevelopmentPurchaseConfirmOpen() ||
        gameHasPendingDiscards(map) || gameNeedsThiefVictimSelection(map) ||
        matchSessionHasPendingTradeOfferForLocalResponse(matchSessionGetActive()))
    {
        return;
    }
    const Vector2 mouse = GetMousePosition();
    if (IsKeyPressed(KEY_HOME))
    {
        ResetBoardCamera();
    }
    else if (CheckCollisionPointRec(mouse, GetBoardViewport()))
    {
        const float wheel = GetMouseWheelMove();
        const bool drag = IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
        if (wheel != 0 || drag)
        {
            AdjustBoardCamera(mouse, wheel, drag ? GetMouseDelta() : (Vector2){0});
        }
    }
}

void DrawMap(const struct Map *map)
{
    if (!gAssetsLoaded || map == NULL)
    {
        return;
    }

    const float radius = BOARD_HEX_RADIUS;
    const Vector2 origin = {(float)GetScreenWidth() * BOARD_ORIGIN_X_FACTOR, (float)GetScreenHeight() * BOARD_ORIGIN_Y_FACTOR};
    const int recentRollValue = uiGetRecentRollHighlightValue();
    const float recentRollHighlightProgress = uiGetRecentRollHighlightProgress();
    const float uiFadeProgress = uiGetBoardUiFadeProgress();
    const bool boardCreationAnimating = uiIsBoardCreationAnimating();
    const struct MatchSession *activeSession = matchSessionGetActive();
    if (uiNeedsHandoff(activeSession))
    {
        const enum PlayerType next = uiHotseatDecision(activeSession);
        const int cx = GetScreenWidth() / 2;
        const int cy = GetScreenHeight() / 2;
        const char *title = TextFormat(loc("Pass to %s"), locPlayerName(next));
        const char *hint = loc("Click or press Space when ready");
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), (Color){33, 45, 54, 255});
        DrawCircle(cx, cy - 74, 24, PlayerColor(next));
        DrawPlayerMark((Vector2){cx, cy - 74}, 16, next);
        DrawCircleLines(cx, cy - 74, 24, RAYWHITE);
        DrawUiText(title, cx - MeasureUiText(title, 38) / 2, cy - 18, 38, RAYWHITE);
        DrawUiText(hint, cx - MeasureUiText(hint, 20) / 2, cy + 44, 20, LIGHTGRAY);
        return;
    }
    if (activeSession && activeSession->market.active && tradeViewer(activeSession) != PLAYER_NONE)
    {
        tradeUiDraw(activeSession);
        return;
    }
    const bool showPlacementPreviews = activeSession != NULL &&
                                       matchSessionLocalCanActOnCurrentDecision(activeSession);

    struct AxialCoord oceanCoords[HEX_CORNERS * 6];
    int oceanCount = 0;
    const struct AxialCoord directions[HEX_CORNERS] = {
        {1, 0}, {1, -1}, {0, -1}, {-1, 0}, {-1, 1}, {0, 1}};

    for (int i = 0; i < LAND_TILE_COUNT; i++)
    {
        for (int dir = 0; dir < HEX_CORNERS; dir++)
        {
            struct AxialCoord candidate = {
                kLandCoords[i].q + directions[dir].q,
                kLandCoords[i].r + directions[dir].r};

            if (HasAxialCoord(kLandCoords, LAND_TILE_COUNT, candidate) ||
                HasAxialCoord(oceanCoords, oceanCount, candidate))
            {
                continue;
            }

            oceanCoords[oceanCount++] = candidate;
        }
    }

    RefreshBoardTheme();
    const float weatherPhase = gTurnControls.reduceMotion ? 0.0f : (float)GetTime() * 0.65f;
    const Rectangle view = GetBoardViewport();
    BeginScissorMode((int)view.x, (int)view.y, (int)view.width, (int)view.height);
    BeginMode2D(GetBoardCamera());
    for (int i = 0; i < oceanCount; i++)
    {
        Vector2 center = AxialToWorld(oceanCoords[i], origin, radius);
        float animatedRadius = radius;
        if (!GetBoardCreationTransform(oceanCoords[i], origin, center, radius, &center, &animatedRadius))
        {
            continue;
        }

        DrawTexturedHex(gOceanTexture, center, animatedRadius * 1.02f);
        if (!gTurnControls.lowEffects)
            DrawCoastalWaves(center, animatedRadius, weatherPhase + i * 0.7f);

        for (int portIndex = 0; portIndex < PORT_VISUAL_COUNT; portIndex++)
        {
            if (kPorts[portIndex].oceanCoord.q == oceanCoords[i].q &&
                kPorts[portIndex].oceanCoord.r == oceanCoords[i].r)
            {
                DrawPort(&kPorts[portIndex], center, animatedRadius);
            }
        }

        DrawPolyLinesEx(center, HEX_CORNERS, animatedRadius, -30.0f, 3.0f, Fade((Color){54, 91, 102, 255}, 0.92f));
    }

    Vector2 robberCenter = {0};
    float robberRadius = 0;
    int occurrences[TILE_DESERT + 1] = {0};
    for (int i = 0; i < LAND_TILE_COUNT; i++)
    {
        const struct Tile *tile = &map->tiles[i];
        // Count hidden tiles too, so art stays fixed throughout the intro.
        const int variant = occurrences[tile->type]++ % kVariantCount[tile->type];
        Vector2 center = AxialToWorld(kLandCoords[i], origin, radius);
        float animatedRadius = radius;
        if (!GetBoardCreationTransform(kLandCoords[i], origin, center, radius, &center, &animatedRadius))
        {
            continue;
        }

        DrawTexturedHex(gTileTextures[tile->type][variant], center, animatedRadius);
        if (!gTurnControls.lowEffects && i % 3 == 0)
            DrawCloudShadow(center, animatedRadius, weatherPhase + i * 0.7f);

        DrawPolyLinesEx(center, HEX_CORNERS, animatedRadius, -30.0f, 2.5f, Fade((Color){81, 65, 49, 255}, 0.95f));

        if (recentRollHighlightProgress > 0.0f &&
            tile->diceNumber == recentRollValue &&
            tile->type != TILE_DESERT &&
            map->thiefTileId != tile->id)
        {
            DrawTileHighlightBorder(center, animatedRadius, (Color){177, 219, 108, 255}, (Color){74, 134, 56, 255}, recentRollHighlightProgress);
        }

        if (map->thiefTileId == tile->id && tile->type != TILE_DESERT)
        {
            DrawTileHighlightWash(center, animatedRadius, (Color){238, 92, 81, 255}, 1.0f);
            DrawTileHighlightBorder(center, animatedRadius, (Color){255, 120, 100, 255}, (Color){200, 50, 40, 255}, 1.0f);
        }

        if (tile->diceNumber > 0 && !gameIsSetupSettlementTurn(map) && !gameIsSetupRoadTurn(map))
        {
            DrawNumberToken(tile->diceNumber, center, animatedRadius);
        }

        if (map->thiefTileId == tile->id)
        {
            robberCenter = uiIsBoardCreationAnimating() ? center : matchEffectsRobberPosition(origin, radius, tile->id);
            robberRadius = animatedRadius;
        }

        if (showPlacementPreviews && gameCanMoveThiefToTile(map, tile->id))
        {
            const bool hovered = tile->id == gHoveredTileId;
            DrawPolyLinesEx(center, HEX_CORNERS, animatedRadius * 0.93f, -30.0f, hovered ? 5.0f : 3.0f, hovered ? (Color){236, 194, 65, 255} : Fade((Color){236, 194, 65, 255}, 0.55f));
            DrawPoly(center, HEX_CORNERS, animatedRadius * 0.94f, -30.0f, hovered ? Fade((Color){247, 220, 119, 255}, 0.16f) : Fade((Color){247, 220, 119, 255}, 0.07f));
        }
    }

    if (!boardCreationAnimating)
    {
        for (int tileId = 0; tileId < LAND_TILE_COUNT; tileId++)
        {
            const struct Tile *tile = &map->tiles[tileId];
            Vector2 center = AxialToWorld(kLandCoords[tileId], origin, radius);
            for (int sideIndex = 0; sideIndex < HEX_CORNERS; sideIndex++)
            {
                if (tile->sides[sideIndex].isset && IsCanonicalSharedEdge(tileId, sideIndex))
                {
                    DrawRoad(center, radius, sideIndex, tile->sides[sideIndex].player, true, false, false, GetRoadPlacementPopAmount(center, radius, sideIndex));
                }
            }
        }

        if (showPlacementPreviews && gBuildMode == BUILD_MODE_ROAD)
        {
            for (int tileId = 0; tileId < LAND_TILE_COUNT; tileId++)
            {
                Vector2 center = AxialToWorld(kLandCoords[tileId], origin, radius);
                for (int sideIndex = 0; sideIndex < HEX_CORNERS; sideIndex++)
                {
                    if (!IsCanonicalSharedEdge(tileId, sideIndex) ||
                        IsSharedEdgeOccupied(map, tileId, sideIndex) ||
                        !boardIsValidRoadPlacement(map, tileId, sideIndex, map->currentPlayer, origin, radius) ||
                        (map->phase == GAME_PHASE_SETUP &&
                         !boardEdgeTouchesCorner(tileId, sideIndex, map->setupSettlementTileId, map->setupSettlementCornerIndex, origin, radius)))
                    {
                        continue;
                    }

                    const bool hovered = tileId == gHoveredTileId && sideIndex == gHoveredSideIndex;
                    DrawRoad(center, radius, sideIndex, map->currentPlayer, false, true, hovered, 0.0f);
                }
            }
        }

        for (int tileId = 0; tileId < LAND_TILE_COUNT; tileId++)
        {
            const struct Tile *tile = &map->tiles[tileId];
            Vector2 center = AxialToWorld(kLandCoords[tileId], origin, radius);
            for (int cornerIndex = 0; cornerIndex < HEX_CORNERS; cornerIndex++)
            {
                if (tile->corners[cornerIndex].structure != STRUCTURE_NONE && IsCanonicalSharedCorner(tileId, cornerIndex))
                {
                    DrawStructure(center, radius, cornerIndex, tile->corners[cornerIndex].owner, tile->corners[cornerIndex].structure, false, false, GetStructurePlacementPopAmount(center, radius, cornerIndex));
                }
            }
        }

        if (showPlacementPreviews && (gBuildMode == BUILD_MODE_SETTLEMENT || gBuildMode == BUILD_MODE_CITY))
        {
            int settlementPreviewCount = 0;
            for (int tileId = 0; tileId < LAND_TILE_COUNT; tileId++)
            {
                Vector2 center = AxialToWorld(kLandCoords[tileId], origin, radius);
                for (int cornerIndex = 0; cornerIndex < HEX_CORNERS; cornerIndex++)
                {
                    if (!IsCanonicalSharedCorner(tileId, cornerIndex))
                    {
                        continue;
                    }

                    bool valid = false;
                    enum StructureType previewStructure = STRUCTURE_TOWN;
                    if (gBuildMode == BUILD_MODE_SETTLEMENT)
                    {
                        valid = boardIsValidSettlementPlacement(map, tileId, cornerIndex, map->currentPlayer, origin, radius);
                        previewStructure = STRUCTURE_TOWN;
                    }
                    else
                    {
                        valid = boardIsValidCityPlacement(map, tileId, cornerIndex, map->currentPlayer);
                        previewStructure = STRUCTURE_CITY;
                    }

                    if (!valid)
                    {
                        continue;
                    }

                    if (gBuildMode == BUILD_MODE_SETTLEMENT)
                    {
                        settlementPreviewCount++;
                    }

                    const bool hovered = tileId == gHoveredCornerTileId && cornerIndex == gHoveredCornerIndex;
                    DrawStructure(center, radius, cornerIndex, map->currentPlayer, previewStructure, true, hovered, 0.0f);
                }
            }

            if (gBuildMode == BUILD_MODE_SETTLEMENT && gHoveredCornerTileId >= 0 && gHoveredCornerIndex >= 0)
            {
                const char *reason = boardGetSettlementPlacementFailureReason(map, gHoveredCornerTileId, gHoveredCornerIndex, map->currentPlayer, origin, radius);
                static int lastLoggedTile = -1;
                static int lastLoggedCorner = -1;
                static enum PlayerType lastLoggedPlayer = PLAYER_NONE;
                static float lastLoggedTime = 0.0f;
                const float now = (float)GetTime();

                if (reason != NULL &&
                    (gHoveredCornerTileId != lastLoggedTile ||
                     gHoveredCornerIndex != lastLoggedCorner ||
                     map->currentPlayer != lastLoggedPlayer ||
                     now - lastLoggedTime > 0.5f))
                {
                    debugLog("RENDER", "settlement preview invalid tile=%d corner=%d player=%d reason=%s validPreviewCount=%d",
                             gHoveredCornerTileId,
                             gHoveredCornerIndex,
                             map->currentPlayer,
                             reason,
                             settlementPreviewCount);
                    lastLoggedTile = gHoveredCornerTileId;
                    lastLoggedCorner = gHoveredCornerIndex;
                    lastLoggedPlayer = map->currentPlayer;
                    lastLoggedTime = now;
                }
            }
        }
    }

    if (robberRadius > 0) DrawThief(robberCenter, robberRadius);
    EndMode2D();
    EndScissorMode();
    if (uiFadeProgress > 0.0f)
    {
        if (uiFadeProgress >= 0.995f)
        {
            DrawMapUiLayer(map);
        }
        else
        {
            EnsureUiLayerRenderTexture();
            if (gUiLayerTextureLoaded)
            {
                BeginTextureMode(gUiLayerTexture);
                ClearBackground(BLANK);
                DrawMapUiLayer(map);
                EndTextureMode();

                DrawTexturePro(
                    gUiLayerTexture.texture,
                    (Rectangle){0.0f, 0.0f, (float)gUiLayerTexture.texture.width, -(float)gUiLayerTexture.texture.height},
                    (Rectangle){0.0f, 0.0f, (float)gUiLayerTextureWidth, (float)gUiLayerTextureHeight},
                    (Vector2){0.0f, 0.0f},
                    0.0f,
                    Fade(WHITE, uiFadeProgress));
            }
            else
            {
                DrawMapUiLayer(map);
            }
        }
    }
    matchEffectsDraw(map, origin, radius);
}

static void EnsureUiLayerRenderTexture(void)
{
    const int screenWidth = GetScreenWidth();
    const int screenHeight = GetScreenHeight();

    if (gUiLayerTextureLoaded &&
        gUiLayerTextureWidth == screenWidth &&
        gUiLayerTextureHeight == screenHeight)
    {
        return;
    }

    if (gUiLayerTextureLoaded)
    {
        UnloadRenderTexture(gUiLayerTexture);
        gUiLayerTextureLoaded = false;
    }

    gUiLayerTexture = LoadRenderTexture(screenWidth, screenHeight);
    gUiLayerTextureLoaded = gUiLayerTexture.texture.id != 0;
    gUiLayerTextureWidth = screenWidth;
    gUiLayerTextureHeight = screenHeight;
    if (gUiLayerTextureLoaded)
    {
        SetTextureFilter(gUiLayerTexture.texture, TEXTURE_FILTER_BILINEAR);
    }
}

static void DrawMapUiLayer(const struct Map *map)
{
    const struct MatchSession *session = matchSessionGetActive();
    const enum PlayerType decision = uiHotseatDecision(session);
    if (decision != PLAYER_NONE && gameHasPendingDiscards(map))
    {
        DrawDiscardModal(map);
        return;
    }
    if (decision != PLAYER_NONE && map->players[decision].controlMode == PLAYER_CONTROL_AI)
    {
        DrawSettingsButton();
        if (uiGetSettingsMenuOpenAmount() > 0.01f)
        {
            DrawSettingsModal();
        }
        return;
    }
    DrawOpponentVictoryBar(map);
    DrawAwardCards(map);
    const bool watching = session && session->room.watching;
    if (!watching)
    {
        DrawPlayerPanel(map);
        DrawDevelopmentHand(map);
    }
    DrawTurnPanel(map);
    DrawGameLog();
    DrawSettingsButton();
    if (!gameHasWinner(map))
    {
        if (!watching)
        {
            DrawTradeButton(map);
            DrawPlayerTradeButton(map);
            DrawBuildPanel(map);
        }
        if (uiGetDevelopmentPurchaseConfirmOpenAmount() > 0.01f)
        {
            DrawDevelopmentPurchaseOverlay(map);
        }
        if (uiGetDevelopmentPlayConfirmOpenAmount() > 0.01f)
        {
            DrawDevelopmentPlayOverlay(map);
        }
        if (uiGetTradeMenuOpenAmount() > 0.01f)
        {
            DrawTradeModal(map);
        }
        if (uiGetPlayerTradeMenuOpenAmount() > 0.01f)
        {
            tradeUiDraw(session);
        }
        if (matchSessionHasPendingTradeOfferForLocalResponse(matchSessionGetActive()))
        {
            DrawIncomingTradeOfferModal(map);
        }
        if (gameHasPendingDiscards(map))
        {
            DrawDiscardModal(map);
        }
        else if (gameNeedsThiefVictimSelection(map))
        {
            DrawThiefVictimModal(map);
        }
    }
    if (uiIsDevelopmentCardDrawAnimating())
    {
        DrawDevelopmentCardDrawAnimation(map);
    }
    DrawBoardFeedback(map);
    if (uiGetSettingsMenuOpenAmount() > 0.01f)
    {
        DrawSettingsModal();
    }
    if (gameHasWinner(map) && uiIsVictoryOverlayVisible())
    {
        DrawVictoryOverlay(map);
    }
}

static bool HasAxialCoord(const struct AxialCoord *coords, int count, struct AxialCoord target)
{
    for (int i = 0; i < count; i++)
    {
        if (coords[i].q == target.q && coords[i].r == target.r)
        {
            return true;
        }
    }

    return false;
}

static float GetRoadPlacementPopAmount(Vector2 center, float radius, int sideIndex)
{
    int ax = 0;
    int ay = 0;
    int bx = 0;
    int by = 0;
    RendererGetRoadEdgeKey(center, radius, sideIndex, &ax, &ay, &bx, &by);
    return uiGetRoadPlacementPopAmount(ax, ay, bx, by);
}

static float GetStructurePlacementPopAmount(Vector2 center, float radius, int cornerIndex)
{
    int x = 0;
    int y = 0;
    RendererGetCornerKey(center, radius, cornerIndex, &x, &y);
    return uiGetStructurePlacementPopAmount(x, y);
}

static float ClampAnimation01(float value)
{
    if (value < 0.0f)
    {
        return 0.0f;
    }
    if (value > 1.0f)
    {
        return 1.0f;
    }
    return value;
}

static float EaseOutBack(float t)
{
    const float overshoot = 1.70158f;
    const float scale = overshoot + 1.0f;
    const float x = t - 1.0f;
    return 1.0f + scale * x * x * x + overshoot * x * x;
}

static int HexDistance(struct AxialCoord coord)
{
    const int q = coord.q < 0 ? -coord.q : coord.q;
    const int r = coord.r < 0 ? -coord.r : coord.r;
    const int sValue = -coord.q - coord.r;
    const int s = sValue < 0 ? -sValue : sValue;
    int distance = q;
    if (r > distance)
    {
        distance = r;
    }
    if (s > distance)
    {
        distance = s;
    }
    return distance;
}

static bool GetBoardCreationTransform(struct AxialCoord coord, Vector2 origin, Vector2 finalCenter, float finalRadius, Vector2 *animatedCenter, float *animatedRadius)
{
    const float globalTime = uiGetBoardCreationAnimationProgress() * 1.15f;
    const int distance = HexDistance(coord);
    const float delay = distance * 0.14f + (distance >= 3 ? 0.06f : 0.0f);
    const float duration = 0.34f;

    if (animatedCenter == NULL || animatedRadius == NULL)
    {
        return false;
    }

    if (gTurnControls.reduceMotion || gTurnControls.lowEffects)
    {
        *animatedCenter = finalCenter;
        *animatedRadius = finalRadius;
        return true;
    }

    if (globalTime <= delay)
    {
        return false;
    }

    {
        const float progress = ClampAnimation01((globalTime - delay) / duration);
        const float eased = EaseOutBack(progress);
        const Vector2 startCenter = {
            origin.x + (finalCenter.x - origin.x) * 0.16f,
            origin.y + (finalCenter.y - origin.y) * 0.16f - 34.0f - distance * 18.0f};
        *animatedCenter = LerpVec2(startCenter, finalCenter, eased);
        *animatedRadius = finalRadius * (0.36f + 0.64f * eased);
        return true;
    }
}
