#include "relay_invite.h"
#include "board_rules.h"
#include "game_action.h"
#include "game_logic.h"
#include "match_session.h"
#include "netplay.h"
#include "renderer_internal.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <errno.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#endif

static int gFailureCount = 0;
static int gTestCount = 0;

static const Vector2 kBoardOrigin = {1600.0f * 0.42f, 900.0f * 0.46f};
static const unsigned int kPumpTimeoutMs = 5000u;
static const unsigned int kRelayReadyTimeoutMs = 3000u;

struct RelayProcess
{
    unsigned short port;
#ifdef _WIN32
    PROCESS_INFORMATION processInfo;
#else
    pid_t pid;
#endif
};

static bool test_relay_remote_play_starts_and_syncs_remote_setup_actions(void);
static bool test_relay_remote_play_survives_partial_websocket_sends(void);
static bool test_relay_connection_survives_delayed_websocket_fragments(void);
static bool test_relay_connection_survives_idle_heartbeats(void);
static bool test_relay_remote_end_turn_then_host_roll_stays_connected(void);
static bool test_relay_disconnect_emits_single_disconnect_event(void);
static bool run_relay_remote_play_sync_test(const char *relaySendChunk);
static bool run_idle_heartbeat_test(const char *relaySendChunk,
                                    const char *relaySendDelayMs,
                                    unsigned int idleDurationMs);

static bool choose_and_start_relay(struct RelayProcess *process);
static bool choose_and_start_relay_with_send_chunk(struct RelayProcess *process, const char *relaySendChunk);
static bool choose_and_start_relay_with_send_behavior(struct RelayProcess *process,
                                                      const char *relaySendChunk,
                                                      const char *relaySendDelayMs);
static bool start_relay_process_at_port(struct RelayProcess *process,
                                        unsigned short port,
                                        const char *relaySendChunk,
                                        const char *relaySendDelayMs);
static void stop_relay_process(struct RelayProcess *process);
static bool wait_for_relay_ready(unsigned short port, unsigned int timeoutMs);
static bool wait_for_sessions_to_sync(struct MatchSession *host,
                                      struct MatchSession *client,
                                      unsigned int timeoutMs,
                                      bool (*predicate)(const struct MatchSession *host, const struct MatchSession *client));
static bool keep_sessions_connected_while_idle(struct MatchSession *host,
                                               struct MatchSession *client,
                                               unsigned int durationMs);
static bool lobby_ready_for_match_start(const struct MatchSession *host, const struct MatchSession *client);
static bool match_started_and_synced(const struct MatchSession *host, const struct MatchSession *client);
static bool action_sync_complete(const struct MatchSession *host, const struct MatchSession *client);
static bool snapshot_sync_complete(const struct MatchSession *host, const struct MatchSession *client);
static void configure_two_player_relay_host(struct MatchSession *session);
static bool start_match_until_remote_player_turn(struct MatchSession *host,
                                                 struct MatchSession *client,
                                                 enum PlayerType remotePlayer,
                                                 int maxAttempts);
static bool find_valid_setup_settlement(const struct Map *map, enum PlayerType player, struct GameAction *actionOut);
static bool find_valid_setup_road(const struct Map *map, enum PlayerType player, struct GameAction *actionOut);
static unsigned short choose_test_port(unsigned int attempt);
static void pump_sessions_once(struct MatchSession *host, struct MatchSession *client);
static uint64_t now_ms(void);
static void sleep_ms(unsigned int milliseconds);
static bool socket_layer_init(void);
static void socket_layer_shutdown(void);
static bool can_connect_loopback(unsigned short port);
static void set_process_env(const char *name, const char *value);

#define ASSERT_TRUE(expr)                                                                                              \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(expr))                                                                                                   \
        {                                                                                                              \
            fprintf(stderr, "%s:%d: assertion failed: %s\n", __func__, __LINE__, #expr);                             \
            return false;                                                                                              \
        }                                                                                                              \
    } while (0)

#define ASSERT_FALSE(expr) ASSERT_TRUE(!(expr))

#define ASSERT_EQ_INT(expected, actual)                                                                                \
    do                                                                                                                 \
    {                                                                                                                  \
        const int expectedValue = (expected);                                                                          \
        const int actualValue = (actual);                                                                              \
        if (expectedValue != actualValue)                                                                              \
        {                                                                                                              \
            fprintf(stderr, "%s:%d: expected %d but was %d\n", __func__, __LINE__, expectedValue, actualValue);      \
            return false;                                                                                              \
        }                                                                                                              \
    } while (0)

static bool test_relay_invites(void)
{
    char text[192];
    struct RelayInvite invite;
    const char *invalid[] = {
        "soc://:443/ROOM", "soc://host:0/ROOM", "soc://host:65536/X",
        "soc://host:443/", "soc://host:443/X?role=HOST", "soc://host:443/X/Y",
        "soc://host:443/12345678901234567890123456789012", "ws://host:443/X"
    };
    if (!relayInviteFormat(text, sizeof(text), "my-relay.example", 10000, "Az2_3-4.") ||
        !relayInviteParse(text, &invite) || strcmp(invite.host, "my-relay.example") ||
        invite.port != 10000 || strcmp(invite.room, "Az2_3-4.") ||
        relayInviteFormat(text, 8, "localhost", 443, "ABCD"))
    {
        return false;
    }
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
    {
        if (relayInviteParse(invalid[i], &invite) || invite.port != 10000)
        {
            return false;
        }
    }
    return relayInviteParse("soc://127.0.0.1:443/ABC123", &invite) && invite.port == 443;
}

