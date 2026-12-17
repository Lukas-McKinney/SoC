#include "renderer_internal.h"
#include "ai_controller.h"
#include "renderer.h"
#include "renderer_ui.h"
#include "renderer_tiles.h"
#include "localization.h"
#include "match_session.h"
#include "ui_state.h"
#include "turn_controls.h"
#include "game_audio.h"
#include "settings_store.h"
#include "main_menu.h"
#ifndef _WIN32
#include <unistd.h>
#endif
#include "match_effects.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

static void check_player_marks(void)
{
    // Compare the monochrome silhouettes at the fitted board scale.
    const float radius = 7.0f * GetBoardCamera().zoom;
    RenderTexture2D strip = LoadRenderTexture(64, 16);
    BeginTextureMode(strip);
    ClearBackground(GRAY);
    for (int player = PLAYER_RED; player <= PLAYER_BLACK; player++)
    {
        DrawPlayerMark((Vector2){8 + 16 * player, 8}, radius, player);
    }
    EndTextureMode();
    Image marks = LoadImageFromTexture(strip.texture);
    ImageColorGrayscale(&marks);
    for (int player = PLAYER_RED; player <= PLAYER_BLACK; player++)
    {
        for (int other = PLAYER_RED; other < player; other++)
        {
            int differences = 0;
            for (int y = 0; y < 16; y++)
            {
                for (int x = 0; x < 16; x++)
                {
                    Color a = GetImageColor(marks, x + 16 * player, y);
                    Color b = GetImageColor(marks, x + 16 * other, y);
                    differences += abs(a.r - b.r) > 128;
                }
            }
            assert(differences >= 4);
        }
    }
    UnloadImage(marks);
    UnloadRenderTexture(strip);
}

static void check_terrain_contrast(const char *prefix)
{
    RenderTexture2D grid = LoadRenderTexture(6 * 128, 5 * 144);
    for (int theme = 0; theme < 5; theme++)
    {
        for (int type = TILE_FARMLAND; type <= TILE_DESERT; type++)
        {
            Texture2D texture = BuildTerrainTexture(type, 0, theme);
            assert(texture.id);
            BeginTextureMode(grid);
            if (!type && !theme) ClearBackground(RAYWHITE);
            const Vector2 center = {64 + 128 * type, 72 + 144 * theme};
            DrawTexturedHex(texture, center, BOARD_HEX_RADIUS);
            if (type != TILE_DESERT) DrawNumberToken(8, center, BOARD_HEX_RADIUS);
            DrawThief(center, BOARD_HEX_RADIUS);
            EndTextureMode();
            UnloadTexture(texture);
        }
    }
    Image image = LoadImageFromTexture(grid.texture);
    ImageFlipVertical(&image);
    if (prefix) ExportImage(image, TextFormat("%s-terrain.png", prefix));
    ImageColorGrayscale(&image);
    for (int row = 0; row < 5; row++)
    {
        for (int column = 0; column < 6; column++)
        {
            const int x = 64 + column * 128, y = 72 + row * 144;
            assert(GetImageColor(image, x + 32, y - 10).r < 90);
            if (column != TILE_DESERT) assert(GetImageColor(image, x - 10, y).r > 150);
        }
    }
    UnloadImage(image);
    UnloadRenderTexture(grid);
}

