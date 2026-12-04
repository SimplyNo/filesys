#include "commands.h"
#include "fat32.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void cmd_mkdir(tokenlist *tokens, const char *line)
{
    char raw[FAT_NAME_LEN], dot[FAT_NAME_LEN], dotdot[FAT_NAME_LEN];
    uint32_t cluster;

    if (!expect_args(tokens, 2, "mkdir [DIRNAME]"))
        return;
    if (!check_new_name(tokens->items[1], raw))
        return;

    cluster = fat_alloc_cluster(0);
    if (cluster == 0) {
        printf("error: no free space left in the image\n");
        return;
    }

    name_to_fat(".", dot);
    name_to_fat("..", dotdot);
    if (!dir_add_entry(cluster, dot, ATTR_DIRECTORY, cluster, 0, NULL) ||
        !dir_add_entry(cluster, dotdot, ATTR_DIRECTORY,
                       dir_cluster_to_entry(cwd.cluster), 0, NULL) ||
        !dir_add_entry(cwd.cluster, raw, ATTR_DIRECTORY, cluster, 0, NULL)) {
        /* undo */
        fat_free_chain(cluster);
        printf("error: could not create directory '%s'\n", tokens->items[1]);
    }
}

void cmd_creat(tokenlist *tokens, const char *line)
{
    char raw[FAT_NAME_LEN];

    if (!expect_args(tokens, 2, "creat [FILENAME]"))
        return;
    if (!check_new_name(tokens->items[1], raw))
        return;
    if (!dir_add_entry(cwd.cluster, raw, ATTR_ARCHIVE, 0, 0, NULL))
        printf("error: could not create file '%s' (image may be full)\n",
               tokens->items[1]);
}

static uint32_t copy_chain(uint32_t src_first, uint32_t count, bool *ok)
{
    uint8_t *buf = malloc(fs.cluster_size);
    uint32_t src = src_first, first = 0, last = 0, i;

    *ok = (buf != NULL);
    for (i = 0; i < count && *ok; i++) {
        uint32_t fresh = fat_alloc_cluster(last);
        if (fresh == 0 || !read_cluster(src, buf) ||
            !fs_write_bytes(cluster_offset(fresh), buf, fs.cluster_size)) {
            *ok = false;
            if (fresh != 0 && first == 0)
                fat_free_chain(fresh);
            break;
        }
        if (first == 0)
            first = fresh;
        last = fresh;
        src = fat_get(src);
    }
    if (!*ok && first != 0)
        fat_free_chain(first);
    free(buf);
    return *ok ? first : 0;
}

void cmd_cp(tokenlist *tokens, const char *line)
{
    DirEntry src, dest;
    char raw[FAT_NAME_LEN];
    uint32_t target = cwd.cluster, count, first;
    bool ok;

    if (!expect_args(tokens, 3, "cp [FILENAME] [TO]"))
        return;
    if (!find_in_cwd(tokens->items[1], &src))
        return;
    if (entry_is_dir(&src)) {
        printf("error: '%s' is a directory; cp only copies files\n", src.name);
        return;
    }

    if (dir_find(cwd.cluster, tokens->items[2], &dest)) {
        if (!entry_is_dir(&dest)) {
            printf("error: a file named '%s' already exists\n", dest.name);
            return;
        }
        target = (strcmp(dest.name, ".") == 0) ? cwd.cluster
                                               : dir_cluster_from_entry(dest.first_cluster);
        memcpy(raw, src.raw_name, FAT_NAME_LEN);
        if (dir_find(target, src.name, &dest)) {
            printf("error: '%s' already exists in that directory\n", src.name);
            return;
        }
    } else if (!check_new_name(tokens->items[2], raw)) {
        return;
    }

    count = (src.size + fs.cluster_size - 1) / fs.cluster_size;
    if (fat_count_free(count + 1) < count + 1) {
        printf("error: not enough free space in the image\n");
        return;
    }
    first = copy_chain(src.first_cluster, count, &ok);
    if (!ok || !dir_add_entry(target, raw, ATTR_ARCHIVE, first, src.size, NULL)) {
        if (ok)
            fat_free_chain(first);
        printf("error: could not copy '%s'\n", src.name);
    }
}