static bool test_room_recovery(void)
{
    struct MatchSession host, client, observer;
    matchSessionInit(&host);
    matchSessionInit(&client);
    matchSessionInit(&observer);
    ASSERT_TRUE(setupMap(&host.map));
    matchSessionConfigurePrivateHost(&host, PLAYER_BLUE);
    configure_two_player_relay_host(&host);
    const unsigned short port = choose_test_port(17);
    ASSERT_TRUE(matchSessionOpenPrivateHost(&host, port));
    matchSessionConfigurePrivateClient(&client, PLAYER_NONE);
    ASSERT_TRUE(matchSessionOpenPrivateClient(&client, "127.0.0.1", port));
    ASSERT_TRUE(wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, lobby_ready_for_match_start));
    ASSERT_TRUE(matchSessionToggleReady(&client));
    ASSERT_TRUE(matchSessionToggleReady(&host));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 100));
    ASSERT_TRUE(matchSessionCanStartNetplayMatch(&host));
    ASSERT_TRUE(matchSessionChooseColor(&client, PLAYER_GREEN));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 100));
    ASSERT_EQ_INT(PLAYER_GREEN, client.localPlayer);
    ASSERT_FALSE(matchSessionCanStartNetplayMatch(&host));
    ASSERT_TRUE(matchSessionChooseColor(&client, PLAYER_RED));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 100));
    ASSERT_TRUE(matchSessionChat(&client, "hello"));
    ASSERT_TRUE(matchSessionToggleReady(&client));
    ASSERT_TRUE(matchSessionToggleReady(&host));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 100));
    ASSERT_TRUE(strstr(host.room.chat, "hello"));
    ASSERT_TRUE(matchSessionStartNetplayMatch(&host));
    ASSERT_TRUE(wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, match_started_and_synced));
    host.map.phase = GAME_PHASE_PLAY;
    host.map.currentPlayer = PLAYER_BLUE;
    host.map.rolledThisTurn = true;
    host.map.players[PLAYER_BLUE].resources[RESOURCE_WOOD] = 2;
    host.map.players[PLAYER_RED].resources[RESOURCE_CLAY] = 3;
    matchSessionRefreshStateHash(&host);
    ASSERT_TRUE(matchSessionBroadcastState(&host));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 150));
    struct TradeCommand post = {.operation = TRADE_POST, .target = PLAYER_RED,
                                .terms = {RESOURCE_WOOD, RESOURCE_CLAY, 1, 1}};
    ASSERT_TRUE(tradeSubmit(&host, post));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 150));
    ASSERT_TRUE(client.market.active);
    ASSERT_TRUE(tradeSubmit(&client, (struct TradeCommand){.operation = TRADE_REPLY, .terms = post.terms}));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 150));
    ASSERT_TRUE(tradeSubmit(&host, (struct TradeCommand){.operation = TRADE_SELECT, .revision = 1, .target = PLAYER_RED}));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 150));
    ASSERT_EQ_INT(host.stateHash, client.stateHash);
    ASSERT_EQ_INT(1, client.market.count);
    ASSERT_EQ_INT(1, client.map.players[PLAYER_BLUE].resources[RESOURCE_WOOD]);
    host.map.currentPlayer = PLAYER_RED;
    matchSessionRefreshStateHash(&host);
    ASSERT_TRUE(matchSessionBroadcastState(&host));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 150));
    ASSERT_TRUE(tradeSubmit(&client, (struct TradeCommand){.operation = TRADE_POST, .target = PLAYER_BLUE,
                                                          .terms = {RESOURCE_CLAY, RESOURCE_WOOD, 1, 1}}));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 150));
    ASSERT_EQ_INT(PLAYER_RED, host.market.owner);
    ASSERT_TRUE(tradeSubmit(&host, (struct TradeCommand){.operation = TRADE_REPLY,
                                                        .terms = {RESOURCE_CLAY, RESOURCE_WOOD, 2, 1}}));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 150));
    ASSERT_EQ_INT(2, client.market.replies[PLAYER_BLUE].terms.giveCount);
    ASSERT_TRUE(tradeSubmit(&client, (struct TradeCommand){.operation = TRADE_SELECT, .revision = 1, .target = PLAYER_BLUE}));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 150));
    ASSERT_EQ_INT(host.stateHash, client.stateHash);
    ASSERT_EQ_INT(2, client.market.count);
    host.map.currentPlayer = PLAYER_BLUE;
    host.map.players[PLAYER_BLUE].resources[RESOURCE_WOOD] = 2;
    host.map.players[PLAYER_RED].resources[0] = 15;
    host.map.players[PLAYER_RED].developmentCards[0] = 7;
    host.map.discardRemaining[PLAYER_RED] = 7;
    matchSessionRefreshStateHash(&host);
    matchSessionConfigurePrivateClient(&observer, PLAYER_NONE);
    observer.room.watching = true;
    ASSERT_TRUE(matchSessionOpenPrivateClient(&observer, "127.0.0.1", port));
    for (int i = 0; i < 100 && !observer.matchStarted; i++)
    {
        pump_sessions_once(&host, &client);
        matchSessionUpdate(&observer);
        sleep_ms(5);
    }
    ASSERT_TRUE(observer.matchStarted);
    ASSERT_EQ_INT(host.map.tiles[0].type, observer.map.tiles[0].type);
    ASSERT_EQ_INT(0, observer.map.players[PLAYER_RED].resources[0]);
    ASSERT_EQ_INT(0, observer.map.players[PLAYER_RED].developmentCards[0]);
    ASSERT_EQ_INT(0, observer.map.developmentDeckCount);
    ASSERT_EQ_INT(0, observer.map.discardRemaining[PLAYER_RED]);
    ASSERT_FALSE(matchSessionLocalCanActOnCurrentDecision(&observer));
    // Inspect the decoded transport events before the spectator session can filter them.
    unsigned char publicBytes[1024];
    size_t publicSize = 0;
    for (int pass = 0; pass < 2; pass++)
    {
        host.map.players[PLAYER_BLUE].resources[2]++;
        host.map.players[PLAYER_BLUE].developmentCards[1]++;
        host.map.developmentDeck[0] = pass;
        host.map.discardRemaining[PLAYER_RED]++;
        host.map.awaitingThiefVictimSelection = pass != 0;
        matchSessionRefreshStateHash(&host);
        ASSERT_TRUE(matchSessionBroadcastState(&host));
        bool received = false;
        for (int i = 0; i < 30; i++)
        {
            pump_sessions_once(&host, &client);
            netplayUpdate(observer.netplay);
            struct NetplayEvent event;
            while (netplayPollEvent(observer.netplay, &event))
            {
                ASSERT_EQ_INT(NETPLAY_EVENT_ROOM, event.type);
                ASSERT_TRUE(event.payloadSize <= sizeof(publicBytes));
                if (!pass)
                {
                    publicSize = event.payloadSize;
                    memcpy(publicBytes, event.payload, publicSize);
                }
                else
                {
                    ASSERT_EQ_INT(publicSize, event.payloadSize);
                    ASSERT_TRUE(memcmp(publicBytes, event.payload, publicSize) == 0);
                }
                received = true;
            }
            sleep_ms(5);
        }
        ASSERT_TRUE(received);
    }
    matchSessionShutdown(&observer);
    for (int phase = 0; phase < 3; phase++)
    {
        host.map.discardRemaining[PLAYER_RED] = phase == 0 ? 7 : 0;
        if (phase == 1)
        {
            ASSERT_TRUE(tradeSubmit(&host, post));
            ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 150));
            ASSERT_TRUE(client.market.active);
        }
        host.map.awaitingThiefVictimSelection = phase == 2;
        matchSessionRefreshStateHash(&host);
        netplayDestroy(client.netplay);
        client.netplay = NULL;
        for (int i = 0; i < 100 && host.remotePeerForPlayer[PLAYER_RED] >= 0; i++)
        {
            matchSessionUpdate(&host);
            sleep_ms(5);
        }
        ASSERT_EQ_INT(-1, host.remotePeerForPlayer[PLAYER_RED]);
        ASSERT_EQ_INT(MATCH_SEAT_REMOTE, host.seatAuthority[PLAYER_RED]);
        ASSERT_FALSE(matchSessionTakeover(&host));
        if (phase == 0)
        {
            matchSessionConfigurePrivateClient(&observer, PLAYER_RED);
            ASSERT_TRUE(matchSessionOpenPrivateClient(&observer, "127.0.0.1", port));
            for (int i = 0; i < 100 && observer.connectionStatus != MATCH_CONNECTION_ERROR; i++)
            {
                pump_sessions_once(&host, &observer);
                sleep_ms(5);
            }
            ASSERT_EQ_INT(MATCH_CONNECTION_ERROR, observer.connectionStatus);
            ASSERT_FALSE(observer.initialSnapshotReceived);
            ASSERT_EQ_INT(-1, host.remotePeerForPlayer[PLAYER_RED]);
            matchSessionShutdown(&observer);
            matchSessionUpdate(&host);
        }
        ASSERT_FALSE(host.pendingTradeOfferActive);
        ASSERT_FALSE(host.market.active);
        if (phase == 2)
        {
            host.room.takeoverAt[PLAYER_RED] = netplaySeconds() - 0.1;
            ASSERT_TRUE(matchSessionTakeover(&host));
            ASSERT_EQ_INT(MATCH_SEAT_AI, host.seatAuthority[PLAYER_RED]);
        }
        ASSERT_TRUE(matchSessionOpenPrivateClient(&client, "127.0.0.1", port));
        ASSERT_TRUE(wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, snapshot_sync_complete));
        ASSERT_EQ_INT(PLAYER_RED, client.localPlayer);
        ASSERT_EQ_INT(MATCH_SEAT_REMOTE, host.seatAuthority[PLAYER_RED]);
        ASSERT_EQ_INT(15, client.map.players[PLAYER_RED].resources[0]);
        ASSERT_FALSE(client.market.active);
        ASSERT_EQ_INT(2, client.market.count);
    }
    char checkpoint[80];
    snprintf(checkpoint, sizeof(checkpoint), "test-host-%u-%llu.save", port, (unsigned long long)now_ms());
    ASSERT_FALSE(matchSessionAutosaveHost(&client, checkpoint));
    ASSERT_TRUE(matchSessionWriteCheckpoint(&host, checkpoint));
    const uint32_t layoutSeed = host.layout.seed;
    const uint32_t savedRandom = host.privateRandom;
    const int nextDie = gameRollDie(&host.privateRandom);
    host.privateRandom = savedRandom;
    host.pendingTradeOfferActive = true;
    ASSERT_FALSE(matchSessionWriteCheckpoint(&host, checkpoint));
    host.pendingTradeOfferActive = false;
    host.map.players[PLAYER_BLUE].resources[RESOURCE_WOOD] = 3;
    matchSessionRefreshStateHash(&host);
    ASSERT_TRUE(matchSessionAutosaveHost(&host, checkpoint));
    ASSERT_EQ_INT(host.stateHash, host.room.checkpointHash);
    matchSessionShutdown(&host);
    host.privateRandom = 0;
    host.layout.seed = 0;
    host.layoutAvailable = false;
    for (int i = 0; i < 50 && client.ready; i++)
    {
        matchSessionUpdate(&client);
        sleep_ms(5);
    }
    ASSERT_FALSE(client.ready);
    ASSERT_TRUE(client.reconnectAttemptAtSeconds > netplaySeconds());
    matchSessionConfigurePrivateHost(&host, PLAYER_BLUE);
    configure_two_player_relay_host(&host);
    ASSERT_TRUE(matchSessionOpenPrivateHost(&host, port));
    // A stranger occupying the original color in the new lobby cannot claim its hand.
    host.remotePeerForPlayer[PLAYER_RED] = 0;
    memset(host.room.owners[PLAYER_RED], 42, 16);
    ASSERT_FALSE(matchSessionRestoreCheckpoint(&host, checkpoint));
    ASSERT_FALSE(host.matchStarted);
    host.remotePeerForPlayer[PLAYER_RED] = -1;
    ASSERT_TRUE(matchSessionRestoreCheckpoint(&host, checkpoint));
    ASSERT_EQ_INT(2, host.market.count);
    ASSERT_TRUE(host.layoutAvailable && host.layout.seed == layoutSeed);
    ASSERT_TRUE(host.privateRandom == savedRandom);
    ASSERT_EQ_INT(nextDie, gameRollDie(&host.privateRandom));
    ASSERT_EQ_INT(3, host.map.players[PLAYER_BLUE].resources[RESOURCE_WOOD]);
    ASSERT_EQ_INT(0, remove(checkpoint));
    client.reconnectAttemptAtSeconds = netplaySeconds();
    ASSERT_TRUE(wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, snapshot_sync_complete));
    ASSERT_EQ_INT(PLAYER_RED, client.localPlayer);
    ASSERT_TRUE(client.map.awaitingThiefVictimSelection);
    host.map.phase = GAME_PHASE_GAME_OVER;
    host.map.winner = PLAYER_BLUE;
    matchSessionRefreshStateHash(&host);
    ASSERT_TRUE(matchSessionBroadcastState(&host));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 100));
    ASSERT_TRUE(matchSessionToggleReady(&host));
    ASSERT_TRUE(gameHasWinner(&host.map));
    ASSERT_TRUE(matchSessionToggleReady(&client));
    ASSERT_TRUE(keep_sessions_connected_while_idle(&host, &client, 150));
    ASSERT_EQ_INT(GAME_PHASE_SETUP, host.map.phase);
    ASSERT_EQ_INT(0, client.map.players[PLAYER_RED].resources[0]);
    ASSERT_EQ_INT(PLAYER_RED, client.localPlayer);
    matchSessionShutdown(&client);
    matchSessionShutdown(&host);
    return true;
}

