#include "trade_market.h"
#include "game_logic.h"
#include "localization.h"
#include "match_session.h"
#include "renderer_ui.h"
#include "ui_state.h"

#include <stdio.h>
#include <string.h>

static const Color ink = {54, 39, 29, 255};
static const Color rust = {154, 68, 42, 255};
static const Color teal = {34, 101, 90, 255};
static const Color paper = {248, 240, 223, 255};

struct TradePanel
{
    Rectangle panel;
    bool input;
};

static Rectangle box(struct TradePanel ui, int x, int y, int w, int h)
{
    return (Rectangle){ui.panel.x + x, ui.panel.y + y, w, h};
}

static void label(struct TradePanel ui, int x, int y, const char *text, int size)
{
    if (!ui.input)
    {
        DrawUiText(text, ui.panel.x + x, ui.panel.y + y, size, ink);
    }
}

static bool button(struct TradePanel ui, Rectangle r, const char *text, bool selected, bool enabled)
{
    bool hover = enabled && CheckCollisionPointRec(GetMousePosition(), r);
    if (ui.input)
    {
        return hover;
    }
    Color fill = selected ? teal : Fade(ink, enabled ? 0.1f : 0.04f);
    if (hover)
    {
        fill = selected ? ColorBrightness(teal, 0.12f) : Fade(rust, 0.24f);
    }
    DrawRectangleRounded(r, 0.18f, 6, fill);
    int font = 17;
    while (font > 11 && MeasureUiText(text, font) > r.width - 10)
    {
        font--;
    }
    DrawUiText(text, r.x + (r.width - MeasureUiText(text, font)) / 2, r.y + (r.height - font) / 2,
               font, !enabled ? Fade(ink, 0.45f) : selected ? RAYWHITE : ink);
    return false;
}

static struct TradeTerms reverse_terms(struct TradeTerms t)
{
    return (struct TradeTerms){t.receive, t.give, t.receiveCount, t.giveCount};
}

static const char *summary(struct TradeTerms t)
{
    return TextFormat("%d %s for %d %s", t.giveCount, locResourceName(t.give),
                      t.receiveCount, locResourceName(t.receive));
}

void tradeDrawPreview(const struct PlayerState *player, struct TradeTerms terms, Rectangle bounds, Color color)
{
    int hand[5];
    memcpy(hand, player->resources, sizeof(hand));
    hand[terms.give] -= terms.giveCount;
    hand[terms.receive] += terms.receiveCount;
    const char *line = TextFormat("After    %s %d    %s %d    %s %d    %s %d    %s %d",
        locResourceShort(0), hand[0], locResourceShort(1), hand[1], locResourceShort(2), hand[2],
        locResourceShort(3), hand[3], locResourceShort(4), hand[4]);
    int font = 17;
    while (font > 11 && MeasureUiText(line, font) > bounds.width)
    {
        font--;
    }
    DrawUiText(line, bounds.x + (bounds.width - MeasureUiText(line, font)) / 2,
               bounds.y + (bounds.height - font) / 2, font, hand[terms.give] < 0 ? rust : color);
}

static void history(struct TradePanel ui, const struct TradeMarket *market, int top, int rows)
{
    label(ui, 22, top, "Completed trades", 19);
    if (!market->count)
    {
        label(ui, 22, top + 28, "No exchanges yet", 16);
    }
    for (int i = 0; i < market->count && i < rows; i++)
    {
        const struct TradeRecord *item = &market->history[i];
        const char *to = item->to == TRADE_BANK ? "Bank" : locPlayerName(item->to);
        label(ui, 22, top + 28 + 22 * i, TextFormat("%s with %s    %s", locPlayerName(item->from), to,
              summary(item->terms)), 16);
    }
}

static struct TradeTerms counter;
static uint32_t lastId, lastRevision;
static int lastViewer = -1;
static bool showHistory;
static uint32_t displayedRevision[MAX_PLAYERS];

void tradeUiReset(void)
{
    lastViewer = -1;
    showHistory = false;
    memset(displayedRevision, 0, sizeof(displayedRevision));
}

