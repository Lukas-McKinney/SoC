#include "settings_store.h"

#include "localization.h"
#include "main_menu.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *trim_whitespace(char *text);
static bool parse_theme(const char *value, enum UiTheme *theme);
static bool parse_window_mode(const char *value, enum UiWindowMode *mode);
static bool parse_language(const char *value, enum UiLanguage *language);
static bool parse_difficulty(const char *value, enum AiDifficulty *difficulty);
static bool parse_player_color(const char *value, enum PlayerType *player);
static const char *theme_label(enum UiTheme theme);
static const char *window_mode_label(enum UiWindowMode mode);
static const char *language_label(enum UiLanguage language);
static const char *difficulty_label(enum AiDifficulty difficulty);
static const char *player_color_label(enum PlayerType player);

void settingsStoreLoadDefaults(struct PersistedSettings *settings)
{
    if (settings == NULL)
    {
        return;
    }

    settings->theme = UI_THEME_LIGHT;
    settings->windowMode = UI_WINDOW_MODE_WINDOWED;
    settings->language = UI_LANGUAGE_ENGLISH;
    settings->aiSpeed = 3;
    settings->controls = DEFAULT_TURN_CONTROLS;
    settings->audio = DEFAULT_GAME_AUDIO_SETTINGS;
    settings->aiDifficulty = AI_DIFFICULTY_MEDIUM;
    settings->humanColor = PLAYER_RED;
    settings->totalPlaytimeSeconds = 0ULL;
    settings->totalWins = 0ULL;
    settings->totalLosses = 0ULL;
    snprintf(settings->profileName, sizeof(settings->profileName), "%s", "Player");
    snprintf(settings->multiplayerHostAddress, sizeof(settings->multiplayerHostAddress), "%s", "127.0.0.1");
    settings->relayHost[0] = 0;
    settings->relayPort = 443;
    settings->multiplayerPort = 24680u;
}

const char *settingsStorePath(void)
{
    static char path[1024];
    static bool initialized = false;

    if (!initialized)
    {
        const char *base = NULL;

#ifdef _WIN32
        base = getenv("APPDATA");
        if (base != NULL && base[0] != '\0')
        {
            snprintf(path, sizeof(path), "%s\\SoC.settings.cfg", base);
        }
        else
        {
            base = getenv("USERPROFILE");
            if (base != NULL && base[0] != '\0')
            {
                snprintf(path, sizeof(path), "%s\\SoC.settings.cfg", base);
            }
            else
            {
                snprintf(path, sizeof(path), "SoC.settings.cfg");
            }
        }
#else
        base = getenv("HOME");
        if (base != NULL && base[0] != '\0')
        {
            snprintf(path, sizeof(path), "%s/.soc_settings.cfg", base);
        }
        else
        {
            snprintf(path, sizeof(path), ".soc_settings.cfg");
        }
#endif

        initialized = true;
    }

    return path;
}

