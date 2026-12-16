#ifndef NETPLAY_H
#define NETPLAY_H

#include "game_action.h"
#include "player.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NETPLAY_PROTOCOL_VERSION 5u
#define NETPLAY_DEFAULT_PORT 24680u
#define NETPLAY_MAX_PAYLOAD_SIZE 65536u
#define NETPLAY_MAX_STATUS_TEXT 96
#define NETPLAY_MAX_PEER_ADDRESS 127
#define NETPLAY_MAX_RELAY_ROOM_CODE 31
#define NETPLAY_MAX_HOST_REMOTE_PLAYERS 3

#define NETPLAY_CAPABILITY_HEARTBEAT 0x00000001u
#define NETPLAY_CAPABILITY_SNAPSHOT_RESYNC 0x00000002u
#define NETPLAY_CAPABILITY_ACTION_HASH_SYNC 0x00000004u

enum NetplayMode
{
    NETPLAY_MODE_NONE,
    NETPLAY_MODE_HOST,
    NETPLAY_MODE_CLIENT
};

enum NetplayConnectionState
{
    NETPLAY_CONNECTION_IDLE,
    NETPLAY_CONNECTION_LISTENING,
    NETPLAY_CONNECTION_CONNECTING,
    NETPLAY_CONNECTION_CONNECTED,
    NETPLAY_CONNECTION_DISCONNECTED,
    NETPLAY_CONNECTION_ERROR
};

enum NetplayEventType
{
    NETPLAY_EVENT_NONE,
    NETPLAY_EVENT_ROOM,
    NETPLAY_EVENT_CLIENT_CONNECTED,
    NETPLAY_EVENT_CONNECTED,
    NETPLAY_EVENT_DISCONNECTED,
    NETPLAY_EVENT_HELLO,
    NETPLAY_EVENT_LOBBY_STATE,
    NETPLAY_EVENT_MATCH_INIT,
    NETPLAY_EVENT_SNAPSHOT,
    NETPLAY_EVENT_ACTION_REQUEST,
    NETPLAY_EVENT_ACTION_RESULT,
    NETPLAY_EVENT_ACTION_REJECT,
    NETPLAY_EVENT_TRADE_OFFER,
    NETPLAY_EVENT_TRADE_RESPONSE,
    NETPLAY_EVENT_CAPABILITIES,
    NETPLAY_EVENT_RESYNC_REQUEST,
    NETPLAY_EVENT_ADDITIONAL_CLIENT_CONNECTED,
    NETPLAY_EVENT_ADDITIONAL_CLIENT_DISCONNECTED
};

struct NetplayLobbyStateInfo
{
    uint32_t inMatch;
    uint32_t revision;
    char names[MAX_PLAYERS][32];
    unsigned char confirmed[MAX_PLAYERS];
    enum PlayerControlMode controlMode[MAX_PLAYERS];
    enum AiDifficulty aiDifficulty[MAX_PLAYERS];
};

struct NetplayMatchInitInfo
{
    struct MapSetupConfig setup;
    enum PlayerControlMode controlMode[MAX_PLAYERS];
    enum AiDifficulty aiDifficulty[MAX_PLAYERS];
};

struct NetplayHelloInfo
{
    enum PlayerType assignedPlayer;
    enum PlayerType hostPlayer;
    int seatAuthority[MAX_PLAYERS];
};

struct NetplayEvent
{
    enum NetplayEventType type;
    int peerId;
    struct NetplayHelloInfo hello;
    struct NetplayLobbyStateInfo lobbyState;
    struct NetplayMatchInitInfo matchInit;
    struct GameAction action;
    struct GameActionResult result;
    bool accepted;
    uint32_t stateHash;
    uint32_t capabilityFlags;
    uint32_t protocolMinVersion;
    uint32_t protocolMaxVersion;
    char message[NETPLAY_MAX_STATUS_TEXT];
    size_t payloadSize;
    unsigned char payload[NETPLAY_MAX_PAYLOAD_SIZE];
};

