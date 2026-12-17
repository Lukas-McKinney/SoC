#ifndef MATCH_SESSION_H
#define MATCH_SESSION_H

#include "game_action.h"
#include "trade_market.h"
#include "map.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MATCH_SESSION_MAX_RELAY_ROOM_CODE 31

struct GameActionContext;
struct GameActionResult;
struct NetplayLobbyStateInfo;
struct NetplayState;

enum MatchSeatAuthority
{
    MATCH_SEAT_LOCAL,
    MATCH_SEAT_REMOTE,
    MATCH_SEAT_AI
};

enum MatchNetworkMode
{
    MATCH_NETWORK_NONE,
    MATCH_NETWORK_PRIVATE_HOST,
    MATCH_NETWORK_PRIVATE_CLIENT
};

enum MatchConnectionStatus
{
    MATCH_CONNECTION_LOCAL,
    MATCH_CONNECTION_WAITING_FOR_PLAYER,
    MATCH_CONNECTION_CONNECTING,
    MATCH_CONNECTION_SYNCING,
    MATCH_CONNECTION_CONNECTED,
    MATCH_CONNECTION_DISCONNECTED,
    MATCH_CONNECTION_ERROR
};

struct MatchRoom
{
    char names[MAX_PLAYERS][32];
    unsigned char confirmed[MAX_PLAYERS];
    uint32_t revision;
    unsigned char token[16];
    unsigned char owners[MAX_PLAYERS][16];
    double takeoverAt[MAX_PLAYERS];
    bool endpointSaved;
    bool watching;
    struct NetplayState *gallery;
    bool galleryConnected;
    double galleryRetryAt;
    bool spectators[MAX_PLAYERS];
    bool muted;
    char chat[128];
    char draft[80];
    bool typing;
    double syncDeadline;
    double retryRelayAt;
    uint32_t publicHash;
    uint32_t checkpointHash;
    bool publicDirty;
};

struct MatchSession
{
    uint32_t privateRandom;
    uint32_t localTurn;
    struct Map beforePlacement;
    struct Map beforePrediction;
    uint32_t placementHash;
    bool placementUndoAvailable;
    struct BoardLayout layout;
    bool fixedLayout;
    bool layoutAvailable;
    struct MatchRoom room;
    struct TradeMarket market;
    bool tradeDirty;
    struct Map map;
    bool isHost;
    enum PlayerType localPlayer;
    enum MatchSeatAuthority seatAuthority[MAX_PLAYERS];
    uint32_t stateHash;
    enum MatchNetworkMode networkMode;
    enum MatchConnectionStatus connectionStatus;
    bool ready;
    bool matchStarted;
    bool pendingUiResetForMatchInit;
    bool awaitingAuthoritativeUpdate;
    bool initialSnapshotReceived;
    bool pendingTradeOfferActive;
    bool pendingTradeAwaitingLocalResponse;
    bool pendingTradeRequestedByRemote;
    struct GameAction pendingTradeOffer;
    int pendingTradePeerId;
    struct NetplayState *netplay;
    char connectionError[96];
    char reconnectHost[128];
    unsigned short reconnectPort;
    double reconnectAttemptAtSeconds;
    double nextResyncRequestAtSeconds;
    int reconnectAttempts;
    bool reconnectEnabled;
    bool reconnectNotified;
    bool relayTransport;
    char relayServerAddress[128];
    unsigned short relayServerPort;
    char relayRoomCode[MATCH_SESSION_MAX_RELAY_ROOM_CODE + 1];
    uint32_t peerCapabilityFlags;
    uint32_t peerProtocolMinVersion;
    uint32_t peerProtocolMaxVersion;
    bool peerCapabilitiesReceived;
    int remotePeerForPlayer[MAX_PLAYERS];
};

