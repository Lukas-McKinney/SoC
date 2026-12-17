#include "trade_market.h"
#include "ai_controller.h"
#include "game_logic.h"
#include "game_audio.h"
#include "match_session.h"
#include "netplay.h"
#include "ui_state.h"

#include <string.h>

static bool valid_terms(struct TradeTerms terms)
{
    return terms.give < 5 && terms.receive < 5 && terms.give != terms.receive &&
           terms.giveCount && terms.giveCount <= 19 && terms.receiveCount && terms.receiveCount <= 19;
}

bool tradeMarketValid(const struct TradeMarket *market)
{
    if (market->count > TRADE_HISTORY_SIZE || market->owner >= MAX_PLAYERS ||
        market->target > TRADE_ALL || (market->active && (!market->id || !valid_terms(market->offer))))
    {
        return false;
    }
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        const struct TradeReply *reply = &market->replies[i];
        if (reply->status > TRADE_NO || (reply->status == TRADE_YES && !valid_terms(reply->terms)))
        {
            return false;
        }
    }
    for (int i = 0; i < market->count; i++)
    {
        const struct TradeRecord *record = &market->history[i];
        if (record->from >= MAX_PLAYERS || record->to > TRADE_BANK || !valid_terms(record->terms))
        {
            return false;
        }
    }
    return true;
}

enum PlayerType tradeViewer(const struct MatchSession *session)
{
    if (matchSessionIsNetplay(session))
    {
        int seat = session->localPlayer;
        if (session->market.active && session->market.owner != seat &&
            (seat < 0 || seat >= MAX_PLAYERS || !session->market.replies[seat].status))
        {
            return PLAYER_NONE;
        }
        return seat;
    }
    // Pass the device once to each invited human, then back to the proposer.
    if (session->market.active)
    {
        for (int i = 0; i < MAX_PLAYERS; i++)
        {
            if (session->market.replies[i].status == TRADE_WAITING)
            {
                return i;
            }
        }
        return session->market.owner;
    }
    return session->map.currentPlayer;
}

void tradeViewFor(const struct TradeMarket *market, int player, struct TradeMarket *view)
{
    *view = *market;
    if (player == market->owner)
    {
        return;
    }
    if (player < 0 || player >= MAX_PLAYERS || market->replies[player].status == TRADE_NONE)
    {
        view->active = 0;
        view->owner = view->target = 0;
        view->offer = (struct TradeTerms){0};
    }
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (i != player)
        {
            view->replies[i] = (struct TradeReply){0};
        }
    }
}

// The room transport uses the same native ABI as the versioned map snapshot.
enum { TRADE_REQUEST = 20, TRADE_VIEW, TRADE_REJECT };
void tradeSync(struct MatchSession *session)
{
    if (session->networkMode != MATCH_NETWORK_PRIVATE_HOST || !session->netplay)
    {
        return;
    }
    session->tradeDirty = false;
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        int peer = session->remotePeerForPlayer[i];
        if (peer >= 0)
        {
            struct TradeMarket view;
            tradeViewFor(&session->market, i, &view);
            unsigned char packet[1 + sizeof(view)] = {TRADE_VIEW};
            memcpy(packet + 1, &view, sizeof(view));
            if (!netplayQueueRoom(session->netplay, peer, packet, sizeof(packet)))
            {
                session->tradeDirty = true;
            }
        }
    }
}

static void record(struct TradeMarket *market, int from, int to, struct TradeTerms terms)
{
    memmove(market->history + 1, market->history, (TRADE_HISTORY_SIZE - 1) * sizeof(*market->history));
    market->history[0] = (struct TradeRecord){terms, from, to};
    if (market->count < TRADE_HISTORY_SIZE)
    {
        market->count++;
    }
}

void tradeRecordBank(struct MatchSession *session, const struct GameAction *action)
{
    if (session->isHost && action->type == GAME_ACTION_TRADE_MARITIME)
    {
        int rate = gameGetMaritimeTradeRate(&session->map, action->resourceA);
        record(&session->market, session->map.currentPlayer, TRADE_BANK,
               (struct TradeTerms){action->resourceA, action->resourceB, rate * action->amountA, action->amountA});
        tradeSync(session);
    }
}

void tradeCancel(struct MatchSession *session)
{
    struct TradeMarket *market = &session->market;
    if (market->active)
    {
        market->active = 0;
        market->owner = market->target = 0;
        market->offer = (struct TradeTerms){0};
        memset(market->replies, 0, sizeof(market->replies));
        tradeSync(session);
    }
}

static bool post(struct MatchSession *session, enum PlayerType actor, struct TradeCommand command)
{
    struct TradeMarket *market = &session->market;
    const struct Map *map = &session->map;
    const struct TradeTerms terms = command.terms;
    if (market->active || actor != map->currentPlayer || !gameCanEndTurn(map) ||
        gameHasFreeRoadPlacements(map) || !valid_terms(terms) || command.target > TRADE_ALL ||
        map->players[actor].resources[terms.give] < terms.giveCount || market->id == UINT32_MAX)
    {
        return false;
    }
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (i == actor || !gameIsPlayerActive(map, i) || (command.target != TRADE_ALL && command.target != i) ||
            (session->seatAuthority[i] == MATCH_SEAT_REMOTE && session->remotePeerForPlayer[i] < 0))
        {
            continue;
        }
        struct TradeReply *reply = &market->replies[i];
        reply->status = TRADE_WAITING;
        if (map->players[i].controlMode == PLAYER_CONTROL_AI)
        {
            bool yes = aiShouldAcceptPlayerTradeOffer(map, i, terms.give, terms.giveCount, terms.receive, terms.receiveCount);
            reply->status = yes ? TRADE_YES : TRADE_NO;
            reply->revision = 1;
            reply->terms = terms;
        }
        market->active = 1;
    }
    if (!market->active)
    {
        return false;
    }
    market->id++;
    market->owner = actor;
    market->target = command.target;
    market->offer = terms;
    session->placementUndoAvailable = false;
    return true;
}

