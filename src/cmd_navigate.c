#include "commands.h"
#include "fat32.h"
#include "state.h"

#include <stdio.h>
#include <string.h>

void cmd_cd(tokenlist *tokens, const char *line)
{
    const char *name;
    DirEntry e;

    if (!expect_args(tokens, 2, "cd [DIRNAME]"))
        return;
    name = tokens->items[1];

    /* root has no . or .. */
    if (cwd.cluster == fs.bpb.root_cluster &&
        (strcmp(name, ".") == 0 || strcmp(name, "..") == 0))
        return;

    if (!find_in_cwd(name, &e))
        return;
    if (!entry_is_dir(&e)) {
        printf("error: '%s' is not a directory\n", e.name);
        return;
    }

    if (strcmp(e.name, ".") == 0)
        return;
    if (strcmp(e.name, "..") == 0) {
        cwd_leave(dir_cluster_from_entry(e.first_cluster));
        return;
    }
    if (!cwd_enter(e.name, dir_cluster_from_entry(e.first_cluster)))
        printf("error: path is too long\n");
}

#define COLOR_DIR    "\x1b[34m"
#define COLOR_RESET  "\x1b[0m"

static bool print_entry(const DirEntry *e, void *ctx)
{
    int *printed = ctx;

    if (*printed > 0)
        printf("  ");
    if (entry_is_dir(e))
        printf(COLOR_DIR "%s" COLOR_RESET, e->name);
    else
        printf("%s", e->name);
    (*printed)++;
    return true;
}

void cmd_ls(tokenlist *tokens, const char *line)
{
    int printed = 0;

    if (!expect_args(tokens, 1, "ls"))
        return;
    dir_iterate(cwd.cluster, print_entry, &printed);
    if (printed > 0)
        printf("\n");
}