static void choose_reply(struct TradePanel ui, struct MatchSession *session)
{
    const struct TradeMarket *market = &session->market;
    label(ui, 22, 18, TextFormat("Offer #%u", market->id), 26);
    label(ui, 22, 58, TextFormat("You offered %s", summary(market->offer)), 18);
    label(ui, 22, 94, "Choose one response to finish the exchange.", 17);
    int y = 134;
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        const struct TradeReply *reply = &market->replies[i];
        if (!ui.input)
        {
            displayedRevision[i] = reply->revision;
        }
        if (!reply->status)
        {
            continue;
        }
        const struct TradeTerms t = reply->terms;
        const bool yes = reply->status == TRADE_YES;
        const bool enough = yes && session->map.players[market->owner].resources[t.give] >= t.giveCount;
        const char *description = yes ? summary(t) : reply->status == TRADE_WAITING ? "Waiting" : "Declined";
        label(ui, 22, y, TextFormat("%s    %s", locPlayerName(i), description), 17);
        if (yes && !ui.input)
        {
            tradeDrawPreview(&session->map.players[market->owner], t, box(ui, 16, y + 23, 338, 27), ink);
        }
        if (button(ui, box(ui, 368, y, 112, 42), "Choose", enough, enough))
        {
            if (!tradeSubmit(session, (struct TradeCommand){.operation = TRADE_SELECT, .target = i,
                             .revision = displayedRevision[i]}))
            {
                uiShowCenteredWarning("Trade no longer available.");
            }
            return;
        }
        y += 74;
    }
    history(ui, market, 364, 6);
    if (button(ui, box(ui, 22, 556, 458, 38), "Cancel offer", false, true))
    {
        tradeSubmit(session, (struct TradeCommand){.operation = TRADE_CANCEL});
    }
}

static void edit_terms(struct TradePanel ui, struct MatchSession *session, int viewer, bool answering)
{
    const struct TradeMarket *market = &session->market;
    const struct PlayerState *player = &session->map.players[viewer];
    const struct TradeReply *reply = &market->replies[viewer];

    if (!answering)
    {
        lastId = 0;
    }
    if (answering && (lastId != market->id || lastViewer != viewer || lastRevision != reply->revision))
    {
        lastId = market->id;
        lastViewer = viewer;
        lastRevision = reply->revision;
        counter = reverse_terms(reply->status == TRADE_YES ? reply->terms : market->offer);
        showHistory = false;
    }
    struct TradeTerms t = answering ? counter : (struct TradeTerms){
        gPlayerTradeGiveResource, gPlayerTradeReceiveResource, gPlayerTradeGiveAmount, gPlayerTradeReceiveAmount};
    label(ui, 22, 16, answering ? TextFormat("%s's offer #%u", locPlayerName(market->owner), market->id) : loc("Player Trade"), 25);
    if (!answering)
    {
        if (button(ui, box(ui, 324, 12, 108, 34), showHistory ? "Offer" : "History", false, true))
        {
            showHistory = !showHistory;
            return;
        }
        if (button(ui, box(ui, 444, 12, 36, 34), "X", false, true) ||
            (ui.input && !CheckCollisionPointRec(GetMousePosition(), ui.panel)))
        {
            uiSetPlayerTradeMenuOpen(false);
            showHistory = false;
            return;
        }
        if (showHistory)
        {
            history(ui, market, 70, TRADE_HISTORY_SIZE);
            label(ui, 22, 318, "Resource wish lists", 19);
            int y = 354;
            for (int i = 0; i < MAX_PLAYERS; i++)
            {
                if (!gameIsPlayerActive(&session->map, i))
                {
                    continue;
                }
                label(ui, 22, y, locPlayerName(i), 17);
                char line[128] = {0};
                for (int r = 0; r < 5; r++)
                {
                    if (market->wishes[i] & (1 << r))
                    {
                        snprintf(line + strlen(line), sizeof(line) - strlen(line), "%s  ", locResourceName(r));
                    }
                }
                label(ui, 110, y, line[0] ? line : "-", 16);
                y += 42;
            }
            return;
        }
        if (button(ui, box(ui, 22, 60, 110, 36), "Everyone", gPlayerTradeTarget == PLAYER_NONE, true))
        {
            gPlayerTradeTarget = PLAYER_NONE;
        }
        int slot = 1;
        for (int i = 0; i < MAX_PLAYERS; i++)
        {
            if (i != viewer && gameIsPlayerActive(&session->map, i))
            {
                if (button(ui, box(ui, 22 + slot * 116, 60, 110, 36), locPlayerName(i), gPlayerTradeTarget == i, true))
                {
                    gPlayerTradeTarget = i;
                }
                slot++;
            }
        }
    }
    else
    {
        label(ui, 22, 55, TextFormat("You give %s", summary(reverse_terms(market->offer))), 18);
        label(ui, 22, 82, reply->status == TRADE_WAITING ? "Accept as offered or change the terms below." :
              "Response sent. You can revise it until the offer closes.", 16);
    }
    label(ui, 22, 114, "You give", 18);
    label(ui, 258, 114, "You receive", 18);
    for (int i = 0; i < 5; i++)
    {
        const char *give = TextFormat("%s   (%d)", locResourceName(i), player->resources[i]);
        if (button(ui, box(ui, 22, 140 + 34*i, 222, 30), give, i == t.give, player->resources[i] > 0))
        {
            if (t.receive == i)
            {
                t.receive = t.give;
            }
            t.give = i;
        }
        if (button(ui, box(ui, 258, 140 + 34*i, 222, 30), locResourceName(i), i == t.receive, i != t.give))
        {
            t.receive = i;
        }
    }
    for (int i = 0; i < 2; i++)
    {
        int x = 22 + i * 236;
        uint8_t *count = i ? &t.receiveCount : &t.giveCount;
        if (button(ui, box(ui, x, 318, 56, 32), "-", false, *count > 1))
        {
            (*count)--;
        }
        label(ui, x + 98, 324, TextFormat("%d", *count), 18);
        if (button(ui, box(ui, x + 166, 318, 56, 32), "+", false, *count < (i ? 19 : player->resources[t.give])))
        {
            (*count)++;
        }
    }
    for (int i = 0; i < 3; i++)
    {
        if (button(ui, box(ui, 22 + i * 104, 364, 94, 31), i == 0 ? "1 : 1" : i == 1 ? "2 : 1" : "1 : 2", false, true))
        {
            t.giveCount = i == 1 ? 2 : 1;
            t.receiveCount = i == 2 ? 2 : 1;
        }
    }
    if (answering && button(ui, box(ui, 336, 364, 144, 31), "Original offer", false, true))
    {
        t = reverse_terms(market->offer);
    }
    if (!answering)
    {
        label(ui, 22, 408, "My wish list (visible to players)", 16);
        for (int r = 0; r < 5; r++)
        {
            if (button(ui, box(ui, 22 + 92*r, 432, 88, 30), locResourceName(r), market->wishes[viewer] & (1 << r), true))
            {
                tradeSubmit(session, (struct TradeCommand){.operation = TRADE_WISH, .target = market->wishes[viewer] ^ (1 << r)});
            }
        }
    }
    if (!ui.input)
    {
        tradeDrawPreview(player, t, box(ui, 22, 475, 458, 30), ink);
    }
    const bool enough = player->resources[t.give] >= t.giveCount && t.give != t.receive;
    label(ui, 22, 514, enough ? TextFormat("Give %s", summary(t)) : "You need more cards to make this offer.", 17);
    if (answering && button(ui, box(ui, 22, 556, 120, 38), "Decline", false, true))
    {
        tradeSubmit(session, (struct TradeCommand){.operation = TRADE_DECLINE, .revision = reply->revision});
        return;
    }
    const struct TradeTerms response = reverse_terms(t);
    const char *send = !answering ? "Send offer" : !memcmp(&response, &market->offer, sizeof(response)) ? "Accept" : "Counteroffer";
    if (button(ui, box(ui, answering ? 154 : 22, 556, answering ? 326 : 458, 38), send, enough, enough))
    {
        struct TradeCommand command = {.operation = answering ? TRADE_REPLY : TRADE_POST,
            .target = gPlayerTradeTarget == PLAYER_NONE ? TRADE_ALL : gPlayerTradeTarget,
            .terms = answering ? response : t, .revision = reply->revision};
        if (tradeSubmit(session, command))
        {
            uiSetPlayerTradeMenuOpen(false);
        }
        else
        {
            uiShowCenteredWarning("No eligible trading partner.");
        }
        return;
    }
    if (ui.input && answering)
    {
        counter = t;
    }
    else if (ui.input)
    {
        gPlayerTradeGiveResource = t.give;
        gPlayerTradeReceiveResource = t.receive;
        gPlayerTradeGiveAmount = t.giveCount;
        gPlayerTradeReceiveAmount = t.receiveCount;
    }
}

