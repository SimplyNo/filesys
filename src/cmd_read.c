#include "commands.h"
#include "fat32.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>

static OpenFile *find_open_file(const char *name, DirEntry *e)
{
    OpenFile *f;

    if (!find_in_cwd(name, e))
        return NULL;
    if (entry_is_dir(e)) {
        printf("error: '%s' is a directory\n", e->name);
        return NULL;
    }
    f = openfile_get(openfile_find(e->offset));
    if (f == NULL)
        printf("error: '%s' is not opened\n", e->name);
    return f;
}

void cmd_open(tokenlist *tokens, const char *line)
{
    DirEntry e;

    if (!expect_args(tokens, 3, "open [FILENAME] [-r|-w|-rw|-wr]"))
        return;
    if (openfile_mode_from_flag(tokens->items[2]) == 0) {
        printf("error: invalid mode '%s' (use -r, -w, -rw or -wr)\n", tokens->items[2]);
        return;
    }
    if (!find_in_cwd(tokens->items[1], &e))
        return;
    if (entry_is_dir(&e)) {
        printf("error: '%s' is a directory\n", e.name);
        return;
    }
    if (openfile_find(e.offset) >= 0) {
        printf("error: '%s' is already opened\n", e.name);
        return;
    }
    if (openfile_add(&e, tokens->items[2]) < 0) {
        printf("error: too many open files (limit is %d)\n", MAX_OPEN_FILES);
        return;
    }
    printf("opened %s\n", e.name);
}

void cmd_close(tokenlist *tokens, const char *line)
{
    DirEntry e;

    if (!expect_args(tokens, 2, "close [FILENAME]"))
        return;
    if (find_open_file(tokens->items[1], &e) == NULL)
        return;
    openfile_remove(openfile_find(e.offset));
    printf("closed %s\n", e.name);
}

void cmd_lsof(tokenlist *tokens, const char *line)
{
    if (!expect_args(tokens, 1, "lsof"))
        return;
    openfile_list();
}

void cmd_lseek(tokenlist *tokens, const char *line)
{
    DirEntry e;
    OpenFile *f;
    uint32_t offset;

    if (!expect_args(tokens, 3, "lseek [FILENAME] [OFFSET]"))
        return;
    if (!parse_u32(tokens->items[2], &offset)) {
        printf("error: '%s' is not a valid offset\n", tokens->items[2]);
        return;
    }
    if ((f = find_open_file(tokens->items[1], &e)) == NULL)
        return;
    if (offset > e.size) {
        printf("error: offset %u is larger than the file size (%u bytes); "
               "offset set to end of file\n", offset, e.size);
        offset = e.size;
    }
    f->offset = offset;
}

static bool print_file_bytes(uint32_t first_cluster, uint32_t pos, uint32_t len,
                             char *last)
{
    uint8_t *buf = malloc(fs.cluster_size);
    uint32_t cluster = cluster_at_index(first_cluster, pos / fs.cluster_size);
    uint32_t within = pos % fs.cluster_size;

    if (buf == NULL)
        return false;
    while (len > 0) {
        uint32_t chunk = fs.cluster_size - within;
        if (chunk > len)
            chunk = len;
        if (!read_cluster(cluster, buf)) {
            free(buf);
            return false;
        }
        fwrite(buf + within, 1, chunk, stdout);
        *last = (char)buf[within + chunk - 1];
        len -= chunk;
        within = 0;
        cluster = fat_get(cluster);
    }
    free(buf);
    return true;
}

void cmd_read(tokenlist *tokens, const char *line)
{
    DirEntry e;
    OpenFile *f;
    uint32_t size, available;
    bool hit_eof;
    char last = '\n';

    if (!expect_args(tokens, 3, "read [FILENAME] [SIZE]"))
        return;
    if (!parse_u32(tokens->items[2], &size)) {
        printf("error: '%s' is not a valid size\n", tokens->items[2]);
        return;
    }
    if ((f = find_open_file(tokens->items[1], &e)) == NULL)
        return;
    if (!(f->mode & MODE_READ)) {
        printf("error: '%s' is not opened for reading\n", e.name);
        return;
    }

    available = (f->offset < e.size) ? e.size - f->offset : 0;
    hit_eof = size > available;
    if (hit_eof)
        size = available;
    if (size > 0 && !print_file_bytes(e.first_cluster, f->offset, size, &last)) {
        printf("\nerror: '%s' is damaged (cluster chain ends early)\n", e.name);
        return;
    }
    if (last != '\n')
        printf("\n");
    if (hit_eof)
        printf("error: reached end of file\n");
    f->offset += size;
}

void cmd_size(tokenlist *tokens, const char *line)
{
    DirEntry e;

    if (!expect_args(tokens, 2, "size [FILENAME]"))
        return;
    if (!find_in_cwd(tokens->items[1], &e))
        return;
    if (entry_is_dir(&e)) {
        printf("error: '%s' is a directory\n", e.name);
        return;
    }
    printf("%u %s\n", e.size, e.name);
}