int main(void)
{
    const struct
    {
        const char *name;
        bool (*fn)(void);
    } tests[] = {
        {"room readiness, spectators, recovery and rematch", test_room_recovery},
        {"relay invitations round-trip and reject invalid input", test_relay_invites},
        {"relay remote play starts a match and syncs remote setup actions",
         test_relay_remote_play_starts_and_syncs_remote_setup_actions},
        {"relay remote play survives partial websocket sends",
         test_relay_remote_play_survives_partial_websocket_sends},
        {"relay connection survives delayed websocket fragments",
         test_relay_connection_survives_delayed_websocket_fragments},
        {"relay connection survives idle heartbeats",
         test_relay_connection_survives_idle_heartbeats},
        {"relay remote end turn then host roll stays connected",
         test_relay_remote_end_turn_then_host_roll_stays_connected},
        {"relay disconnect emits one disconnect event",
         test_relay_disconnect_emits_single_disconnect_event},
    };

    if (!socket_layer_init())
    {
        fprintf(stderr, "failed to initialize socket layer for remote play tests\n");
        return 1;
    }

    for (int i = 0; i < (int)(sizeof(tests) / sizeof(tests[0])); i++)
    {
        gTestCount++;
        if (tests[i].fn())
        {
            printf("[PASS] %s\n", tests[i].name);
        }
        else
        {
            gFailureCount++;
            printf("[FAIL] %s\n", tests[i].name);
        }
    }

    socket_layer_shutdown();
    printf("\n%d/%d remote play tests passed\n", gTestCount - gFailureCount, gTestCount);
    return gFailureCount == 0 ? 0 : 1;
}

static bool test_relay_remote_play_starts_and_syncs_remote_setup_actions(void)
{
    return run_relay_remote_play_sync_test(NULL);
}

static bool test_relay_remote_play_survives_partial_websocket_sends(void)
{
    return run_relay_remote_play_sync_test("1024");
}

static bool test_relay_connection_survives_delayed_websocket_fragments(void)
{
    return run_idle_heartbeat_test("8", "150", 6000u);
}

static bool test_relay_connection_survives_idle_heartbeats(void)
{
    return run_idle_heartbeat_test(NULL, NULL, 12000u);
}

