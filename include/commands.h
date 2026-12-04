#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "lexer.h"
#include "dir.h"

typedef void (*command_fn)(tokenlist *tokens, const char *line);

/* part 1 */
void cmd_info(tokenlist *tokens, const char *line);

/* part 2 */
void cmd_cd(tokenlist *tokens, const char *line);
void cmd_ls(tokenlist *tokens, const char *line);

/* part 3 */
void cmd_mkdir(tokenlist *tokens, const char *line);
void cmd_creat(tokenlist *tokens, const char *line);
void cmd_cp(tokenlist *tokens, const char *line);

/* part 4 */
void cmd_open(tokenlist *tokens, const char *line);
void cmd_close(tokenlist *tokens, const char *line);
void cmd_lsof(tokenlist *tokens, const char *line);
void cmd_size(tokenlist *tokens, const char *line);
void cmd_lseek(tokenlist *tokens, const char *line);
void cmd_read(tokenlist *tokens, const char *line);

/* part 5 */
void cmd_write(tokenlist *tokens, const char *line);
void cmd_rename(tokenlist *tokens, const char *line);
void cmd_mv(tokenlist *tokens, const char *line);

/* part 6 */
void cmd_rm(tokenlist *tokens, const char *line);
void cmd_rmdir(tokenlist *tokens, const char *line);

/* extra credit */
void cmd_dump(tokenlist *tokens, const char *line);
void cmd_rm_recursive(tokenlist *tokens, const char *line);

/* helpers */
bool expect_args(const tokenlist *tokens, size_t count, const char *usage);
bool parse_u32(const char *text, uint32_t *out);
bool find_in_cwd(const char *name, DirEntry *out);
bool check_new_name(const char *name, char raw[FAT_NAME_LEN]);
uint32_t cluster_at_index(uint32_t first_cluster, uint32_t index);