static void check_controls(void)
{
    Rectangle controls[] = {
        GetPlayerPanelBounds(), GetTurnPanelBounds(), GetTradeButtonBounds(),
        GetPlayerTradeButtonBounds(), GetBuildPanelBounds()
    };
    for (int j = 0; j < 5; j++)
    {
        Rectangle r = controls[j];
        assert(r.x >= 0 && r.y >= 0 && r.x + r.width <= GetScreenWidth() && r.y + r.height <= GetScreenHeight());
        for (int k = 0; k < j; k++)
        {
            assert(!CheckCollisionRecs(r, controls[k]));
        }
    }
    // Even a raised card extends 162 pixels above the bottom edge.
    const Camera2D camera = GetBoardCamera();
    for (int i = 0; i < PORT_VISUAL_COUNT; i++)
    {
        const Vector2 world = AxialToWorld(kPorts[i].oceanCoord, camera.target, BOARD_HEX_RADIUS);
        const Vector2 port = GetWorldToScreen2D(world, camera);
        const float bottom = port.y + BOARD_HEX_RADIUS * camera.zoom;
        assert(bottom < GetScreenHeight() - 162);
        assert(bottom < controls[4].y);
    }
    assert(!CheckCollisionRecs(GetTradeModalBounds(), controls[0]));
    assert(!CheckCollisionRecs(GetPlayerTradeModalBounds(), controls[1]));
    assert(!CheckCollisionRecs(GetRollDiceButtonBounds(), GetEndTurnButtonBounds()));
    if (uiGetBuildPanelOpenAmount() == 1)
    {
        Rectangle cards[] = {GetBuildPanelRoadCardBounds(), GetBuildPanelCityCardBounds(),
                             GetBuildPanelSettlementCardBounds(), GetBuildPanelDevelopmentCardBounds()};
        for (int i = 0; i < 4; i++)
        {
            Rectangle card = cards[i];
            assert(CheckCollisionPointRec((Vector2){card.x, card.y}, controls[4]));
            assert(CheckCollisionPointRec((Vector2){card.x + card.width - 1, card.y + card.height - 1}, controls[4]));
        }
    }
}

static void check_hand(const struct Map *map, int stacks)
{
    bool seen[DEVELOPMENT_CARD_COUNT] = {false};
    for (int y = 16; y <= 150; y += 24)
    {
        for (int x = 0; x < GetScreenWidth(); x += 16)
        {
            SetMousePosition(x, GetScreenHeight() - y);
            enum DevelopmentCardType type;
            if (GetHoveredDevelopmentHandCard(map, &type))
            {
                seen[type] = true;
                assert(!CheckCollisionPointRec(GetMousePosition(), GetBuildPanelBounds()));
                assert(!CheckCollisionPointRec(GetMousePosition(), GetTurnPanelBounds()));
            }
        }
    }
    for (int i = 0; i < DEVELOPMENT_CARD_COUNT; i++)
    {
        assert(seen[i] == (i < stacks));
    }
    SetMousePosition(0, 0);
}

static void click(struct MatchSession *session, Rectangle button)
{
    // Raylib automation event IDs for left mouse down and up.
    SetMousePosition(button.x + button.width / 2, button.y + button.height / 2);
    PlayAutomationEvent((AutomationEvent){.type = 6, .params = {MOUSE_BUTTON_LEFT}});
    HandleMapInput(session);
    PlayAutomationEvent((AutomationEvent){.type = 5, .params = {MOUSE_BUTTON_LEFT}});
}

#ifndef _WIN32
static void menu_click(int x, int y)
{
    SetMousePosition(x, y);
    PlayAutomationEvent((AutomationEvent){.type = 6, .params = {MOUSE_BUTTON_LEFT}});
    assert(HandleMainMenuInput() == MAIN_MENU_ACTION_NONE);
    PlayAutomationEvent((AutomationEvent){.type = 5, .params = {MOUSE_BUTTON_LEFT}});
}

