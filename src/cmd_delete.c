#include "commands.h"
#include "fat32.h"
#include "state.h"

#include <stdio.h>
#include <string.h>

void cmd_rm(tokenlist *tokens, const char *line)
{
    DirEntry e;

    if (tokens->size == 3 && strcmp(tokens->items[1], "-r") == 0) {
        cmd_rm_recursive(tokens, line);
        return;
    }
    if (!expect_args(tokens, 2, "rm [FILENAME]  or  rm -r [DIRNAME]"))
        return;
    if (!find_in_cwd(tokens->items[1], &e))
        return;
    if (entry_is_dir(&e)) {
        printf("error: '%s' is a directory (use rmdir)\n", e.name);
        return;
    }
    if (openfile_find(e.offset) >= 0) {
        printf("error: '%s' is opened; close it first\n", e.name);
        return;
    }
    fat_free_chain(e.first_cluster);
    if (!dir_remove_entry(&e))
        printf("error: could not remove '%s'\n", e.name);
}

void cmd_rmdir(tokenlist *tokens, const char *line)
{
    DirEntry e;
    uint32_t cluster;

    if (!expect_args(tokens, 2, "rmdir [DIRNAME]"))
        return;
    if (!find_in_cwd(tokens->items[1], &e))
        return;
    if (!entry_is_dir(&e)) {
        printf("error: '%s' is not a directory\n", e.name);
        return;
    }
    if (entry_is_dot(&e)) {
        printf("error: cannot remove '%s'\n", e.name);
        return;
    }
    cluster = dir_cluster_from_entry(e.first_cluster);
    if (openfile_any_in_dir(cluster)) {
        printf("error: a file in '%s' is opened\n", e.name);
        return;
    }
    if (!dir_is_empty(cluster)) {
        printf("error: '%s' is not empty\n", e.name);
        return;
    }
    fat_free_chain(cluster);
    if (!dir_remove_entry(&e))
        printf("error: could not remove '%s'\n", e.name);
}