bool settingsStoreLoad(struct PersistedSettings *settings)
{
    FILE *file = NULL;
    char line[256];
    bool loaded = false;

    if (settings == NULL)
    {
        return false;
    }

    settingsStoreLoadDefaults(settings);
    file = fopen(settingsStorePath(), "r");
    if (file == NULL)
    {
        return false;
    }

    while (fgets(line, sizeof(line), file) != NULL)
    {
        char *key = NULL;
        char *value = NULL;
        char *separator = NULL;

        key = trim_whitespace(line);
        if (key[0] == '\0' || key[0] == '#')
        {
            continue;
        }

        separator = strchr(key, '=');
        if (separator == NULL)
        {
            continue;
        }

        *separator = '\0';
        value = trim_whitespace(separator + 1);
        key = trim_whitespace(key);

        if (strcmp(key, "theme") == 0)
        {
            loaded |= parse_theme(value, &settings->theme);
        }
        else if (strcmp(key, "window_mode") == 0)
        {
            loaded |= parse_window_mode(value, &settings->windowMode);
        }
        else if (strcmp(key, "language") == 0)
        {
            loaded |= parse_language(value, &settings->language);
        }
        else if (strcmp(key, "turn_keys") == 0 && turnKeysValid(value))
        {
            memcpy(settings->controls.keys, value, SHORTCUT_COUNT + 1);
            loaded = true;
        }
        else if (strcmp(key, "auto_roll") == 0 || strcmp(key, "end_reminders") == 0)
        {
            bool *setting = strcmp(key, "auto_roll") == 0 ? &settings->controls.autoRoll : &settings->controls.reminders;
            *setting = strcmp(value, "1") == 0;
            loaded = true;
        }
        else if (strcmp(key, "reduce_motion") == 0)
        {
            settings->controls.reduceMotion = strcmp(value, "1") == 0;
            loaded = true;
        }
        else if (strcmp(key, "board_theme") == 0 && value[0] >= '0' && value[0] <= '4' && !value[1])
        {
            settings->controls.boardTheme = value[0] - '0';
            loaded = true;
        }
        else if (strcmp(key, "low_effects") == 0)
        {
            settings->controls.lowEffects = strcmp(value, "1") == 0;
            loaded = true;
        }
        else if (strcmp(key, "text_percent") == 0 &&
                 (!strcmp(value, "100") || !strcmp(value, "110") || !strcmp(value, "120")))
        {
            settings->controls.textPercent = atoi(value);
            loaded = true;
        }
        else if (gameAudioLoadSetting(&settings->audio, key, value))
        {
            loaded = true;
        }
        else if (strcmp(key, "ai_speed") == 0)
        {
            const int parsed = atoi(value);
            settings->aiSpeed = parsed < 0 ? 0 : (parsed > 10 ? 10 : parsed);
            loaded = true;
        }
        else if (strcmp(key, "ai_difficulty") == 0)
        {
            loaded |= parse_difficulty(value, &settings->aiDifficulty);
        }
        else if (strcmp(key, "human_color") == 0)
        {
            loaded |= parse_player_color(value, &settings->humanColor);
        }
        else if (strcmp(key, "total_playtime_seconds") == 0)
        {
            char *end = NULL;
            const unsigned long long parsed = strtoull(value, &end, 10);
            if (end != value)
            {
                settings->totalPlaytimeSeconds = parsed;
                loaded = true;
            }
        }
        else if (strcmp(key, "total_wins") == 0)
        {
            char *end = NULL;
            const unsigned long long parsed = strtoull(value, &end, 10);
            if (end != value)
            {
                settings->totalWins = parsed;
                loaded = true;
            }
        }
        else if (strcmp(key, "total_losses") == 0)
        {
            char *end = NULL;
            const unsigned long long parsed = strtoull(value, &end, 10);
            if (end != value)
            {
                settings->totalLosses = parsed;
                loaded = true;
            }
        }
        else if (strcmp(key, "profile_name") == 0)
        {
            snprintf(settings->profileName,
                     sizeof(settings->profileName),
                     "%s",
                     value[0] != '\0' ? value : "Player");
            loaded = true;
        }
        else if (strcmp(key, "relay_host") == 0)
        {
            snprintf(settings->relayHost, sizeof(settings->relayHost), "%.127s", value);
            loaded = true;
        }
        else if (strcmp(key, "relay_port") == 0)
        {
            const long port = strtol(value, NULL, 10);
            if (port > 0 && port <= 65535)
            {
                settings->relayPort = (unsigned short)port;
            }
        }
        else if (strcmp(key, "multiplayer_host") == 0)
        {
            snprintf(settings->multiplayerHostAddress,
                     sizeof(settings->multiplayerHostAddress),
                     "%s",
                     value[0] != '\0' ? value : "127.0.0.1");
            loaded = true;
        }
        else if (strcmp(key, "multiplayer_port") == 0)
        {
            char *end = NULL;
            const long parsed = strtol(value, &end, 10);
            if (end != value && parsed > 0L && parsed <= 65535L)
            {
                settings->multiplayerPort = (unsigned short)parsed;
                loaded = true;
            }
        }
    }

    fclose(file);
    return loaded;
}

bool settingsStoreSave(const struct PersistedSettings *settings)
{
    FILE *file = NULL;

    if (settings == NULL)
    {
        return false;
    }

    file = fopen(settingsStorePath(), "w");
    if (file == NULL)
    {
        return false;
    }

    fprintf(file, "theme=%s\n", theme_label(settings->theme));
    fprintf(file, "window_mode=%s\n", window_mode_label(settings->windowMode));
    fprintf(file, "language=%s\n", language_label(settings->language));
    fprintf(file, "turn_keys=%s\nauto_roll=%d\nend_reminders=%d\n", settings->controls.keys,
            settings->controls.autoRoll, settings->controls.reminders);
    fprintf(file, "reduce_motion=%d\n", settings->controls.reduceMotion);
    fprintf(file, "board_theme=%d\nlow_effects=%d\ntext_percent=%d\n",
            settings->controls.boardTheme, settings->controls.lowEffects, settings->controls.textPercent);
    gameAudioSaveSettings(&settings->audio, file);
    fprintf(file, "ai_speed=%d\n", settings->aiSpeed);
    fprintf(file, "ai_difficulty=%s\n", difficulty_label(settings->aiDifficulty));
    fprintf(file, "human_color=%s\n", player_color_label(settings->humanColor));
    fprintf(file, "total_playtime_seconds=%llu\n", settings->totalPlaytimeSeconds);
    fprintf(file, "total_wins=%llu\n", settings->totalWins);
    fprintf(file, "total_losses=%llu\n", settings->totalLosses);
    fprintf(file, "profile_name=%s\n", settings->profileName);
    fprintf(file, "relay_host=%s\nrelay_port=%u\n", settings->relayHost, (unsigned)settings->relayPort);
    fprintf(file, "multiplayer_host=%s\n", settings->multiplayerHostAddress);
    fprintf(file, "multiplayer_port=%u\n", (unsigned int)settings->multiplayerPort);

    fclose(file);
    return true;
}