static void check_volume_menus(struct MatchSession *session, const char *prefix)
{
    const int cx = GetScreenWidth() / 2, cy = GetScreenHeight() / 2;
    menu_click(cx, cy + 140);
    menu_click(cx + 6, cy + 84);
    assert(gGameAudioSettings.volumes[0] == 50);
    BeginDrawing();
    ClearBackground(RAYWHITE);
    DrawMainMenu();
    EndDrawing();
    if (prefix) TakeScreenshot(TextFormat("%s-main-volume.png", prefix));
    menu_click(cx, cy + 300);

    uiSetSettingsMenuOpen(true);
    uiSetSettingsSubmenuOpen(true);
    for (int i = 0; i < 100; i++) updateUiState(&session->map);
    const Rectangle panel = GetSettingsSubmenuBounds();
    assert(panel.x + panel.width <= GetScreenWidth() && panel.y + panel.height <= GetScreenHeight());
    click(session, (Rectangle){panel.x + panel.width - 53, panel.y + 555, 2, 2});
    assert(!gGameAudioSettings.muted[3]);
    struct PersistedSettings saved;
    assert(settingsStoreLoad(&saved) && saved.audio.volumes[0] == 50 && !saved.audio.muted[3]);
    BeginDrawing();
    ClearBackground(RAYWHITE);
    DrawMap(&session->map);
    EndDrawing();
    if (prefix) TakeScreenshot(TextFormat("%s-match-volume.png", prefix));
    uiSetSettingsMenuOpen(false);
    for (int i = 0; i < 100; i++) updateUiState(&session->map);
    gGameAudioSettings = DEFAULT_GAME_AUDIO_SETTINGS;
}
#endif

static void click_setting(struct MatchSession *session, int x, int y)
{
    SetMousePosition(GetScreenWidth() / 2 + x, GetScreenHeight() / 2 + y);
    PlayAutomationEvent((AutomationEvent){.type = 6, .params = {MOUSE_BUTTON_LEFT}});
    assert(turnControlsHandlePanel(session));
    PlayAutomationEvent((AutomationEvent){.type = 5, .params = {MOUSE_BUTTON_LEFT}});
}

