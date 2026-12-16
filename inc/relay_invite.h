#ifndef RELAY_INVITE_H
#define RELAY_INVITE_H

#include <stdbool.h>
#include <stddef.h>

struct RelayInvite
{
    char host[128];
    unsigned short port;
    char room[32];
};

bool relayInviteParse(const char *text, struct RelayInvite *invite);
bool relayInviteFormat(char *text, size_t capacity, const char *host, unsigned short port, const char *room);

#endif