void settingsStoreRememberRelay(const char *host, unsigned short port)
{
    struct PersistedSettings settings;
    settingsStoreLoad(&settings);
    snprintf(settings.relayHost, sizeof(settings.relayHost), "%s", host);
    settings.relayPort = port;
    settingsStoreSave(&settings);
}

bool settingsStoreSaveCurrent(void)
{
    struct PersistedSettings settings;

    settingsStoreLoad(&settings);
    settings.theme = uiGetTheme();
    settings.windowMode = uiGetWindowMode();
    settings.language = locGetLanguage();
    settings.aiSpeed = uiGetAiSpeedSetting();
    settings.controls = gTurnControls;
    settings.audio = gGameAudioSettings;
    settings.aiDifficulty = MainMenuGetAiDifficulty();
    settings.humanColor = MainMenuGetHumanColor();
    settings.totalPlaytimeSeconds = uiGetTotalPlaytimeSeconds();
    settings.totalWins = uiGetTotalWins();
    settings.totalLosses = uiGetTotalLosses();
    snprintf(settings.profileName,
             sizeof(settings.profileName),
             "%s",
             uiGetProfileName());
    if (!MainMenuIsUsingRelay())
    {
        snprintf(settings.multiplayerHostAddress, sizeof(settings.multiplayerHostAddress), "%s", MainMenuGetMultiplayerHostAddress());
        settings.multiplayerPort = MainMenuGetMultiplayerPort();
    }
    return settingsStoreSave(&settings);
}

static char *trim_whitespace(char *text)
{
    char *start = text;
    char *end = NULL;

    if (text == NULL)
    {
        return NULL;
    }

    while (*start != '\0' && isspace((unsigned char)*start))
    {
        start++;
    }

    end = start + strlen(start);
    while (end > start && isspace((unsigned char)end[-1]))
    {
        end--;
    }

    *end = '\0';
    return start;
}

static bool parse_theme(const char *value, enum UiTheme *theme)
{
    if (value == NULL || theme == NULL)
    {
        return false;
    }

    if (strcmp(value, "dark") == 0)
    {
        *theme = UI_THEME_DARK;
        return true;
    }
    if (strcmp(value, "light") == 0)
    {
        *theme = UI_THEME_LIGHT;
        return true;
    }

    return false;
}

static bool parse_window_mode(const char *value, enum UiWindowMode *mode)
{
    if (value == NULL || mode == NULL)
    {
        return false;
    }

    if (strcmp(value, "windowed") == 0)
    {
        *mode = UI_WINDOW_MODE_WINDOWED;
        return true;
    }
    if (strcmp(value, "fullscreen") == 0)
    {
        *mode = UI_WINDOW_MODE_FULLSCREEN;
        return true;
    }

    return false;
}

static bool parse_language(const char *value, enum UiLanguage *language)
{
    return locParseLanguage(value, language);
}

static bool parse_difficulty(const char *value, enum AiDifficulty *difficulty)
{
    if (value == NULL || difficulty == NULL)
    {
        return false;
    }

    if (strcmp(value, "easy") == 0)
    {
        *difficulty = AI_DIFFICULTY_EASY;
        return true;
    }
    if (strcmp(value, "medium") == 0)
    {
        *difficulty = AI_DIFFICULTY_MEDIUM;
        return true;
    }
    if (strcmp(value, "hard") == 0)
    {
        *difficulty = AI_DIFFICULTY_HARD;
        return true;
    }

    return false;
}

static bool parse_player_color(const char *value, enum PlayerType *player)
{
    if (value == NULL || player == NULL)
    {
        return false;
    }

    if (strcmp(value, "red") == 0)
    {
        *player = PLAYER_RED;
        return true;
    }
    if (strcmp(value, "blue") == 0)
    {
        *player = PLAYER_BLUE;
        return true;
    }
    if (strcmp(value, "green") == 0)
    {
        *player = PLAYER_GREEN;
        return true;
    }
    if (strcmp(value, "black") == 0)
    {
        *player = PLAYER_BLACK;
        return true;
    }

    return false;
}

static const char *theme_label(enum UiTheme theme)
{
    return theme == UI_THEME_DARK ? "dark" : "light";
}

static const char *window_mode_label(enum UiWindowMode mode)
{
    return mode == UI_WINDOW_MODE_FULLSCREEN ? "fullscreen" : "windowed";
}

static const char *language_label(enum UiLanguage language)
{
    return locLanguageConfigName(language);
}

static const char *difficulty_label(enum AiDifficulty difficulty)
{
    switch (difficulty)
    {
    case AI_DIFFICULTY_EASY:
        return "easy";
    case AI_DIFFICULTY_HARD:
        return "hard";
    case AI_DIFFICULTY_MEDIUM:
    default:
        return "medium";
    }
}

static const char *player_color_label(enum PlayerType player)
{
    switch (player)
    {
    case PLAYER_BLUE:
        return "blue";
    case PLAYER_GREEN:
        return "green";
    case PLAYER_BLACK:
        return "black";
    case PLAYER_RED:
    default:
        return "red";
    }
}