static void check_turn_controls(struct MatchSession *session)
{
    assert(turnKeysValid("BTWE") && !turnKeysValid("BBWE") && !turnKeysValid("1234"));
    struct Map *map = &session->map;
    struct PlayerState *player = &map->players[map->currentPlayer];
    const int knights = player->developmentCards[DEVELOPMENT_CARD_KNIGHT];
    assert(!turnAutoRollAllowed(session));
    gTurnControls.autoRoll = true;
    assert(!turnAutoRollAllowed(session));
    player->developmentCards[DEVELOPMENT_CARD_KNIGHT] = 0;
    assert(turnAutoRollAllowed(session));
    PlayAutomationEvent((AutomationEvent){.type = 2, .params = {KEY_B}});
    assert(turnShortcutPressed(SHORTCUT_BUILD));
    session->room.typing = true;
    assert(!turnShortcutPressed(SHORTCUT_BUILD) && !turnAutoRollAllowed(session));
    session->room.typing = false;
    PlayAutomationEvent((AutomationEvent){.type = 1, .params = {KEY_B}});
    PlayAutomationEvent((AutomationEvent){.type = 2, .params = {KEY_F1}});
    assert(turnControlsHandlePanel(session) && turnControlsOpen());
    PlayAutomationEvent((AutomationEvent){.type = 1, .params = {KEY_F1}});
    SetMousePosition(GetScreenWidth()/2, GetScreenHeight()/2 - 130);
    PlayAutomationEvent((AutomationEvent){.type = 6, .params = {MOUSE_BUTTON_LEFT}});
    assert(turnControlsHandlePanel(session));
    PlayAutomationEvent((AutomationEvent){.type = 5, .params = {MOUSE_BUTTON_LEFT}});
    PlayAutomationEvent((AutomationEvent){.type = 2, .params = {KEY_W}});
    assert(turnControlsHandlePanel(session) && !turnShortcutPressed(SHORTCUT_WATER_TRADE));
    assert(gTurnControls.keys[SHORTCUT_BUILD] == 'W' && gTurnControls.keys[SHORTCUT_WATER_TRADE] == 'B');
    assert(!gTurnControls.reduceMotion);
    SetMousePosition(GetScreenWidth()/2, GetScreenHeight()/2 + 120);
    PlayAutomationEvent((AutomationEvent){.type = 6, .params = {MOUSE_BUTTON_LEFT}});
    assert(turnControlsHandlePanel(session) && gTurnControls.reduceMotion);
    PlayAutomationEvent((AutomationEvent){.type = 5, .params = {MOUSE_BUTTON_LEFT}});
    assert(gTurnControls.autoRoll && gTurnControls.reminders);
    click_setting(session, 0, -184);
    click_setting(session, 0, -130);
    click_setting(session, 0, -88);
    click_setting(session, 0, -46);
    assert(gTurnControls.boardTheme == 1 && gTurnControls.textPercent == 110 && gTurnControls.lowEffects);
    click_setting(session, 160, -184);
    click_setting(session, 200, -122);
    assert(gGameAudioSettings.muted[0]);
    gameAudioUpdate(session);
    gameAudioShutdown();
    gGameAudioSettings = DEFAULT_GAME_AUDIO_SETTINGS;
    gTurnControls.boardTheme = 0;
    gTurnControls.textPercent = 100;
    gTurnControls.lowEffects = false;
    turnControlsReset();
    assert(turnShortcutPressed(SHORTCUT_BUILD));
    PlayAutomationEvent((AutomationEvent){.type = 1, .params = {KEY_W}});
    map->rolledThisTurn = true;
    assert(!turnControlsUpdate(session, 1) && !turnReminderVisible());
    assert(!turnControlsUpdate(session, 22) && turnReminderVisible());
    const Rectangle notice = GetBoardNoticeBounds();
    SetMousePosition(notice.x + 10, notice.y + 10);
    PlayAutomationEvent((AutomationEvent){.type = 6, .params = {MOUSE_BUTTON_LEFT}});
    assert(turnControlsUpdate(session, 23) && !turnReminderVisible());
    PlayAutomationEvent((AutomationEvent){.type = 5, .params = {MOUSE_BUTTON_LEFT}});
    assert(!turnControlsUpdate(session, 60) && !turnReminderVisible());
    map->rolledThisTurn = false;
    assert(!turnControlsUpdate(session, 61));
    assert(turnControlsUpdate(session, 63) && uiIsDiceRolling());
    assert(uiGetDisplayedDieA() == 0 && uiGetDisplayedDieB() == 0);
    gTurnControls.reduceMotion = false;
    assert(uiIsDiceRolling() && uiGetDisplayedDieA() > 0 && uiGetDisplayedDieB() > 0);
    PlayAutomationEvent((AutomationEvent){.type = 2, .params = {KEY_BACKSPACE}});
    matchEffectsDraw(map, (Vector2){0}, BOARD_HEX_RADIUS);
    PlayAutomationEvent((AutomationEvent){.type = 1, .params = {KEY_BACKSPACE}});
    assert(uiIsDiceRolling() && !map->rolledThisTurn && uiGetDisplayedDieA() == 0);
    uiResumeMatch(0);
    uiAcceptHandoff(session);
    player->developmentCards[DEVELOPMENT_CARD_KNIGHT] = knights;
    gTurnControls = DEFAULT_TURN_CONTROLS;
}

static void check_effects(const struct Map *map)
{
    struct Map after = *map;
    const Vector2 origin = GetBoardCamera().target;
    const int from = map->thiefTileId;
    const int to = (from + 1) % LAND_TILE_COUNT;
    after.thiefTileId = to;
    const Vector2 target = AxialToWorld(kLandCoords[to], origin, BOARD_HEX_RADIUS);
    matchEffectsConfirm(map, &after, &(struct GameAction){.type = GAME_ACTION_MOVE_THIEF});
    Vector2 moving = matchEffectsRobberPosition(origin, BOARD_HEX_RADIUS, to);
    assert(moving.x != target.x || moving.y != target.y);
    matchEffectsClear();
    Vector2 settled = matchEffectsRobberPosition(origin, BOARD_HEX_RADIUS, to);
    assert(settled.x == target.x && settled.y == target.y);
    gTurnControls.reduceMotion = true;
    matchEffectsConfirm(map, &after, &(struct GameAction){.type = GAME_ACTION_MOVE_THIEF});
    gTurnControls.reduceMotion = false;
    settled = matchEffectsRobberPosition(origin, BOARD_HEX_RADIUS, to);
    assert(settled.x == target.x && settled.y == target.y);
}

