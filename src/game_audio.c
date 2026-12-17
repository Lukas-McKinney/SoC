#include "game_audio.h"
#include "renderer_ui.h"
#include "localization.h"
#include "settings_store.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define SAMPLE_RATE 22050
#define TAU 6.283185307179586

enum AudioChannel { EFFECTS, OCEAN, FOREST, MUSIC, CHANNELS };
enum AudioCue { DICE, BUILD, CARD, TRADE, TURN, WIN, SURF, BIRDS, SONG, CUES };
static const char *names[] = {"effects", "ocean", "forest", "music"};
static const char *labels[] = {"Game sounds", "Ocean", "Forest", "Music"};
struct GameAudioSettings gGameAudioSettings = DEFAULT_GAME_AUDIO_SETTINGS;
static Sound sounds[CUES];
static bool attempted, available;

bool gameAudioLoadSetting(struct GameAudioSettings *settings, const char *key, const char *value)
{
    for (int i = 0; i < CHANNELS; i++)
    {
        char expected[64];
        snprintf(expected, sizeof(expected), "audio_%s_volume", names[i]);
        if (strcmp(key, expected) == 0)
        {
            char *end;
            long number = strtol(value, &end, 10);
            if (end != value && *end == '\0' && number >= 0 && number <= 100) settings->volumes[i] = (int)number;
            return true;
        }
        snprintf(expected, sizeof(expected), "audio_%s_mute", names[i]);
        if (strcmp(key, expected) == 0)
        {
            if (strcmp(value, "0") == 0 || strcmp(value, "1") == 0) settings->muted[i] = value[0] == '1';
            return true;
        }
    }
    return false;
}

void gameAudioSaveSettings(const struct GameAudioSettings *settings, FILE *file)
{
    for (int i = 0; i < CHANNELS; i++)
    {
        fprintf(file, "audio_%s_volume=%d\naudio_%s_mute=%d\n", names[i], settings->volumes[i], names[i], settings->muted[i]);
    }
}

/* Original synthesis, with a private noise generator independent of game randomness. */
static Sound generateSound(enum AudioCue cue)
{
    const double lengths[] = {.45, .32, .35, .45, .45, 1.8, 8, 10, 12};
    const double frequencies[] = {95, 155, 415, 523, 330, 392};
    const double melody[] = {261.63, 329.63, 392, 440, 392, 329.63, 293.66, 349.23,
                             440, 392, 349.23, 293.66, 261.63, 329.63, 392, 261.63};
    const unsigned frames = (unsigned)(lengths[cue] * SAMPLE_RATE);
    short *samples = malloc(frames * sizeof(*samples));
    if (!samples) return (Sound){0};
    uint32_t noiseState = 1234567;
    double filtered = 0;
    for (unsigned i = 0; i < frames; i++)
    {
        const double t = (double)i / SAMPLE_RATE;
        noiseState = noiseState * 1664525u + 1013904223u;
        const double noise = ((noiseState >> 16) / 32768.0) - 1;
        filtered += (noise - filtered) * .045;
        double sample;
        if (cue == SURF)
        {
            sample = filtered * (.6 + .4 * sin(TAU * t / 4)) * 1.2;
        }
        else if (cue == BIRDS)
        {
            const double pulse = fmod(t, 2.5);
            sample = filtered * .12;
            if (pulse > .6 && pulse < .86)
            {
                const double chirp = (pulse - .6) / .26;
                sample += .13 * sin(TAU * (1700 * pulse + 480 * chirp * chirp)) * sin(TAU * chirp / 2);
            }
        }
        else if (cue == SONG)
        {
            const double beat = t / .75;
            const double part = fmod(t, .75);
            const double note = melody[(int)beat % 16];
            sample = (sin(TAU * note * part) + .25 * sin(TAU * (note * 2) * part)) * exp(-4 * part) * fmin(1, part * 80) * .12;
            sample += .045 * sin(TAU * 130.815 * t) * sin(TAU * t / 6);
        }
        else
        {
            const double step = cue == WIN ? .28 : cue == DICE ? .075 : .16;
            const double part = fmod(t, step);
            const double note = frequencies[cue] * pow(1.25, (int)(t / step) % 4);
            sample = sin(TAU * note * part) * .24;
            if (cue == DICE || cue == BUILD) sample = sample * .6 + noise * .25;
            sample *= exp(-9 * part) * fmin(1, part * 250);
        }
        sample *= fmin(1, fmin(t * 40, (lengths[cue] - t) * 40));
        samples[i] = (short)(sample * 28000);
    }
    Wave wave = {frames, SAMPLE_RATE, 16, 1, samples};
    Sound sound = LoadSoundFromWave(wave);
    free(samples);
    return sound;
}

static void ensureAudio(void)
{
    if (attempted) return;
    attempted = true;
    InitAudioDevice();
    available = IsAudioDeviceReady();
    if (!available) return;
    for (int i = 0; i < CUES; i++) sounds[i] = generateSound((enum AudioCue)i);
}

static void playCue(enum AudioCue cue)
{
    if (!available || gGameAudioSettings.muted[EFFECTS] || !gGameAudioSettings.volumes[EFFECTS] || !sounds[cue].frameCount) return;
    SetSoundVolume(sounds[cue], gGameAudioSettings.volumes[EFFECTS] / 100.0f);
    PlaySound(sounds[cue]);
}

void gameAudioTrade(void)
{
    playCue(TRADE);
}

