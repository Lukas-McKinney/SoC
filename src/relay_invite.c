#include "relay_invite.h"

#include <stdio.h>
#include <string.h>

#define INVITE_PREFIX "soc://"
#define ALPHANUM "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"

bool relayInviteParse(const char *text, struct RelayInvite *invite)
{
    struct RelayInvite parsed = {0};
    unsigned int port = 0;
    if (!text || !invite || strncmp(text, INVITE_PREFIX, sizeof(INVITE_PREFIX) - 1) != 0)
    {
        return false;
    }

    const char *host = text + sizeof(INVITE_PREFIX) - 1;
    const size_t length = strspn(host, ALPHANUM ".-");
    if (!length || length >= sizeof(parsed.host) || host[length] != ':')
    {
        return false;
    }
    memcpy(parsed.host, host, length);

    const char *digits = host + length + 1;
    const size_t count = strspn(digits, "0123456789");
    if (!count || count > 5 || digits[count] != '/')
    {
        return false;
    }
    for (size_t i = 0; i < count; ++i)
    {
        port = port * 10 + (unsigned int)(digits[i] - '0');
    }
    if (!port || port > 65535)
    {
        return false;
    }
    parsed.port = (unsigned short)port;

    const char *room = digits + count + 1;
    const size_t roomLength = strspn(room, ALPHANUM "._-");
    if (!roomLength || roomLength >= sizeof(parsed.room) || room[roomLength] != '\0')
    {
        return false;
    }
    memcpy(parsed.room, room, roomLength);
    *invite = parsed;
    return true;
}

bool relayInviteFormat(char *text, size_t capacity, const char *host, unsigned short port, const char *room)
{
    struct RelayInvite parsed;
    if (!text || !capacity || !host || !room)
    {
        return false;
    }
    const int size = snprintf(text, capacity, INVITE_PREFIX "%s:%u/%s", host, (unsigned int)port, room);
    return size > 0 && (size_t)size < capacity && relayInviteParse(text, &parsed);
}