static void check_camera(struct MatchSession *session)
{
    const Camera2D fit = GetBoardCamera();
    const Vector2 center = AxialToWorld(kLandCoords[0], fit.target, BOARD_HEX_RADIUS);
    const Vector2 cursor = GetWorldToScreen2D(center, fit);
    const Vector2 corner = PointOnHex(center, BOARD_HEX_RADIUS, 0);
    int a, b;
    GetSideCornerIndices(0, &a, &b);
    const Vector2 edge = LerpVec2(PointOnHex(center, BOARD_HEX_RADIUS, a),
                                  PointOnHex(center, BOARD_HEX_RADIUS, b), 0.5f);
    for (int step = 0; step <= 8; step++)
    {
        if (step)
        {
            AdjustBoardCamera(cursor, 1, (Vector2){0});
        }
        Camera2D camera = GetBoardCamera();
        Vector2 anchor = GetWorldToScreen2D(center, camera);
        assert(fabsf(anchor.x - cursor.x) < 0.01f && fabsf(anchor.y - cursor.y) < 0.01f);
        AdjustBoardCamera(cursor, 0, (Vector2){0, 40});
        camera = GetBoardCamera();
        const Vector2 points[] = {corner, edge};
        for (int i = 0; i < 2; i++)
        {
            const Vector2 mouse = GetWorldToScreen2D(points[i], camera);
            assert(CheckCollisionPointRec(mouse, GetBoardViewport()));
            SetMousePosition(roundf(mouse.x), roundf(mouse.y));
            gBuildMode = i ? BUILD_MODE_ROAD : BUILD_MODE_SETTLEMENT;
            HandleMapInput(session);
            if (i)
            {
                assert(gHoveredTileId == 0 && gHoveredSideIndex == 0);
            }
            else
            {
                assert(gHoveredCornerTileId == 0 && gHoveredCornerIndex == 0);
            }
        }
        AdjustBoardCamera(cursor, 0, (Vector2){0, -40});
    }
    assert(fabsf(GetBoardCamera().zoom - fit.zoom * 3) < 0.01f);
    ResetBoardCamera();
    assert(GetBoardCamera().zoom == fit.zoom && GetBoardCamera().target.y == fit.target.y);
    gBuildMode = BUILD_MODE_NONE;
    SetMousePosition(0, 0);
}

static void check_handoff(struct MatchSession *session)
{
    const enum PlayerType first = session->map.currentPlayer;
    const enum PlayerType next = (first + 1) % MAX_PLAYERS;
    assert(uiNeedsHandoff(session));
    uiAcceptHandoff(session);
    assert(!uiNeedsHandoff(session));
    uiSetBuildPanelOpen(true);
    uiPushGameLog("Private entry", UI_NOTIFICATION_NEUTRAL);
    session->map.discardRemaining[next] = 2;
    assert(uiNeedsHandoff(session) && uiHotseatDecision(session) == next);
    click(session, GetBuildPanelBounds());
    assert(uiIsBuildPanelOpen());
    BeginDrawing();
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), RED);
    DrawMap(&session->map);
    EndDrawing();
    Image hidden = LoadImageFromScreen();
    const Color cover = GetImageColor(hidden, 0, 0);
    assert(cover.r == 33 && cover.g == 45 && cover.b == 54);
    for (int y = 0; y < hidden.height; y += 12)
    {
        for (int x = 0; x < hidden.width; x += 12)
        {
            if (abs(x - hidden.width / 2) > 250 || abs(y - hidden.height / 2) > 120)
            {
                assert(ColorIsEqual(cover, GetImageColor(hidden, x, y)));
            }
        }
    }
    UnloadImage(hidden);
    uiAcceptHandoff(session);
    assert(uiGetGameLogEntryCount() == 0 && uiIsBuildPanelOpen());
    assert(gDiscardRevealPlayer == next);
    session->map.discardRemaining[next] = 0;
    assert(uiNeedsHandoff(session) && uiHotseatDecision(session) == first);
    uiAcceptHandoff(session);
    session->map.currentPlayer = next;
    assert(uiNeedsHandoff(session));
    session->map.currentPlayer = first;
    uiSetBuildPanelOpen(false);
}

