#include "save_file.h"
#include <stdio.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <windows.h>
#else
#include <unistd.h>
#include <stdlib.h>
#endif

bool saveFileReplace(const char *path, const void *data, size_t size, SaveValidator validate)
{
    char temp[1200];
#ifdef _WIN32
    int length = snprintf(temp, sizeof(temp), "%s.tmp.%lu", path, (unsigned long)GetCurrentProcessId());
#else
    int length = snprintf(temp, sizeof(temp), "%s.tmp.XXXXXX", path);
#endif
    if (length < 0 || length >= (int)sizeof(temp))
    {
        return false;
    }
#ifdef _WIN32
    FILE *file = fopen(temp, "wbx");
#else
    int fd = mkstemp(temp);
    if (fd < 0)
    {
        return false;
    }
    FILE *file = fdopen(fd, "wb");
    if (!file)
    {
        close(fd);
        remove(temp);
        return false;
    }
#endif
    if (!file)
    {
        return false;
    }
    bool ok = fwrite(data, size, 1, file) == 1 && fflush(file) == 0;
#ifndef _WIN32
    ok = ok && fsync(fd) == 0;
#endif
    ok = fclose(file) == 0 && ok;
    ok = ok && validate(temp, data);
#ifdef _WIN32
    ok = ok && MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
#else
    ok = ok && rename(temp, path) == 0;
#endif
    if (!ok)
    {
        remove(temp);
    }
    return ok;
}