static bool run_idle_heartbeat_test(const char *relaySendChunk,
                                    const char *relaySendDelayMs,
                                    unsigned int idleDurationMs)
{
    struct RelayProcess relayProcess;
    struct NetplayState *host = NULL;
    struct NetplayState *client = NULL;
    bool relayStarted = false;
    bool hostConnected = false;
    bool clientConnected = false;
    bool clientReceivedHello = false;
    bool success = false;
    const int seatAuthority[MAX_PLAYERS] = {
        MATCH_SEAT_REMOTE,
        MATCH_SEAT_LOCAL,
        MATCH_SEAT_AI,
        MATCH_SEAT_AI};
    const uint64_t connectDeadline = now_ms() + kPumpTimeoutMs;
    const uint64_t idleDeadlineMs = idleDurationMs;

    memset(&relayProcess, 0, sizeof(relayProcess));

#define REQUIRE_TRUE(expr)                                                                                             \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(expr))                                                                                                   \
        {                                                                                                              \
            fprintf(stderr, "%s:%d: assertion failed: %s\n", __func__, __LINE__, #expr);                             \
            goto cleanup;                                                                                              \
        }                                                                                                              \
    } while (0)

    if (!choose_and_start_relay_with_send_behavior(&relayProcess, relaySendChunk, relaySendDelayMs))
    {
        goto cleanup;
    }
    relayStarted = true;

    host = netplayCreate();
    client = netplayCreate();
    REQUIRE_TRUE(host != NULL);
    REQUIRE_TRUE(client != NULL);
    REQUIRE_TRUE(netplayStartRelayHost(host, "127.0.0.1", relayProcess.port, "idle-heartbeat-test"));
    REQUIRE_TRUE(netplayStartRelayClient(client, "127.0.0.1", relayProcess.port, "idle-heartbeat-test"));

    while (now_ms() < connectDeadline && (!hostConnected || !clientConnected))
    {
        struct NetplayEvent event;

        netplayUpdate(host);
        netplayUpdate(client);

        while (netplayPollEvent(host, &event))
        {
            if (event.type == NETPLAY_EVENT_CONNECTED)
            {
                hostConnected = true;
            }
        }

        while (netplayPollEvent(client, &event))
        {
            if (event.type == NETPLAY_EVENT_CONNECTED)
            {
                clientConnected = true;
            }
        }

        if (!hostConnected || !clientConnected)
        {
            sleep_ms(10u);
        }
    }

    REQUIRE_TRUE(hostConnected);
    REQUIRE_TRUE(clientConnected);
    REQUIRE_TRUE(netplayQueueHello(host, PLAYER_RED, PLAYER_BLUE, seatAuthority));

    {
        const uint64_t helloDeadline = now_ms() + kPumpTimeoutMs;
        while (now_ms() < helloDeadline && !clientReceivedHello)
        {
            struct NetplayEvent event;

            netplayUpdate(host);
            netplayUpdate(client);

            while (netplayPollEvent(host, &event))
            {
                if (event.type == NETPLAY_EVENT_DISCONNECTED)
                {
                    fprintf(stderr, "%s:%d: host disconnected during hello: %s\n", __func__, __LINE__, event.message);
                    goto cleanup;
                }
            }

            while (netplayPollEvent(client, &event))
            {
                if (event.type == NETPLAY_EVENT_HELLO)
                {
                    clientReceivedHello = true;
                }
                else if (event.type == NETPLAY_EVENT_DISCONNECTED)
                {
                    fprintf(stderr, "%s:%d: client disconnected during hello: %s\n", __func__, __LINE__, event.message);
                    goto cleanup;
                }
            }

            if (!clientReceivedHello)
            {
                sleep_ms(10u);
            }
        }
    }

    REQUIRE_TRUE(clientReceivedHello);

    {
        const uint64_t idleDeadline = now_ms() + idleDeadlineMs;
        while (now_ms() < idleDeadline)
        {
            struct NetplayEvent event;

            netplayUpdate(host);
            netplayUpdate(client);

            while (netplayPollEvent(host, &event))
            {
                if (event.type == NETPLAY_EVENT_DISCONNECTED)
                {
                    fprintf(stderr, "%s:%d: host disconnected while idle: %s\n", __func__, __LINE__, event.message);
                    goto cleanup;
                }
            }

            while (netplayPollEvent(client, &event))
            {
                if (event.type == NETPLAY_EVENT_DISCONNECTED)
                {
                    fprintf(stderr, "%s:%d: client disconnected while idle: %s\n", __func__, __LINE__, event.message);
                    goto cleanup;
                }
            }

            sleep_ms(10u);
        }
    }

    success = true;

cleanup:
    if (client != NULL)
    {
        netplayDestroy(client);
    }
    if (host != NULL)
    {
        netplayDestroy(host);
    }
    if (relayStarted)
    {
        stop_relay_process(&relayProcess);
    }
#undef REQUIRE_TRUE
    return success;
}

static bool test_relay_remote_end_turn_then_host_roll_stays_connected(void)
{
    struct RelayProcess relayProcess;
    struct MatchSession host;
    struct MatchSession client;
    struct MatchSession observer;
    matchSessionInit(&observer);
    struct Map playState;
    struct GameActionResult actionResult;
    bool relayStarted = false;
    bool success = false;

#define REQUIRE_TRUE(expr)                                                                                             \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(expr))                                                                                                   \
        {                                                                                                              \
            fprintf(stderr, "%s:%d: assertion failed: %s\n", __func__, __LINE__, #expr);                             \
            goto cleanup;                                                                                              \
        }                                                                                                              \
    } while (0)

#define REQUIRE_EQ_INT(expected, actual)                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        const int expectedValue = (expected);                                                                          \
        const int actualValue = (actual);                                                                              \
        if (expectedValue != actualValue)                                                                              \
        {                                                                                                              \
            fprintf(stderr, "%s:%d: expected %d but was %d\n", __func__, __LINE__, expectedValue, actualValue);      \
            goto cleanup;                                                                                              \
        }                                                                                                              \
    } while (0)

    memset(&relayProcess, 0, sizeof(relayProcess));
    memset(&host, 0, sizeof(host));
    memset(&client, 0, sizeof(client));
    memset(&playState, 0, sizeof(playState));
    memset(&actionResult, 0, sizeof(actionResult));

    srand(1);
    matchSessionInit(&host);
    matchSessionInit(&client);

    if (!choose_and_start_relay(&relayProcess))
    {
        goto cleanup;
    }
    relayStarted = true;

    matchSessionConfigurePrivateHostRelay(&host, PLAYER_BLUE, "127.0.0.1", relayProcess.port, "end-turn-roll-test");
    configure_two_player_relay_host(&host);
    if (!matchSessionOpenPrivateHostRelay(&host, relayProcess.port, "end-turn-roll-test"))
    {
        goto cleanup;
    }

    matchSessionConfigurePrivateHostRelay(&observer, PLAYER_RED, "127.0.0.1", relayProcess.port, "end-turn-roll-test");
    REQUIRE_TRUE(matchSessionOpenPrivateHostRelay(&observer, relayProcess.port, "end-turn-roll-test"));
    REQUIRE_EQ_INT(6, strlen(observer.relayRoomCode));
    matchSessionShutdown(&observer);
    host.room.gallery = netplayCreate();
    REQUIRE_TRUE(host.room.gallery != NULL);
    matchSessionUpdate(&host);
    matchSessionConfigurePrivateClientRelay(&observer, PLAYER_NONE, "127.0.0.1", relayProcess.port, "end-turn-roll-test");
    observer.room.watching = true;
    REQUIRE_TRUE(matchSessionOpenPrivateClientRelay(&observer, relayProcess.port, "end-turn-roll-test"));

    matchSessionConfigurePrivateClientRelay(&client, PLAYER_RED, "127.0.0.1", relayProcess.port, "end-turn-roll-test");
    if (!matchSessionOpenPrivateClientRelay(&client, relayProcess.port, "end-turn-roll-test"))
    {
        goto cleanup;
    }

    if (!wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, lobby_ready_for_match_start))
    {
        goto cleanup;
    }

    REQUIRE_TRUE(matchSessionToggleReady(&client));
    REQUIRE_TRUE(matchSessionToggleReady(&host));
    REQUIRE_TRUE(keep_sessions_connected_while_idle(&host, &client, 300u));
    REQUIRE_TRUE(matchSessionStartNetplayMatch(&host));
    if (!wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, match_started_and_synced))
    {
        goto cleanup;
    }

    playState = host.map;
    playState.phase = GAME_PHASE_PLAY;
    playState.currentPlayer = PLAYER_RED;
    playState.rolledThisTurn = true;
    playState.lastDiceRoll = 6;
    playState.awaitingThiefPlacement = false;
    playState.awaitingThiefVictimSelection = false;
    playState.playedDevelopmentCardThisTurn = false;
    playState.freeRoadPlacementsRemaining = 0;
    playState.turnStartTime = 123.0;
    for (int player = PLAYER_RED; player <= PLAYER_BLACK; player++)
    {
        playState.discardRemaining[player] = 0;
    }

    host.map = playState;
    matchSessionRefreshStateHash(&host);
    REQUIRE_TRUE(matchSessionBroadcastState(&host));
    if (!wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, snapshot_sync_complete))
    {
        goto cleanup;
    }

    REQUIRE_TRUE(matchSessionLocalCanActOnCurrentDecision(&client));
    REQUIRE_TRUE(matchSessionSubmitAction(&client,
                                         &(struct GameAction){.type = GAME_ACTION_END_TURN},
                                         NULL,
                                         &actionResult));
    if (!wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, action_sync_complete))
    {
        goto cleanup;
    }

    REQUIRE_EQ_INT(PLAYER_BLUE, host.map.currentPlayer);
    REQUIRE_EQ_INT(PLAYER_BLUE, client.map.currentPlayer);
    REQUIRE_TRUE(matchSessionLocalCanActOnCurrentDecision(&host));
    REQUIRE_TRUE(matchSessionSubmitAction(&host,
                                         &(struct GameAction){.type = GAME_ACTION_ROLL_DICE, .diceRoll = 8},
                                         NULL,
                                         &actionResult));
    if (!wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, action_sync_complete))
    {
        goto cleanup;
    }

    REQUIRE_EQ_INT(8, host.map.lastDiceRoll);
    REQUIRE_EQ_INT(8, client.map.lastDiceRoll);
    for (int i = 0; i < 100 && observer.map.lastDiceRoll != 8; i++)
    {
        pump_sessions_once(&host, &client);
        matchSessionUpdate(&observer);
        sleep_ms(10);
    }
    REQUIRE_EQ_INT(8, observer.map.lastDiceRoll);
    REQUIRE_EQ_INT(0, observer.map.developmentDeckCount);
    matchSessionShutdown(&observer);
    netplayDestroy(host.room.gallery);
    host.room.gallery = NULL;
    host.room.galleryConnected = false;
    REQUIRE_TRUE(keep_sessions_connected_while_idle(&host, &client, 12000u));

    // Drop the transport while retaining the guest's private token.
    netplayDestroy(client.netplay);
    client.netplay = netplayCreate();
    client.connectionStatus = MATCH_CONNECTION_DISCONNECTED;
    client.reconnectAttemptAtSeconds = netplaySeconds() + 1.5;
    client.ready = false;
    client.initialSnapshotReceived = false;
    REQUIRE_TRUE(wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, snapshot_sync_complete));
    REQUIRE_EQ_INT(PLAYER_RED, client.localPlayer);
    success = true;

