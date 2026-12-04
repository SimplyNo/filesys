#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "dir.h"

#define MAX_PATH_LEN    4096
#define MAX_IMAGE_PATH  (MAX_PATH_LEN + 256)
#define MAX_OPEN_FILES  10

#define MODE_READ   0x1
#define MODE_WRITE  0x2

typedef struct {
    uint32_t cluster;
    char     path[MAX_PATH_LEN];  /* "" at root */
} WorkingDir;

typedef struct {
    bool     used;
    char     name[MAX_NAME_LEN];
    char     mode_flag[4];
    int      mode;
    uint32_t offset;
    uint32_t dir_cluster;
    char     path[MAX_IMAGE_PATH];
    long     entry_offset;
} OpenFile;

extern WorkingDir cwd;

void        cwd_init(void);
bool        cwd_enter(const char *name, uint32_t cluster);
void        cwd_leave(uint32_t parent_cluster);

int       openfile_mode_from_flag(const char *flag);
int       openfile_find(long entry_offset);
int       openfile_add(const DirEntry *e, const char *flag);
OpenFile *openfile_get(int index);
void      openfile_remove(int index);
bool      openfile_any_in_dir(uint32_t dir_cluster);
void      openfile_list(void);