void gameAudioConfirm(const struct Map *before, const struct Map *after, const struct GameAction *action)
{
    switch (action->type)
    {
        case GAME_ACTION_ROLL_DICE: playCue(DICE); break;
        case GAME_ACTION_PLACE_ROAD:
        case GAME_ACTION_PLACE_SETTLEMENT:
        case GAME_ACTION_PLACE_CITY: playCue(BUILD); break;
        case GAME_ACTION_BUY_DEVELOPMENT:
        case GAME_ACTION_PLAY_KNIGHT:
        case GAME_ACTION_PLAY_ROAD_BUILDING:
        case GAME_ACTION_PLAY_YEAR_OF_PLENTY:
        case GAME_ACTION_PLAY_MONOPOLY: playCue(CARD); break;
        case GAME_ACTION_TRADE_MARITIME:
        case GAME_ACTION_TRADE_WITH_PLAYER:
            playCue(TRADE);
            break;
        default: break;
    }
    if (before->currentPlayer != after->currentPlayer || action->type == GAME_ACTION_END_TURN)
        playCue(TURN);
    if (before->phase != GAME_PHASE_GAME_OVER && after->phase == GAME_PHASE_GAME_OVER)
        playCue(WIN);
}

void gameAudioUpdate(const struct MatchSession *session)
{
    if (session && !attempted)
    {
        for (int i = 0; i < CHANNELS; i++)
        {
            if (!gGameAudioSettings.muted[i] && gGameAudioSettings.volumes[i])
            {
                ensureAudio();
                break;
            }
        }
    }
    if (available)
    {
        for (int i = OCEAN; i < CHANNELS; i++)
        {
            Sound sound = sounds[SURF + i - OCEAN];
            if (!sound.frameCount) continue;
            if (!session || gGameAudioSettings.muted[i] || !gGameAudioSettings.volumes[i])
            {
                if (IsSoundPlaying(sound)) StopSound(sound);
            }
            else
            {
                SetSoundVolume(sound, gGameAudioSettings.volumes[i] / 100.0f);
                if (!IsSoundPlaying(sound)) PlaySound(sound);
            }
        }
        if (gGameAudioSettings.muted[EFFECTS] || !gGameAudioSettings.volumes[EFFECTS])
            for (int i = DICE; i <= WIN; i++) if (sounds[i].frameCount && IsSoundPlaying(sounds[i])) StopSound(sounds[i]);
    }
}

void gameAudioShutdown(void)
{
    if (!available) return;
    for (int i = 0; i < CUES; i++) if (sounds[i].frameCount) UnloadSound(sounds[i]);
    CloseAudioDevice();
    available = false;
    attempted = false;
}

static bool audioRows(Rectangle body, bool draw, bool compact, Color ink)
{
    const float step = compact ? 44 : 65;
    const float labelWidth = compact ? 83 : 145;
    const float buttonWidth = compact ? 56 : 85;
    const int font = compact ? 15 : 18;
    const Color accent = compact && uiGetTheme() == UI_THEME_DARK ? SKYBLUE : DARKGREEN;
    const Vector2 mouse = GetMousePosition();
    for (int i = 0; i < CHANNELS; i++)
    {
        const float y = body.y + i * step;
        const Rectangle mute = {body.x + body.width - buttonWidth, y, buttonWidth, 32};
        const Rectangle slider = {body.x + labelWidth, y, body.width - labelWidth - buttonWidth - 14, 32};
        const int volume = gGameAudioSettings.volumes[i];
        if (draw)
        {
            const char *label = loc(labels[i]);
            const char *state = loc(gGameAudioSettings.muted[i] ? "Muted" : "On");
            const Rectangle track = {slider.x, y + 6, slider.width, 7};
            const float length = slider.width * volume / 100;
            DrawUiText(label, body.x, y + 7, font, ink);
            DrawRectangleRec(track, Fade(ink, 0.22f));
            DrawRectangleRec((Rectangle){track.x, track.y, length, track.height}, accent);
            DrawCircleV((Vector2){track.x + length, track.y + 3.5f}, 6, accent);
            DrawUiText(TextFormat("%d%%", volume), track.x, y + 17, 14, ink);
            DrawRectangleRounded(mute, 0.2f, 6, Fade(ink, CheckCollisionPointRec(mouse, mute) ? 0.2f : 0.09f));
            DrawRectangleLinesEx(mute, 1, ink);
            DrawUiText(state, mute.x + (mute.width - MeasureUiText(state, font)) / 2, y + 7, font, ink);
        }
        else if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, mute))
        {
            gGameAudioSettings.muted[i] = !gGameAudioSettings.muted[i];
            return true;
        }
        else if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, slider))
        {
            const int value = (int)roundf((mouse.x - slider.x) * 100 / slider.width);
            gGameAudioSettings.volumes[i] = value;
            return value != volume;
        }
    }
    if (draw && attempted && !available)
    {
        DrawUiText(loc("Audio device unavailable"), body.x, body.y + step * CHANNELS, font, ink);
    }
    return false;
}

void gameAudioPanel(Rectangle body, bool draw)
{
    body.y += 12;
    audioRows(body, draw, false, DARKBROWN);
}

bool gameAudioSettingsPanel(Rectangle panel, bool draw)
{
    const Color ink = uiGetTheme() == UI_THEME_DARK ? RAYWHITE : DARKBROWN;
    const Rectangle body = {panel.x + 24, panel.y + 414, panel.width - 48, 196};
    if (draw)
    {
        DrawUiText(loc("Volume"), body.x, body.y - 26, 19, ink);
    }
    else if (!CheckCollisionPointRec(GetMousePosition(), body))
    {
        return false;
    }
    if (audioRows(body, draw, true, ink))
    {
        settingsStoreSaveCurrent();
    }
    return true;
}
