#include "commands.h"
#include "fat32.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>

#define DUMP_WIDTH   16
#define MAX_DEPTH    256

static void dump_line(const uint8_t *bytes, uint32_t count)
{
    uint32_t i;

    for (i = 0; i < DUMP_WIDTH; i++) {
        if (i < count)
            printf("%02x ", bytes[i]);
        else
            printf("   ");
    }
    printf("  ");
    for (i = 0; i < count; i++)
        putchar(bytes[i] >= 0x20 && bytes[i] < 0x7F ? bytes[i] : '.');
    printf("\n");
}

void cmd_dump(tokenlist *tokens, const char *line)
{
    DirEntry e;
    uint8_t *buf, row[DUMP_WIDTH];
    uint32_t cluster, remaining, in_row = 0;

    if (!expect_args(tokens, 2, "dump [FILENAME]"))
        return;
    if (!find_in_cwd(tokens->items[1], &e))
        return;
    if (entry_is_dir(&e)) {
        printf("error: '%s' is a directory\n", e.name);
        return;
    }
    if ((buf = malloc(fs.cluster_size)) == NULL)
        return;

    cluster = e.first_cluster;
    remaining = e.size;
    while (remaining > 0 && read_cluster(cluster, buf)) {
        uint32_t chunk = remaining < fs.cluster_size ? remaining : fs.cluster_size;
        uint32_t i;
        for (i = 0; i < chunk; i++) {
            row[in_row++] = buf[i];
            if (in_row == DUMP_WIDTH) {
                dump_line(row, in_row);
                in_row = 0;
            }
        }
        remaining -= chunk;
        cluster = fat_get(cluster);
    }
    if (in_row > 0)
        dump_line(row, in_row);
    if (remaining > 0)
        printf("error: '%s' is damaged (cluster chain ends early)\n", e.name);
    free(buf);
}

typedef struct {
    int  depth;
    bool found;
} TreeCtx;

static bool has_open_visitor(const DirEntry *e, void *ctx);

static bool tree_has_open_file(uint32_t dir_cluster, int depth)
{
    TreeCtx t = { depth, false };

    if (openfile_any_in_dir(dir_cluster) || depth > MAX_DEPTH)
        return true;
    dir_iterate(dir_cluster, has_open_visitor, &t);
    return t.found;
}

static bool has_open_visitor(const DirEntry *e, void *ctx)
{
    TreeCtx *t = ctx;

    if (entry_is_dir(e) && !entry_is_dot(e) &&
        tree_has_open_file(dir_cluster_from_entry(e->first_cluster), t->depth + 1)) {
        t->found = true;
        return false;
    }
    return true;
}

static bool free_visitor(const DirEntry *e, void *ctx);

static void free_tree(uint32_t dir_cluster, int depth)
{
    TreeCtx t = { depth, false };

    if (depth <= MAX_DEPTH)
        dir_iterate(dir_cluster, free_visitor, &t);
    fat_free_chain(dir_cluster);
}

static bool free_visitor(const DirEntry *e, void *ctx)
{
    TreeCtx *t = ctx;

    if (entry_is_dot(e))
        return true;
    if (entry_is_dir(e))
        free_tree(dir_cluster_from_entry(e->first_cluster), t->depth + 1);
    else
        fat_free_chain(e->first_cluster);
    return true;
}

void cmd_rm_recursive(tokenlist *tokens, const char *line)
{
    DirEntry e;
    uint32_t cluster;

    if (!find_in_cwd(tokens->items[2], &e))
        return;
    if (entry_is_dot(&e)) {
        printf("error: cannot remove '%s'\n", e.name);
        return;
    }
    if (!entry_is_dir(&e)) {
        if (openfile_find(e.offset) >= 0) {
            printf("error: '%s' is opened; close it first\n", e.name);
            return;
        }
        fat_free_chain(e.first_cluster);
        dir_remove_entry(&e);
        return;
    }
    cluster = dir_cluster_from_entry(e.first_cluster);
    if (tree_has_open_file(cluster, 0)) {
        printf("error: a file inside '%s' is opened; close it first\n", e.name);
        return;
    }
    free_tree(cluster, 0);
    if (!dir_remove_entry(&e))
        printf("error: could not remove '%s'\n", e.name);
}