static void trade_panel(struct MatchSession *session, bool input)
{
    const int viewer = tradeViewer(session);
    if (viewer < 0 || viewer >= MAX_PLAYERS || session->room.watching)
    {
        return;
    }
    struct TradePanel ui = {GetPlayerTradeModalBounds(), input};
    if (!input)
    {
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, session->market.active ? 1 : 0.45f));
        DrawRectangleRounded(ui.panel, 0.05f, 8, paper);
        DrawRectangleRoundedLinesEx(ui.panel, 0.05f, 8, 2, rust);
    }
    if (session->market.active && session->market.owner == viewer)
    {
        choose_reply(ui, session);
    }
    else
    {
        edit_terms(ui, session, viewer, session->market.active);
    }
}

bool tradeUiInput(struct MatchSession *session)
{
    if (!IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        return false;
    }
    trade_panel(session, true);
    return true;
}

void tradeUiDraw(const struct MatchSession *session)
{
    if (session && session == matchSessionGetActive())
    {
        trade_panel(matchSessionGetActiveMutable(), false);
        if (session->market.active && uiHasCenteredWarning())
        {
            const Rectangle panel = GetPlayerTradeModalBounds();
            DrawUiText(uiGetCenteredWarningText(), panel.x + 12, panel.y + panel.height + 5, 16, RAYWHITE);
        }
    }
}