static void check_trade_input(struct MatchSession *session)
{
    session->map.rolledThisTurn = true;
    uiSetBuildPanelOpen(false);
    uiSetTradeMenuOpen(true);
    for (int i = 0; i < 100; i++)
    {
        updateUiState(&session->map);
    }
    assert(uiGetTradeMenuOpenAmount() == 1);
    gTradeAmount = 1;
    Rectangle panel = GetTradeModalBounds();
    click(session, GetTradeAmountButtonBounds(panel, true));
    assert(gTradeAmount == 2);
    click(session, GetTradeAmountButtonBounds(panel, false));
    assert(gTradeAmount == 1);
    uiSetTradeMenuOpen(false);
    uiSetPlayerTradeMenuOpen(true);
    for (int i = 0; i < 100; i++)
    {
        updateUiState(&session->map);
    }
    panel = GetPlayerTradeModalBounds();
    click(session, (Rectangle){panel.x + 126, panel.y + 364, 94, 31});
    assert(gPlayerTradeGiveAmount == 2 && gPlayerTradeReceiveAmount == 1);
    click(session, (Rectangle){panel.x + 230, panel.y + 364, 94, 31});
    assert(gPlayerTradeGiveAmount == 1 && gPlayerTradeReceiveAmount == 2);
    uiSetPlayerTradeMenuOpen(false);
    session->map.rolledThisTurn = false;
    for (int i = 0; i < 100; i++)
    {
        updateUiState(&session->map);
    }
}

