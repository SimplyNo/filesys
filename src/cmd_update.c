#include "commands.h"
#include "fat32.h"
#include "state.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool extract_quoted(tokenlist *tokens, const char *line,
                           const char **start, size_t *len)
{
    const char *open, *close, *end;

    if (tokens->size < 3 || tokens->items[2][0] != '"')
        return false;
    open = strchr(line, '"');
    end = line + strlen(line);
    while (end > line && (end[-1] == ' ' || end[-1] == '\t'))
        end--;
    close = end - 1;
    if (open == NULL || close <= open || *close != '"')
        return false;
    *start = open + 1;
    *len = (size_t)(close - open - 1);
    return true;
}

static bool ensure_clusters(DirEntry *e, uint32_t needed)
{
    uint32_t have = fat_chain_length(e->first_cluster);
    uint32_t last, extra;

    if (have >= needed)
        return true;
    extra = needed - have;
    if (fat_count_free(extra) < extra)
        return false;

    last = have > 0 ? cluster_at_index(e->first_cluster, have - 1) : 0;
    while (have < needed) {
        uint32_t fresh = fat_alloc_cluster(last);
        if (fresh == 0)
            return false;
        if (have == 0)
            e->first_cluster = fresh;
        last = fresh;
        have++;
    }
    return true;
}

static bool write_file_bytes(uint32_t first_cluster, uint32_t pos,
                             const char *data, uint32_t len)
{
    uint32_t cluster = cluster_at_index(first_cluster, pos / fs.cluster_size);
    uint32_t within = pos % fs.cluster_size;

    while (len > 0) {
        uint32_t chunk = fs.cluster_size - within;
        if (chunk > len)
            chunk = len;
        if (!cluster_is_valid(cluster) ||
            !fs_write_bytes(cluster_offset(cluster) + within, data, chunk))
            return false;
        data += chunk;
        len -= chunk;
        within = 0;
        cluster = fat_get(cluster);
    }
    return true;
}

void cmd_write(tokenlist *tokens, const char *line)
{
    DirEntry e;
    OpenFile *f;
    const char *data;
    size_t len;
    uint64_t end;
    int index;

    if (tokens->size < 3) {
        printf("error: wrong number of arguments. Usage: write [FILENAME] \"[STRING]\"\n");
        return;
    }
    if (!extract_quoted(tokens, line, &data, &len)) {
        printf("error: STRING must be enclosed in double quotes\n");
        return;
    }
    if (!find_in_cwd(tokens->items[1], &e))
        return;
    if (entry_is_dir(&e)) {
        printf("error: '%s' is a directory\n", e.name);
        return;
    }
    index = openfile_find(e.offset);
    if ((f = openfile_get(index)) == NULL) {
        printf("error: '%s' is not opened\n", e.name);
        return;
    }
    if (!(f->mode & MODE_WRITE)) {
        printf("error: '%s' is not opened for writing\n", e.name);
        return;
    }

    end = (uint64_t)f->offset + len;
    if (end > 0xFFFFFFFFu) {
        printf("error: write would exceed the 4 GB FAT32 file size limit\n");
        return;
    }
    if (len == 0)
        return;

    if (end > e.size) {
        uint32_t needed = (uint32_t)((end + fs.cluster_size - 1) / fs.cluster_size);
        if (!ensure_clusters(&e, needed)) {
            printf("error: not enough free space in the image\n");
            return;
        }
        e.size = (uint32_t)end;
    }
    if (!write_file_bytes(e.first_cluster, f->offset, data, (uint32_t)len) ||
        !dir_update_entry(&e)) {
        printf("error: failed to write to '%s'\n", e.name);
        return;
    }
    f->offset = (uint32_t)end;
}

static bool is_busy(const DirEntry *e)
{
    if (entry_is_dir(e))
        return openfile_any_in_dir(dir_cluster_from_entry(e->first_cluster));
    return openfile_find(e->offset) >= 0;
}

static void move_into(const DirEntry *src, const DirEntry *dest_entry)
{
    uint32_t target = dir_cluster_from_entry(dest_entry->first_cluster);
    DirEntry clash;

    if (strcmp(dest_entry->name, ".") == 0)
        target = cwd.cluster;
    if (src->offset == dest_entry->offset) {
        printf("error: cannot move '%s' into itself\n", src->name);
        return;
    }
    if (target == cwd.cluster)
        return;
    if (dir_find(target, src->name, &clash)) {
        printf("error: '%s' already exists in '%s'\n", src->name, dest_entry->name);
        return;
    }
    if (!dir_move_entry(src, target)) {
        printf("error: could not move '%s' (image may be full)\n", src->name);
        return;
    }
    if (entry_is_dir(src))
        dir_set_parent(dir_cluster_from_entry(src->first_cluster), target);
}

void cmd_mv(tokenlist *tokens, const char *line)
{
    DirEntry src, dest;
    char raw[FAT_NAME_LEN];

    if (!expect_args(tokens, 3, "mv [FILENAME/DIRNAME] [NEW_FILENAME/DIRECTORY]"))
        return;
    if (!find_in_cwd(tokens->items[1], &src))
        return;
    if (entry_is_dot(&src)) {
        printf("error: cannot move '%s'\n", src.name);
        return;
    }
    if (is_busy(&src)) {
        printf("error: '%s' %s; close it first\n", src.name,
               entry_is_dir(&src) ? "contains opened files" : "is opened");
        return;
    }

    if (dir_find(cwd.cluster, tokens->items[2], &dest)) {
        if (!entry_is_dir(&dest)) {
            printf("error: '%s' is a file, not a directory\n", dest.name);
            return;
        }
        move_into(&src, &dest);
        return;
    }

    if (!check_new_name(tokens->items[2], raw))
        return;
    if (!dir_rename_entry(&src, raw))
        printf("error: could not rename '%s'\n", src.name);
}

void cmd_rename(tokenlist *tokens, const char *line)
{
    DirEntry src;
    char raw[FAT_NAME_LEN];

    if (!expect_args(tokens, 3, "rename [FILENAME] [NEW_FILENAME]"))
        return;
    if (!find_in_cwd(tokens->items[1], &src))
        return;
    if (entry_is_dot(&src)) {
        printf("error: cannot rename '%s'\n", src.name);
        return;
    }
    if (is_busy(&src)) {
        printf("error: '%s' %s; close it first\n", src.name,
               entry_is_dir(&src) ? "contains opened files" : "is opened");
        return;
    }
    if (!check_new_name(tokens->items[2], raw))
        return;
    if (!dir_rename_entry(&src, raw))
        printf("error: could not rename '%s'\n", src.name);
}
