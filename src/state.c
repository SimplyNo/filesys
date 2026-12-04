#include "state.h"
#include "fat32.h"

#include <stdio.h>
#include <string.h>

WorkingDir cwd;
static OpenFile open_files[MAX_OPEN_FILES];

void cwd_init(void)
{
    cwd.cluster = fs.bpb.root_cluster;
    cwd.path[0] = '\0';
    memset(open_files, 0, sizeof(open_files));
}

bool cwd_enter(const char *name, uint32_t cluster)
{
    size_t len = strlen(cwd.path);

    if (len + strlen(name) + 2 > MAX_PATH_LEN)
        return false;
    cwd.path[len] = '/';
    strcpy(cwd.path + len + 1, name);
    cwd.cluster = cluster;
    return true;
}

void cwd_leave(uint32_t parent_cluster)
{
    char *slash = strrchr(cwd.path, '/');

    if (slash != NULL)
        *slash = '\0';
    cwd.cluster = parent_cluster;
}

int openfile_mode_from_flag(const char *flag)
{
    if (strcmp(flag, "-r") == 0)
        return MODE_READ;
    if (strcmp(flag, "-w") == 0)
        return MODE_WRITE;
    if (strcmp(flag, "-rw") == 0 || strcmp(flag, "-wr") == 0)
        return MODE_READ | MODE_WRITE;
    return 0;
}

int openfile_find(long entry_offset)
{
    int i;

    for (i = 0; i < MAX_OPEN_FILES; i++)
        if (open_files[i].used && open_files[i].entry_offset == entry_offset)
            return i;
    return -1;
}

int openfile_add(const DirEntry *e, const char *flag)
{
    int i;

    for (i = 0; i < MAX_OPEN_FILES; i++) {
        OpenFile *f = &open_files[i];
        if (f->used)
            continue;
        memset(f, 0, sizeof(*f));
        f->used = true;
        strcpy(f->name, e->name);
        strcpy(f->mode_flag, flag + 1);
        f->mode = openfile_mode_from_flag(flag);
        f->offset = 0;
        f->dir_cluster = cwd.cluster;
        snprintf(f->path, sizeof(f->path), "%s%s", fs.image_name, cwd.path);
        f->entry_offset = e->offset;
        return i;
    }
    return -1;
}

OpenFile *openfile_get(int index)
{
    if (index < 0 || index >= MAX_OPEN_FILES || !open_files[index].used)
        return NULL;
    return &open_files[index];
}

void openfile_remove(int index)
{
    if (index >= 0 && index < MAX_OPEN_FILES)
        open_files[index].used = false;
}

bool openfile_any_in_dir(uint32_t dir_cluster)
{
    int i;

    for (i = 0; i < MAX_OPEN_FILES; i++)
        if (open_files[i].used && open_files[i].dir_cluster == dir_cluster)
            return true;
    return false;
}

void openfile_list(void)
{
    int i;
    bool any = false;

    for (i = 0; i < MAX_OPEN_FILES; i++) {
        OpenFile *f = &open_files[i];
        if (!f->used)
            continue;
        if (!any)
            printf("%-6s%-12s%-12s%-12s%s\n", "INDEX", "NAME", "MODE", "OFFSET", "PATH");
        any = true;
        printf("%-6d%-12s%-12s%-12u%s\n", i, f->name, f->mode_flag, f->offset, f->path);
    }
    if (!any)
        printf("no files are currently opened\n");
}
