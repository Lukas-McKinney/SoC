#include "netplay.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        return 2;
    }
    struct NetplayState *state = netplayCreate();
    const unsigned short port = (unsigned short)atoi(argv[2]);
    bool opened = netplayStartRelayHost(state, argv[1], port, "TLS234");
    if (!opened)
    {
        fprintf(stderr, "%s\n", netplayGetLastError(state));
    }
    netplayDestroy(state);
    return opened ? 0 : 1;
}
