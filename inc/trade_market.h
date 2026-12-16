#ifndef TRADE_MARKET_H
#define TRADE_MARKET_H
#include <stddef.h>

#include "game_action.h"

#define TRADE_HISTORY_SIZE 8
#define TRADE_ALL MAX_PLAYERS
#define TRADE_BANK MAX_PLAYERS

struct MatchSession;

// All terms are expressed from the initiating player's perspective.
struct TradeTerms
{
    uint8_t give, receive, giveCount, receiveCount;
};

enum TradeReplyStatus { TRADE_NONE, TRADE_WAITING, TRADE_YES, TRADE_NO };
enum TradeOperation { TRADE_POST, TRADE_REPLY, TRADE_DECLINE, TRADE_SELECT, TRADE_CANCEL, TRADE_WISH };

struct TradeReply
{
    uint32_t revision;
    struct TradeTerms terms;
    uint8_t status;
};

struct TradeRecord
{
    struct TradeTerms terms;
    uint8_t from, to;
};

struct TradeMarket
{
    uint32_t id;
    uint8_t active, owner, target;
    struct TradeTerms offer;
    struct TradeReply replies[MAX_PLAYERS];
    uint8_t wishes[MAX_PLAYERS];
    uint8_t count;
    struct TradeRecord history[TRADE_HISTORY_SIZE];
};

struct TradeCommand
{
    uint32_t id, revision;
    uint8_t operation, target;
    struct TradeTerms terms;
};

bool tradeMarketValid(const struct TradeMarket *market);
enum PlayerType tradeViewer(const struct MatchSession *session);
bool tradeApply(struct MatchSession *session, enum PlayerType actor, struct TradeCommand command);
bool tradeSubmit(struct MatchSession *session, struct TradeCommand command);
void tradeCancel(struct MatchSession *session);
void tradeRecordBank(struct MatchSession *session, const struct GameAction *action);
void tradeSync(struct MatchSession *session);
void tradeReceive(struct MatchSession *session, int player, const unsigned char *data, size_t size);
void tradeViewFor(const struct TradeMarket *market, int player, struct TradeMarket *view);
void tradeUiReset(void);
bool tradeUiInput(struct MatchSession *session);
void tradeUiDraw(const struct MatchSession *session);
void tradeDrawPreview(const struct PlayerState *player, struct TradeTerms terms, Rectangle bounds, Color color);

#endif