cleanup:
    matchSessionShutdown(&observer);
    matchSessionShutdown(&client);
    matchSessionShutdown(&host);
    if (relayStarted)
    {
        stop_relay_process(&relayProcess);
    }
#undef REQUIRE_TRUE
#undef REQUIRE_EQ_INT
    return success;
}

static bool run_relay_remote_play_sync_test(const char *relaySendChunk)
{
    struct RelayProcess relayProcess;
    struct MatchSession host;
    struct MatchSession client;
    struct GameActionContext actionContext = {kBoardOrigin, BOARD_HEX_RADIUS};
    struct GameAction settlementAction;
    struct GameAction roadAction;
    struct GameActionResult actionResult;
    bool relayStarted = false;
    bool success = false;

#define REQUIRE_TRUE(expr)                                                                                             \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(expr))                                                                                                   \
        {                                                                                                              \
            fprintf(stderr, "%s:%d: assertion failed: %s\n", __func__, __LINE__, #expr);                             \
            goto cleanup;                                                                                              \
        }                                                                                                              \
    } while (0)

#define REQUIRE_EQ_INT(expected, actual)                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        const int expectedValue = (expected);                                                                          \
        const int actualValue = (actual);                                                                              \
        if (expectedValue != actualValue)                                                                              \
        {                                                                                                              \
            fprintf(stderr, "%s:%d: expected %d but was %d\n", __func__, __LINE__, expectedValue, actualValue);      \
            goto cleanup;                                                                                              \
        }                                                                                                              \
    } while (0)

    memset(&relayProcess, 0, sizeof(relayProcess));
    memset(&host, 0, sizeof(host));
    memset(&client, 0, sizeof(client));
    memset(&settlementAction, 0, sizeof(settlementAction));
    memset(&roadAction, 0, sizeof(roadAction));
    memset(&actionResult, 0, sizeof(actionResult));

    srand(1);
    matchSessionInit(&host);
    matchSessionInit(&client);

    if (!choose_and_start_relay_with_send_chunk(&relayProcess, relaySendChunk))
    {
        goto cleanup;
    }
    relayStarted = true;

    matchSessionConfigurePrivateHostRelay(&host, PLAYER_BLUE, "127.0.0.1", relayProcess.port, "remote-play-test");
    configure_two_player_relay_host(&host);
    if (!matchSessionOpenPrivateHostRelay(&host, relayProcess.port, "remote-play-test"))
    {
        goto cleanup;
    }

    /* A relay socket alone does not mean another player joined. */
    const uint64_t deadline = now_ms() + kPumpTimeoutMs;
    while (!netplayIsConnected(host.netplay) && now_ms() < deadline)
    {
        matchSessionUpdate(&host);
        sleep_ms(5);
    }
    matchSessionUpdate(&host);
    REQUIRE_TRUE(netplayIsConnected(host.netplay));
    REQUIRE_TRUE(!matchSessionCanStartNetplayMatch(&host));
    REQUIRE_EQ_INT(MATCH_CONNECTION_WAITING_FOR_PLAYER, host.connectionStatus);

    char invitation[192];
    struct RelayInvite parsed;
    if (!relayInviteFormat(invitation, sizeof(invitation), "127.0.0.1", relayProcess.port, "remote-play-test") ||
        !relayInviteParse(invitation, &parsed))
    {
        goto cleanup;
    }
    matchSessionConfigurePrivateClientRelay(&client, PLAYER_RED, parsed.host, parsed.port, parsed.room);
    if (!matchSessionOpenPrivateClientRelay(&client, parsed.port, parsed.room))
    {
        goto cleanup;
    }

    if (!wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, lobby_ready_for_match_start))
    {
        goto cleanup;
    }
    REQUIRE_TRUE(!matchSessionCanStartNetplayMatch(&host));
    REQUIRE_TRUE(matchSessionToggleReady(&client));
    REQUIRE_TRUE(matchSessionToggleReady(&host));
    REQUIRE_TRUE(keep_sessions_connected_while_idle(&host, &client, 300u));
    REQUIRE_TRUE(matchSessionCanStartNetplayMatch(&host));
    REQUIRE_EQ_INT(MATCH_SEAT_REMOTE, matchSessionGetSeatAuthority(&host, PLAYER_RED));
    REQUIRE_EQ_INT(MATCH_SEAT_LOCAL, matchSessionGetSeatAuthority(&host, PLAYER_BLUE));
    REQUIRE_EQ_INT(PLAYER_RED, matchSessionGetLocalPlayer(&client));
    REQUIRE_EQ_INT(MATCH_SEAT_LOCAL, matchSessionGetSeatAuthority(&client, PLAYER_RED));
    REQUIRE_EQ_INT(PLAYER_CONTROL_DISABLED, client.map.players[PLAYER_GREEN].controlMode);
    REQUIRE_EQ_INT(PLAYER_CONTROL_DISABLED, client.map.players[PLAYER_BLACK].controlMode);
    REQUIRE_TRUE(keep_sessions_connected_while_idle(&host, &client, 100u));

    if (!start_match_until_remote_player_turn(&host, &client, PLAYER_RED, 8))
    {
        goto cleanup;
    }
    REQUIRE_TRUE(gameIsSetupSettlementTurn(&client.map));
    REQUIRE_TRUE(matchSessionLocalCanActOnCurrentDecision(&client));
    REQUIRE_TRUE(keep_sessions_connected_while_idle(&host, &client, 100u));

    REQUIRE_TRUE(find_valid_setup_settlement(&client.map, PLAYER_RED, &settlementAction));
    REQUIRE_TRUE(matchSessionSubmitAction(&client, &settlementAction, &actionContext, &actionResult));
    REQUIRE_TRUE(client.awaitingAuthoritativeUpdate);
    if (!wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, action_sync_complete))
    {
        goto cleanup;
    }
    REQUIRE_EQ_INT(STRUCTURE_TOWN, host.map.tiles[settlementAction.tileId].corners[settlementAction.cornerIndex].structure);
    REQUIRE_EQ_INT(PLAYER_RED, host.map.tiles[settlementAction.tileId].corners[settlementAction.cornerIndex].owner);
    REQUIRE_EQ_INT(STRUCTURE_TOWN, client.map.tiles[settlementAction.tileId].corners[settlementAction.cornerIndex].structure);
    REQUIRE_EQ_INT(PLAYER_RED, client.map.tiles[settlementAction.tileId].corners[settlementAction.cornerIndex].owner);
    REQUIRE_TRUE(gameIsSetupRoadTurn(&client.map));
    REQUIRE_TRUE(matchSessionLocalCanActOnCurrentDecision(&client));

    REQUIRE_TRUE(find_valid_setup_road(&client.map, PLAYER_RED, &roadAction));
    REQUIRE_TRUE(matchSessionSubmitAction(&client, &roadAction, &actionContext, &actionResult));
    if (!wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, action_sync_complete))
    {
        goto cleanup;
    }
    REQUIRE_TRUE(host.map.tiles[roadAction.tileId].sides[roadAction.sideIndex].isset);
    REQUIRE_EQ_INT(PLAYER_RED, host.map.tiles[roadAction.tileId].sides[roadAction.sideIndex].player);
    REQUIRE_TRUE(client.map.tiles[roadAction.tileId].sides[roadAction.sideIndex].isset);
    REQUIRE_EQ_INT(PLAYER_RED, client.map.tiles[roadAction.tileId].sides[roadAction.sideIndex].player);
    REQUIRE_EQ_INT(1, host.map.setupStep);
    REQUIRE_EQ_INT(1, client.map.setupStep);
    REQUIRE_EQ_INT(PLAYER_BLUE, host.map.currentPlayer);
    REQUIRE_EQ_INT(PLAYER_BLUE, client.map.currentPlayer);
    REQUIRE_TRUE(gameIsSetupSettlementTurn(&host.map));
    REQUIRE_TRUE(gameIsSetupSettlementTurn(&client.map));
    REQUIRE_EQ_INT((int)matchSessionGetStateHash(&host), (int)matchSessionGetStateHash(&client));
    REQUIRE_TRUE(matchSessionBroadcastState(&host));
    if (!wait_for_sessions_to_sync(&host, &client, kPumpTimeoutMs, snapshot_sync_complete))
    {
        goto cleanup;
    }
    REQUIRE_TRUE(client.initialSnapshotReceived);
    REQUIRE_TRUE(keep_sessions_connected_while_idle(&host, &client, 100u));

    success = true;