bool tradeApply(struct MatchSession *session, enum PlayerType actor, struct TradeCommand command)
{
    struct TradeMarket *market = &session->market;
    struct Map *map = &session->map;
    if (!session->isHost || !session->matchStarted || session->pendingTradeOfferActive ||
        !gameIsPlayerActive(map, actor) || map->players[actor].controlMode != PLAYER_CONTROL_HUMAN ||
        market->id != command.id || gameHasWinner(map))
    {
        return false;
    }
    if (command.operation == TRADE_WISH)
    {
        market->wishes[actor] = command.target & 31;
        session->room.checkpointHash = 0;
    }
    else if (command.operation == TRADE_POST)
    {
        if (!post(session, actor, command))
        {
            return false;
        }
    }
    else if (!market->active || market->owner != map->currentPlayer)
    {
        return false;
    }
    else if (command.operation == TRADE_CANCEL && actor == market->owner)
    {
        tradeCancel(session);
        return true;
    }
    else if (command.operation == TRADE_SELECT && actor == market->owner && command.target < MAX_PLAYERS)
    {
        const struct TradeReply *reply = &market->replies[command.target];
        const struct TradeTerms terms = reply->terms;
        if (reply->status != TRADE_YES || reply->revision != command.revision ||
            (session->seatAuthority[command.target] == MATCH_SEAT_REMOTE &&
             session->remotePeerForPlayer[command.target] < 0) ||
            !gameTryTradeWithPlayer(map, command.target, terms.give, terms.giveCount, terms.receive, terms.receiveCount))
        {
            return false;
        }
        record(market, actor, command.target, terms);
        gameAudioTrade();
        matchSessionRefreshStateHash(session);
        tradeCancel(session);
        matchSessionBroadcastState(session);
        return true;
    }
    else if (command.operation == TRADE_REPLY || command.operation == TRADE_DECLINE)
    {
        struct TradeReply *reply = &market->replies[actor];
        const struct TradeTerms terms = command.terms;
        if (actor == market->owner || !reply->status || command.revision != reply->revision ||
            reply->revision == UINT32_MAX || (command.operation == TRADE_REPLY &&
            (!valid_terms(terms) || map->players[actor].resources[terms.receive] < terms.receiveCount)))
        {
            return false;
        }
        reply->status = command.operation == TRADE_REPLY ? TRADE_YES : TRADE_NO;
        reply->terms = reply->status == TRADE_YES ? terms : (struct TradeTerms){0};
        reply->revision++;
    }
    else
    {
        return false;
    }
    tradeSync(session);
    return true;
}

bool tradeSubmit(struct MatchSession *session, struct TradeCommand command)
{
    if (session->room.watching || !session->ready || session->awaitingAuthoritativeUpdate)
    {
        return false;
    }
    command.id = session->market.id;
    if (session->isHost)
    {
        return tradeApply(session, tradeViewer(session), command);
    }
    unsigned char packet[1 + sizeof(command)] = {TRADE_REQUEST};
    memcpy(packet + 1, &command, sizeof(command));
    return netplayQueueRoom(session->netplay, 0, packet, sizeof(packet));
}

void tradeReceive(struct MatchSession *session, int player, const unsigned char *data, size_t size)
{
    if (!session->matchStarted || session->room.watching || !size)
    {
        return;
    }
    if (session->isHost && player != PLAYER_NONE && data[0] == TRADE_REQUEST && size == 1 + sizeof(struct TradeCommand))
    {
        struct TradeCommand command;
        memcpy(&command, data + 1, sizeof(command));
        if (!tradeApply(session, player, command))
        {
            const unsigned char rejected = TRADE_REJECT;
            netplayQueueRoom(session->netplay, session->remotePeerForPlayer[player], &rejected, 1);
            tradeSync(session);
        }
    }
    else if (!session->isHost && data[0] == TRADE_REJECT && size == 1)
    {
        uiShowCenteredWarning("Offer changed or unavailable. Check the latest terms.");
    }
    else if (!session->isHost && data[0] == TRADE_VIEW && size == 1 + sizeof(struct TradeMarket))
    {
        struct TradeMarket view;
        memcpy(&view, data + 1, sizeof(view));
        if (tradeMarketValid(&view))
        {
            // A joining client also receives history. Only cue completion of a live offer.
            const struct TradeMarket *old = &session->market;
            if (old->active && !view.active && old->id == view.id && view.count &&
                (view.count != old->count || memcmp(view.history, old->history, sizeof(view.history)) != 0))
            {
                gameAudioTrade();
            }
            session->market = view;
        }
    }
}