struct NetplayState;

struct NetplayState *netplayCreate(void);
void netplayDestroy(struct NetplayState *state);

bool netplayStartHost(struct NetplayState *state, unsigned short port);
bool netplayStartClient(struct NetplayState *state, const char *hostAddress, unsigned short port);
bool netplayStartRelayHost(struct NetplayState *state,
                           const char *relayAddress,
                           unsigned short port,
                           const char *roomCode);
bool netplayStartRelayClient(struct NetplayState *state,
                             const char *relayAddress,
                             unsigned short port,
                             const char *roomCode);
bool netplayQueueRoom(struct NetplayState *state, int peer, const void *data, size_t size);
void netplayAllowGame(struct NetplayState *state, int peer, bool allowed);
double netplaySeconds(void);
void netplayDescribeLink(const struct NetplayState *state, char *text, size_t size);
void netplayUpdate(struct NetplayState *state);
bool netplayPollEvent(struct NetplayState *state, struct NetplayEvent *event);

bool netplayQueueHello(struct NetplayState *state,
                       enum PlayerType assignedPlayer,
                       enum PlayerType hostPlayer,
                       const int seatAuthority[MAX_PLAYERS]);
bool netplayQueueHelloForHostPeer(struct NetplayState *state,
                                  int peerId,
                                  enum PlayerType assignedPlayer,
                                  enum PlayerType hostPlayer,
                                  const int seatAuthority[MAX_PLAYERS]);
bool netplayQueueLobbyState(struct NetplayState *state, const struct NetplayLobbyStateInfo *info);
bool netplayQueueLobbyStateForHostPeer(struct NetplayState *state,
                                       int peerId,
                                       const struct NetplayLobbyStateInfo *info);
bool netplayQueueMatchInit(struct NetplayState *state, const struct NetplayMatchInitInfo *info);
bool netplayQueueSnapshot(struct NetplayState *state, const unsigned char *payload, size_t payloadSize);
bool netplayQueueActionRequest(struct NetplayState *state, const struct GameAction *action);
bool netplayQueueActionResult(struct NetplayState *state,
                              const struct GameAction *action,
                              const struct GameActionResult *result,
                              uint32_t stateHash);
bool netplayQueueActionReject(struct NetplayState *state, const char *message, uint32_t stateHash);
bool netplayQueueActionRejectForHostPeer(struct NetplayState *state,
                                         int peerId,
                                         const char *message,
                                         uint32_t stateHash);
bool netplayQueueTradeOffer(struct NetplayState *state, const struct GameAction *offerAction);
bool netplayQueueTradeOfferForHostPeer(struct NetplayState *state,
                                       int peerId,
                                       const struct GameAction *offerAction);
bool netplayQueueTradeResponse(struct NetplayState *state,
                               const struct GameAction *offerAction,
                               bool accepted,
                               uint32_t stateHash);
bool netplayQueueTradeResponseForHostPeer(struct NetplayState *state,
                                          int peerId,
                                          const struct GameAction *offerAction,
                                          bool accepted,
                                          uint32_t stateHash);
bool netplayQueueCapabilities(struct NetplayState *state,
                              uint32_t capabilityFlags,
                              uint32_t protocolMinVersion,
                              uint32_t protocolMaxVersion);
bool netplayQueueResyncRequest(struct NetplayState *state, uint32_t stateHash, const char *reason);

enum NetplayMode netplayGetMode(const struct NetplayState *state);
enum NetplayConnectionState netplayGetConnectionState(const struct NetplayState *state);
bool netplayIsRelayTransport(const struct NetplayState *state);
bool netplayIsConnected(const struct NetplayState *state);
const char *netplayGetLastError(const struct NetplayState *state);
const char *netplayGetPeerAddress(const struct NetplayState *state);
const char *netplayGetLocalAddress(const struct NetplayState *state);
unsigned short netplayGetPort(const struct NetplayState *state);
int netplayGetTrackedHostPeerCount(const struct NetplayState *state);

#endif