cleanup:
    matchSessionShutdown(&client);
    matchSessionShutdown(&host);
    if (relayStarted)
    {
        stop_relay_process(&relayProcess);
    }
#undef REQUIRE_TRUE
#undef REQUIRE_EQ_INT
    return success;
}

static bool test_relay_disconnect_emits_single_disconnect_event(void)
{
    struct RelayProcess relayProcess;
    struct NetplayState *host = NULL;
    struct NetplayState *client = NULL;
    bool relayStarted = false;
    bool hostConnected = false;
    bool clientConnected = false;
    int disconnectEvents = 0;
    bool success = false;

    memset(&relayProcess, 0, sizeof(relayProcess));

#define REQUIRE_TRUE(expr)                                                                                             \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(expr))                                                                                                   \
        {                                                                                                              \
            fprintf(stderr, "%s:%d: assertion failed: %s\n", __func__, __LINE__, #expr);                             \
            goto cleanup;                                                                                              \
        }                                                                                                              \
    } while (0)

    if (!choose_and_start_relay(&relayProcess))
    {
        goto cleanup;
    }
    relayStarted = true;

    host = netplayCreate();
    client = netplayCreate();
    REQUIRE_TRUE(host != NULL);
    REQUIRE_TRUE(client != NULL);
    REQUIRE_TRUE(netplayStartRelayHost(host, "127.0.0.1", relayProcess.port, "disconnect-spam-test"));
    REQUIRE_TRUE(netplayStartRelayClient(client, "127.0.0.1", relayProcess.port, "disconnect-spam-test"));

    {
        const uint64_t connectDeadline = now_ms() + kPumpTimeoutMs;
        while (now_ms() < connectDeadline && (!hostConnected || !clientConnected))
        {
            struct NetplayEvent event;

            netplayUpdate(host);
            netplayUpdate(client);

            while (netplayPollEvent(host, &event))
            {
                if (event.type == NETPLAY_EVENT_CONNECTED)
                {
                    hostConnected = true;
                }
            }

            while (netplayPollEvent(client, &event))
            {
                if (event.type == NETPLAY_EVENT_CONNECTED)
                {
                    clientConnected = true;
                }
            }

            if (!hostConnected || !clientConnected)
            {
                sleep_ms(10u);
            }
        }
    }

    REQUIRE_TRUE(hostConnected);
    REQUIRE_TRUE(clientConnected);

    netplayDestroy(client);
    client = NULL;

    {
        const uint64_t disconnectDeadline = now_ms() + kPumpTimeoutMs;
        bool sawDisconnect = false;

        while (now_ms() < disconnectDeadline && !sawDisconnect)
        {
            struct NetplayEvent event;

            netplayUpdate(host);
            while (netplayPollEvent(host, &event))
            {
                if (event.type == NETPLAY_EVENT_DISCONNECTED)
                {
                    disconnectEvents++;
                    sawDisconnect = true;
                }
            }

            if (!sawDisconnect)
            {
                sleep_ms(10u);
            }
        }
    }

    REQUIRE_TRUE(disconnectEvents == 1);
    REQUIRE_TRUE(wait_for_relay_ready(relayProcess.port, kRelayReadyTimeoutMs));

    {
        const uint64_t quietDeadline = now_ms() + 200u;
        while (now_ms() < quietDeadline)
        {
            struct NetplayEvent event;

            netplayUpdate(host);
            while (netplayPollEvent(host, &event))
            {
                if (event.type == NETPLAY_EVENT_DISCONNECTED)
                {
                    disconnectEvents++;
                }
            }
            sleep_ms(10u);
        }
    }

    REQUIRE_TRUE(disconnectEvents == 1);
    REQUIRE_TRUE(wait_for_relay_ready(relayProcess.port, kRelayReadyTimeoutMs));
    success = true;

cleanup:
    if (client != NULL)
    {
        netplayDestroy(client);
    }
    if (host != NULL)
    {
        netplayDestroy(host);
    }
    if (relayStarted)
    {
        stop_relay_process(&relayProcess);
    }
#undef REQUIRE_TRUE
    return success;
}