bool matchSessionToggleReady(struct MatchSession *session);
bool matchSessionChooseColor(struct MatchSession *session, enum PlayerType color);
bool matchSessionChat(struct MatchSession *session, const char *text);
bool matchSessionTakeover(struct MatchSession *session);
bool matchSessionAutosaveHost(struct MatchSession *session, const char *path);
bool matchSessionWriteCheckpoint(const struct MatchSession *session, const char *path);
bool matchSessionRestoreCheckpoint(struct MatchSession *session, const char *path);
bool matchSessionNewLocalBoard(struct MatchSession *session);
void matchSessionInit(struct MatchSession *session);
void matchSessionShutdown(struct MatchSession *session);
void matchSessionConfigureHotseat(struct MatchSession *session);
void matchSessionConfigureSinglePlayer(struct MatchSession *session, enum PlayerType localPlayer);
void matchSessionConfigurePrivateHost(struct MatchSession *session, enum PlayerType localPlayer);
void matchSessionConfigurePrivateClient(struct MatchSession *session, enum PlayerType localPlayer);
void matchSessionConfigurePrivateHostRelay(struct MatchSession *session,
                                           enum PlayerType localPlayer,
                                           const char *relayServerAddress,
                                           unsigned short relayServerPort,
                                           const char *roomCode);
void matchSessionConfigurePrivateClientRelay(struct MatchSession *session,
                                             enum PlayerType localPlayer,
                                             const char *relayServerAddress,
                                             unsigned short relayServerPort,
                                             const char *roomCode);
bool matchSessionOpenPrivateHost(struct MatchSession *session, unsigned short port);
bool matchSessionOpenPrivateClient(struct MatchSession *session, const char *hostAddress, unsigned short port);
bool matchSessionOpenPrivateHostRelay(struct MatchSession *session,
                                      unsigned short relayServerPort,
                                      const char *roomCode);
bool matchSessionOpenPrivateClientRelay(struct MatchSession *session,
                                        unsigned short relayServerPort,
                                        const char *roomCode);
void matchSessionUpdate(struct MatchSession *session);
void matchSessionSetSeatAuthority(struct MatchSession *session, enum PlayerType player, enum MatchSeatAuthority authority);
enum MatchSeatAuthority matchSessionGetSeatAuthority(const struct MatchSession *session, enum PlayerType player);
enum PlayerType matchSessionGetLocalPlayer(const struct MatchSession *session);
bool matchSessionLocalControlsPlayer(const struct MatchSession *session, enum PlayerType player);
bool matchSessionLocalCanActOnCurrentDecision(const struct MatchSession *session);
bool matchSessionCanUndoPlacement(const struct MatchSession *session);
bool matchSessionUndoPlacement(struct MatchSession *session);
bool matchSessionSubmitAction(struct MatchSession *session,
                              const struct GameAction *action,
                              const struct GameActionContext *context,
                              struct GameActionResult *result);
bool matchSessionApplyAuthoritativeSnapshot(struct MatchSession *session,
                                            const unsigned char *payload,
                                            size_t payloadSize);
bool matchSessionApplyLobbyState(struct MatchSession *session,
                                 const struct NetplayLobbyStateInfo *info);
bool matchSessionBroadcastState(struct MatchSession *session);
bool matchSessionHasPendingTradeOfferForLocalResponse(const struct MatchSession *session);
bool matchSessionGetPendingTradeOffer(const struct MatchSession *session, struct GameAction *offerAction);
bool matchSessionRespondToPendingTradeOffer(struct MatchSession *session, bool accept);
bool matchSessionIsNetplay(const struct MatchSession *session);
bool matchSessionIsReady(const struct MatchSession *session);
bool matchSessionHasStarted(const struct MatchSession *session);
bool matchSessionCanStartNetplayMatch(const struct MatchSession *session);
bool matchSessionStartNetplayMatch(struct MatchSession *session);
bool matchSessionRestartNetplayMatch(struct MatchSession *session);
bool matchSessionHostToggleNetplayLobbySeat(struct MatchSession *session, enum PlayerType player);
bool matchSessionHostCycleNetplayLobbyAiDifficulty(struct MatchSession *session);
bool matchSessionConsumePendingMatchInitUiReset(struct MatchSession *session);
bool matchSessionShouldAnimateLocalRoll(const struct MatchSession *session);
bool matchSessionShouldRunAi(const struct MatchSession *session);
bool matchSessionIsHost(const struct MatchSession *session);
enum MatchConnectionStatus matchSessionGetConnectionStatus(const struct MatchSession *session);
const char *matchSessionGetConnectionError(const struct MatchSession *session);
void matchSessionRefreshStateHash(struct MatchSession *session);
uint32_t matchSessionGetStateHash(const struct MatchSession *session);
void matchSessionSetActive(struct MatchSession *session);
const struct MatchSession *matchSessionGetActive(void);
struct MatchSession *matchSessionGetActiveMutable(void);

#endif
