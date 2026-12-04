#include "commands.h"
#include "fat32.h"
#include "lexer.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const char *name;
    command_fn  handler;
} Command;

static const Command COMMANDS[] = {
    { "info",  cmd_info  },
    { "cd",    cmd_cd    },
    { "ls",    cmd_ls    },
    { "mkdir", cmd_mkdir },
    { "creat", cmd_creat },
    { "cp",    cmd_cp    },
    { "open",  cmd_open  },
    { "close", cmd_close },
    { "lsof",  cmd_lsof  },
    { "size",  cmd_size  },
    { "lseek", cmd_lseek },
    { "read",  cmd_read  },
    { "write", cmd_write },
    { "rename", cmd_rename },
    { "mv",    cmd_mv    },
    { "rm",    cmd_rm    },
    { "rmdir", cmd_rmdir },
    { "dump",  cmd_dump  },
};

#define NUM_COMMANDS (sizeof(COMMANDS) / sizeof(COMMANDS[0]))

static void print_prompt(void)
{
    printf("%s%s/>", fs.image_name, cwd.path);
    fflush(stdout);
}

/* false = exit */
static bool run_command(tokenlist *tokens, const char *line)
{
    const char *name = tokens->items[0];
    size_t i;

    if (strcmp(name, "exit") == 0) {
        if (tokens->size == 1)
            return false;
        printf("error: wrong number of arguments. Usage: exit\n");
        return true;
    }
    for (i = 0; i < NUM_COMMANDS; i++) {
        if (strcmp(name, COMMANDS[i].name) == 0) {
            COMMANDS[i].handler(tokens, line);
            return true;
        }
    }
    printf("error: unknown command '%s'\n", name);
    return true;
}

int main(int argc, char *argv[])
{
    bool running = true;

    if (argc != 2) {
        printf("Usage: %s [FAT32 IMAGE]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (!fs_mount(argv[1]))
        return EXIT_FAILURE;
    cwd_init();

    while (running) {
        char *line;
        tokenlist *tokens;

        print_prompt();
        line = get_input();
        if (line[0] == '\0' && feof(stdin)) {
            /* ctrl-d */
            printf("\n");
            free(line);
            break;
        }
        tokens = get_tokens(line);
        if (tokens->size > 0)
            running = run_command(tokens, line);
        free_tokens(tokens);
        free(line);
    }

    fs_unmount();
    return EXIT_SUCCESS;
}