static bool choose_and_start_relay(struct RelayProcess *process)
{
    return choose_and_start_relay_with_send_behavior(process, NULL, NULL);
}

static bool choose_and_start_relay_with_send_chunk(struct RelayProcess *process, const char *relaySendChunk)
{
    return choose_and_start_relay_with_send_behavior(process, relaySendChunk, NULL);
}

static bool choose_and_start_relay_with_send_behavior(struct RelayProcess *process,
                                                      const char *relaySendChunk,
                                                      const char *relaySendDelayMs)
{
    if (process == NULL)
    {
        return false;
    }

    for (unsigned int attempt = 0; attempt < 16u; attempt++)
    {
        const unsigned short port = choose_test_port(attempt);
        if (start_relay_process_at_port(process, port, relaySendChunk, relaySendDelayMs))
        {
            return true;
        }
    }

    return false;
}

static bool start_relay_process_at_port(struct RelayProcess *process,
                                        unsigned short port,
                                        const char *relaySendChunk,
                                        const char *relaySendDelayMs)
{
    if (process == NULL)
    {
        return false;
    }

    set_process_env("SOC_RELAY_TEST_SEND_CHUNK", relaySendChunk);
    set_process_env("SOC_RELAY_TEST_SEND_DELAY_MS", relaySendDelayMs);

#ifdef _WIN32
    {
        STARTUPINFOA startupInfo;
        char commandLine[256];
        const char *relayBinary = getenv("SOC_RELAY_TEST_BIN");

        memset(&startupInfo, 0, sizeof(startupInfo));
        memset(&process->processInfo, 0, sizeof(process->processInfo));
        startupInfo.cb = sizeof(startupInfo);
        snprintf(commandLine,
                 sizeof(commandLine),
                 "\"%s\" %u",
                 (relayBinary != NULL && relayBinary[0] != '\0') ? relayBinary : "soc_relay.exe",
                 (unsigned int)port);

        if (!CreateProcessA(NULL,
                            commandLine,
                            NULL,
                            NULL,
                            FALSE,
                            CREATE_NO_WINDOW,
                            NULL,
                            NULL,
                            &startupInfo,
                            &process->processInfo))
        {
            set_process_env("SOC_RELAY_TEST_SEND_CHUNK", NULL);
            set_process_env("SOC_RELAY_TEST_SEND_DELAY_MS", NULL);
            return false;
        }
    }
#else
    {
        char portText[16];
        const char *relayBinary = getenv("SOC_RELAY_TEST_BIN");
        process->pid = fork();
        if (process->pid < 0)
        {
            set_process_env("SOC_RELAY_TEST_SEND_CHUNK", NULL);
            set_process_env("SOC_RELAY_TEST_SEND_DELAY_MS", NULL);
            return false;
        }

        if (process->pid == 0)
        {
            snprintf(portText, sizeof(portText), "%u", (unsigned int)port);
            execl((relayBinary != NULL && relayBinary[0] != '\0') ? relayBinary : "./soc_relay",
                  (relayBinary != NULL && relayBinary[0] != '\0') ? relayBinary : "./soc_relay",
                  portText,
                  NULL);
            _exit(127);
        }
    }
#endif

    set_process_env("SOC_RELAY_TEST_SEND_CHUNK", NULL);
    set_process_env("SOC_RELAY_TEST_SEND_DELAY_MS", NULL);

    process->port = port;
    if (wait_for_relay_ready(port, kRelayReadyTimeoutMs))
    {
        return true;
    }

    stop_relay_process(process);
    return false;
}

static void stop_relay_process(struct RelayProcess *process)
{
    if (process == NULL)
    {
        return;
    }

#ifdef _WIN32
    if (process->processInfo.hProcess != NULL)
    {
        TerminateProcess(process->processInfo.hProcess, 0);
        WaitForSingleObject(process->processInfo.hProcess, 2000u);
        CloseHandle(process->processInfo.hThread);
        CloseHandle(process->processInfo.hProcess);
        process->processInfo.hThread = NULL;
        process->processInfo.hProcess = NULL;
    }
#else
    if (process->pid > 0)
    {
        kill(process->pid, SIGTERM);
        (void)waitpid(process->pid, NULL, 0);
        process->pid = 0;
    }
#endif
}

static bool wait_for_relay_ready(unsigned short port, unsigned int timeoutMs)
{
    const uint64_t deadline = now_ms() + timeoutMs;

    while (now_ms() < deadline)
    {
        if (can_connect_loopback(port))
        {
            return true;
        }
        sleep_ms(50u);
    }

    return false;
}

static bool wait_for_sessions_to_sync(struct MatchSession *host,
                                      struct MatchSession *client,
                                      unsigned int timeoutMs,
                                      bool (*predicate)(const struct MatchSession *host, const struct MatchSession *client))
{
    const uint64_t deadline = now_ms() + timeoutMs;

    if (predicate == NULL)
    {
        return false;
    }

    while (now_ms() < deadline)
    {
        pump_sessions_once(host, client);
        if (predicate(host, client))
        {
            return true;
        }
        sleep_ms(10u);
    }

    return predicate(host, client);
}

static bool keep_sessions_connected_while_idle(struct MatchSession *host,
                                               struct MatchSession *client,
                                               unsigned int durationMs)
{
    const uint64_t deadline = now_ms() + durationMs;

    while (now_ms() < deadline)
    {
        pump_sessions_once(host, client);
        if (host == NULL ||
            client == NULL ||
            host->connectionStatus == MATCH_CONNECTION_DISCONNECTED ||
            host->connectionStatus == MATCH_CONNECTION_ERROR ||
            client->connectionStatus == MATCH_CONNECTION_DISCONNECTED ||
            client->connectionStatus == MATCH_CONNECTION_ERROR)
        {
            return false;
        }
        sleep_ms(10u);
    }

    return true;
}

static bool lobby_ready_for_match_start(const struct MatchSession *host, const struct MatchSession *client)
{
    return host != NULL &&
           client != NULL &&
           host->connectionStatus == MATCH_CONNECTION_CONNECTED &&
           client->connectionStatus == MATCH_CONNECTION_CONNECTED &&
           host->ready &&
           client->ready &&
           !host->matchStarted &&
           !client->matchStarted &&
           matchSessionGetLocalPlayer(client) == PLAYER_RED;
}

static bool match_started_and_synced(const struct MatchSession *host, const struct MatchSession *client)
{
    return host != NULL &&
           client != NULL &&
           host->ready &&
           client->ready &&
           host->matchStarted &&
           client->matchStarted &&
           host->connectionStatus == MATCH_CONNECTION_CONNECTED &&
           client->connectionStatus == MATCH_CONNECTION_CONNECTED &&
           matchSessionGetStateHash(host) == matchSessionGetStateHash(client);
}