int main(int argc, char **argv)
{
    const int sizes[][2] = {{1280, 720}, {1366, 768}, {1440, 980}, {1920, 1080}, {1024, 720}};
#ifndef _WIN32
    char home[] = "/tmp/soc-layout-XXXXXX";
    const char *original = getenv("HOME");
    char *savedHome = original ? strdup(original) : NULL;
    assert(mkdtemp(home) && setenv("HOME", home, 1) == 0);
    // Cache the isolated settings path before the graphics driver creates its cache.
    assert(strncmp(settingsStorePath(), home, strlen(home)) == 0);
    assert(savedHome ? setenv("HOME", savedHome, 1) == 0 : unsetenv("HOME") == 0);
    free(savedHome);
#endif
    InitWindow(1280, 720, "Layout validation");
    LoadRendererAssets();
    initUiState();
    struct MatchSession session;
    matchSessionInit(&session);
    matchSessionSetActive(&session);
    assert(setupMap(&session.map));
    matchSessionConfigureHotseat(&session);
    session.map.phase = GAME_PHASE_PLAY;
    struct PlayerState *player = &session.map.players[session.map.currentPlayer];
    for (int i = 0; i < 5; i++)
    {
        player->resources[i] = 19;
        player->developmentCards[i] = i == 0 ? 14 : i == 1 ? 5 : 2;
    }
    WaitTime(1.6);
    SetTargetFPS(60);
    BeginDrawing();
    EndDrawing();
    check_handoff(&session);
    check_turn_controls(&session);
    check_effects(&session.map);
    check_terrain_contrast(argc > 1 ? argv[1] : NULL);
    locSetLanguage(UI_LANGUAGE_GERMAN);
    uiShowCenteredWarning("Layout validation");
    for (int i = 0; i < 5; i++)
    {
        gTurnControls.boardTheme = i;
        gTurnControls.lowEffects = i == 2;
        gTurnControls.textPercent = i == 4 ? 120 : 100 + (i % 3) * 10;
        SetWindowSize(sizes[i][0], sizes[i][1]);
        BeginDrawing();
        EndDrawing();
#ifndef _WIN32
        if (GetScreenWidth() == 1024) check_volume_menus(&session, argc > 1 ? argv[1] : NULL);
#endif
        check_player_marks();
        const Rectangle anchor = GetBuildPanelBounds();
        for (int open = 0; open <= 1; open++)
        {
            uiSetBuildPanelOpen(open);
            for (int frame = 0; frame < 100; frame++)
            {
                updateUiState(&session.map);
                check_controls();
                const Rectangle panel = GetBuildPanelBounds();
                assert(fabsf(panel.x + panel.width - anchor.x - anchor.width) < 0.01f);
                assert(fabsf(panel.y + panel.height - anchor.y - anchor.height) < 0.01f);
            }
            check_hand(&session.map, DEVELOPMENT_CARD_COUNT);
            const struct PlayerState fullHand = *player;
            for (int j = 0; j < DEVELOPMENT_CARD_COUNT; j++)
            {
                player->developmentCards[j] = j == 0;
            }
            check_hand(&session.map, 1);
            *player = fullHand;
            BeginDrawing();
            ClearBackground(RAYWHITE);
            // Exercise all four ownership patterns without changing the input fixture.
            struct Map preview = session.map;
            for (int seat = PLAYER_RED; seat <= PLAYER_BLACK; seat++)
            {
                const int tile = seat * 4;
                for (int side = 0; side < 6; side++)
                {
                    if (IsCanonicalSharedEdge(tile, side))
                    {
                        preview.tiles[tile].sides[side].isset = true;
                        preview.tiles[tile].sides[side].player = seat;
                    }
                    if (side % 2 == 0 && IsCanonicalSharedCorner(tile, side))
                    {
                        preview.tiles[tile].corners[side].owner = seat;
                        preview.tiles[tile].corners[side].structure = side ? STRUCTURE_TOWN : STRUCTURE_CITY;
                    }
                }
            }
            DrawMap(&preview);
            EndDrawing();
            if (argc > 1)
            {
                TakeScreenshot(TextFormat("%s-%d-%d.png", argv[1], GetScreenWidth(), open));
                if (GetScreenWidth() == 1024 && !open)
                {
                    Image grayscale = LoadImageFromScreen();
                    ImageColorGrayscale(&grayscale);
                    ExportImage(grayscale, TextFormat("%s-grayscale.png", argv[1]));
                    UnloadImage(grayscale);
                }
            }
        }
        check_camera(&session);
        check_trade_input(&session);
    }
    gTurnControls = DEFAULT_TURN_CONTROLS;
    uiSetBuildPanelOpen(true);
    for (int frame = 0; frame < 100; frame++)
    {
        updateUiState(&session.map);
    }
    for (int width = 1024; width <= 1920; width += 8)
    {
        SetWindowSize(width, 720 + (width - 1024) * 360 / 896);
        check_controls();
    }
    gBuildMode = BUILD_MODE_SETTLEMENT;
    PlayAutomationEvent((AutomationEvent){.type = 6, .params = {MOUSE_BUTTON_RIGHT}});
    HandleMapInput(&session);
    PlayAutomationEvent((AutomationEvent){.type = 5, .params = {MOUSE_BUTTON_RIGHT}});
    assert(gBuildMode == BUILD_MODE_NONE && uiIsBuildPanelOpen());
    const enum PlayerType human = session.map.currentPlayer;
    aiConfigureAIMatch(&session.map, human, AI_DIFFICULTY_EASY);
    matchSessionConfigureSinglePlayer(&session, human);
    assert(!uiNeedsHandoff(&session));
    session.map.rolledThisTurn = true;
    click(&session, GetEndTurnButtonBounds());
    assert(session.map.currentPlayer != human);
    assert(uiIsBuildPanelOpen());
    assert(aiControlsActiveDecision(&session.map));
    aiUpdateTurn(&session.map);
    assert(uiIsBuildPanelOpen());
    click(&session, GetBuildPanelHeaderBounds());
    assert(!uiIsBuildPanelOpen());
    matchSessionShutdown(&session);
    UnloadRendererAssets();
    CloseWindow();
#ifndef _WIN32
    assert(remove(settingsStorePath()) == 0 && rmdir(home) == 0);
#endif
    puts("Layout checks passed");
    return 0;
}
