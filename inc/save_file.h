#ifndef SAVE_FILE_H
#define SAVE_FILE_H

#include <stdbool.h>
#include <stddef.h>

typedef bool (*SaveValidator)(const char *path, const void *expected);
bool saveFileReplace(const char *path, const void *data, size_t size, SaveValidator validate);

#endif