static bool action_sync_complete(const struct MatchSession *host, const struct MatchSession *client)
{
    return host != NULL &&
           client != NULL &&
           host->connectionStatus == MATCH_CONNECTION_CONNECTED &&
           client->connectionStatus == MATCH_CONNECTION_CONNECTED &&
           !client->awaitingAuthoritativeUpdate &&
           matchSessionGetStateHash(host) == matchSessionGetStateHash(client);
}

static bool snapshot_sync_complete(const struct MatchSession *host, const struct MatchSession *client)
{
    return action_sync_complete(host, client) &&
           client != NULL &&
           client->initialSnapshotReceived;
}

static void configure_two_player_relay_host(struct MatchSession *session)
{
    if (session == NULL)
    {
        return;
    }

    session->seatAuthority[PLAYER_GREEN] = MATCH_SEAT_AI;
    session->seatAuthority[PLAYER_BLACK] = MATCH_SEAT_AI;
    session->map.players[PLAYER_RED].controlMode = PLAYER_CONTROL_HUMAN;
    session->map.players[PLAYER_BLUE].controlMode = PLAYER_CONTROL_HUMAN;
    session->map.players[PLAYER_GREEN].controlMode = PLAYER_CONTROL_DISABLED;
    session->map.players[PLAYER_BLACK].controlMode = PLAYER_CONTROL_DISABLED;
    session->map.players[PLAYER_RED].aiDifficulty = AI_DIFFICULTY_EASY;
    session->map.players[PLAYER_BLUE].aiDifficulty = AI_DIFFICULTY_EASY;
    session->map.players[PLAYER_GREEN].aiDifficulty = AI_DIFFICULTY_EASY;
    session->map.players[PLAYER_BLACK].aiDifficulty = AI_DIFFICULTY_EASY;
}

static bool start_match_until_remote_player_turn(struct MatchSession *host,
                                                 struct MatchSession *client,
                                                 enum PlayerType remotePlayer,
                                                 int maxAttempts)
{
    if (host == NULL || client == NULL || maxAttempts <= 0)
    {
        return false;
    }

    for (int attempt = 0; attempt < maxAttempts; attempt++)
    {
        if (attempt == 0)
        {
            if (!matchSessionStartNetplayMatch(host))
            {
                return false;
            }
        }
        else if (!matchSessionRestartNetplayMatch(host))
        {
            return false;
        }

        if (!wait_for_sessions_to_sync(host, client, kPumpTimeoutMs, match_started_and_synced))
        {
            return false;
        }

        if (host->map.currentPlayer == remotePlayer &&
            client->map.currentPlayer == remotePlayer &&
            gameIsSetupSettlementTurn(&host->map) &&
            gameIsSetupSettlementTurn(&client->map))
        {
            return true;
        }
    }

    return false;
}

static bool find_valid_setup_settlement(const struct Map *map, enum PlayerType player, struct GameAction *actionOut)
{
    if (map == NULL || actionOut == NULL)
    {
        return false;
    }

    memset(actionOut, 0, sizeof(*actionOut));
    actionOut->type = GAME_ACTION_PLACE_SETTLEMENT;

    for (int tileId = 0; tileId < LAND_TILE_COUNT; tileId++)
    {
        for (int cornerIndex = 0; cornerIndex < HEX_CORNERS; cornerIndex++)
        {
            if (!IsCanonicalSharedCorner(tileId, cornerIndex))
            {
                continue;
            }

            if (!boardIsValidSettlementPlacement(map, tileId, cornerIndex, player, kBoardOrigin, BOARD_HEX_RADIUS))
            {
                continue;
            }

            actionOut->tileId = tileId;
            actionOut->cornerIndex = cornerIndex;
            return true;
        }
    }

    return false;
}

static bool find_valid_setup_road(const struct Map *map, enum PlayerType player, struct GameAction *actionOut)
{
    if (map == NULL || actionOut == NULL)
    {
        return false;
    }

    memset(actionOut, 0, sizeof(*actionOut));
    actionOut->type = GAME_ACTION_PLACE_ROAD;

    for (int tileId = 0; tileId < LAND_TILE_COUNT; tileId++)
    {
        for (int sideIndex = 0; sideIndex < HEX_CORNERS; sideIndex++)
        {
            if (!IsCanonicalSharedEdge(tileId, sideIndex) ||
                IsSharedEdgeOccupied(map, tileId, sideIndex) ||
                !boardIsValidRoadPlacement(map, tileId, sideIndex, player, kBoardOrigin, BOARD_HEX_RADIUS) ||
                !boardEdgeTouchesCorner(tileId,
                                        sideIndex,
                                        map->setupSettlementTileId,
                                        map->setupSettlementCornerIndex,
                                        kBoardOrigin,
                                        BOARD_HEX_RADIUS))
            {
                continue;
            }

            actionOut->tileId = tileId;
            actionOut->sideIndex = sideIndex;
            return true;
        }
    }

    return false;
}

static unsigned short choose_test_port(unsigned int attempt)
{
    const unsigned int base =
#ifdef _WIN32
        (unsigned int)GetCurrentProcessId();
#else
        (unsigned int)getpid();
#endif
    return (unsigned short)(30000u + ((base + attempt) % 20000u));
}

static void pump_sessions_once(struct MatchSession *host, struct MatchSession *client)
{
    if (host != NULL)
    {
        matchSessionUpdate(host);
    }
    if (client != NULL)
    {
        matchSessionUpdate(client);
    }
}

static uint64_t now_ms(void)
{
#ifdef _WIN32
    return (uint64_t)GetTickCount64();
#else
    struct timespec spec;
    clock_gettime(CLOCK_MONOTONIC, &spec);
    return (uint64_t)spec.tv_sec * 1000u + (uint64_t)(spec.tv_nsec / 1000000u);
#endif
}

static void sleep_ms(unsigned int milliseconds)
{
#ifdef _WIN32
    Sleep(milliseconds);
#else
    usleep((useconds_t)milliseconds * 1000u);
#endif
}

static bool socket_layer_init(void)
{
#ifdef _WIN32
    WSADATA wsaData;
    return WSAStartup(MAKEWORD(2, 2), &wsaData) == 0;
#else
    return true;
#endif
}

static void socket_layer_shutdown(void)
{
#ifdef _WIN32
    WSACleanup();
#endif
}

static void set_process_env(const char *name, const char *value)
{
    if (name == NULL || name[0] == '\0')
    {
        return;
    }

#ifdef _WIN32
    _putenv_s(name, value != NULL ? value : "");
#else
    if (value != NULL)
    {
        setenv(name, value, 1);
    }
    else
    {
        unsetenv(name);
    }
#endif
}

static bool can_connect_loopback(unsigned short port)
{
    bool connected = false;
    struct sockaddr_in address;
#ifdef _WIN32
    SOCKET socketHandle = INVALID_SOCKET;
#else
    int socketHandle = -1;
#endif

    socketHandle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
#ifdef _WIN32
    if (socketHandle == INVALID_SOCKET)
#else
    if (socketHandle < 0)
#endif
    {
        return false;
    }

    memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    connected = connect(socketHandle, (const struct sockaddr *)&address, (int)sizeof(address)) == 0;

#ifdef _WIN32
    closesocket(socketHandle);
#else
    close(socketHandle);
#endif
    return connected;
}
