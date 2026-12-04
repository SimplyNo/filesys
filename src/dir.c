#include "dir.h"
#include "fat32.h"

#include <stdlib.h>
#include <string.h>
#include <time.h>

static bool valid_name_char(char c)
{
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))
        return true;
    return strchr("!#$%&'()-@^_`{}~", c) != NULL && c != '\0';
}

static char to_upper(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

bool name_to_fat(const char *name, char out[FAT_NAME_LEN])
{
    const char *dot;
    size_t base_len, ext_len, i;

    memset(out, ' ', FAT_NAME_LEN);
    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        memcpy(out, name, strlen(name));
        return true;
    }

    dot = strchr(name, '.');
    base_len = dot ? (size_t)(dot - name) : strlen(name);
    ext_len = dot ? strlen(dot + 1) : 0;
    if (base_len == 0 || base_len > 8 || ext_len > 3)
        return false;
    if (dot != NULL && (ext_len == 0 || strchr(dot + 1, '.') != NULL))
        return false;

    for (i = 0; i < base_len; i++) {
        out[i] = to_upper(name[i]);
        if (!valid_name_char(out[i]))
            return false;
    }
    for (i = 0; i < ext_len; i++) {
        out[8 + i] = to_upper(dot[1 + i]);
        if (!valid_name_char(out[8 + i]))
            return false;
    }
    return true;
}

void fat_to_name(const char raw[FAT_NAME_LEN], char *out)
{
    int i, len = 0;

    for (i = 0; i < 8 && raw[i] != ' '; i++)
        out[len++] = raw[i];
    if ((unsigned char)out[0] == 0x05)  /* 0x05 means 0xE5 */
        out[0] = (char)0xE5;
    if (raw[8] != ' ') {
        out[len++] = '.';
        for (i = 8; i < FAT_NAME_LEN && raw[i] != ' '; i++)
            out[len++] = raw[i];
    }
    out[len] = '\0';
}

bool entry_is_dir(const DirEntry *e)
{
    return (e->attr & ATTR_DIRECTORY) != 0;
}

bool entry_is_dot(const DirEntry *e)
{
    return strcmp(e->name, ".") == 0 || strcmp(e->name, "..") == 0;
}

/* root is 0 in ".." */
uint32_t dir_cluster_from_entry(uint32_t cluster)
{
    return cluster == 0 ? fs.bpb.root_cluster : cluster;
}

uint32_t dir_cluster_to_entry(uint32_t cluster)
{
    return cluster == fs.bpb.root_cluster ? 0 : cluster;
}

static void parse_entry(const RawDirEntry *raw, long offset, DirEntry *e)
{
    memcpy(e->raw_name, raw->DIR_Name, FAT_NAME_LEN);
    fat_to_name(e->raw_name, e->name);
    e->attr = raw->DIR_Attr;
    e->first_cluster = ((uint32_t)raw->DIR_FstClusHI << 16) | raw->DIR_FstClusLO;
    e->size = raw->DIR_FileSize;
    e->offset = offset;
    e->lfn_count = 0;
}

/* skips deleted, lfn and volume label entries */
void dir_iterate(uint32_t dir_cluster, dir_visitor visit, void *ctx)
{
    uint8_t *buf = malloc(fs.cluster_size);
    uint32_t cluster = dir_cluster, guard = 0;
    long pending_lfn[MAX_LFN_ENTRIES];
    int lfn_count = 0;

    if (buf == NULL)
        return;
    while (cluster_is_valid(cluster) && guard++ <= fs.total_clusters) {
        uint32_t i;
        if (!read_cluster(cluster, buf))
            break;
        for (i = 0; i < fs.cluster_size; i += DIR_ENTRY_SIZE) {
            const RawDirEntry *raw = (const RawDirEntry *)(buf + i);
            long offset = cluster_offset(cluster) + i;
            DirEntry e;

            if (raw->DIR_Name[0] == ENTRY_END) {
                free(buf);
                return;
            }
            if (raw->DIR_Name[0] == ENTRY_DELETED) {
                lfn_count = 0;
                continue;
            }
            if ((raw->DIR_Attr & ATTR_LONG_NAME) == ATTR_LONG_NAME) {
                if (lfn_count < MAX_LFN_ENTRIES)
                    pending_lfn[lfn_count++] = offset;
                continue;
            }
            if (raw->DIR_Attr & ATTR_VOLUME_ID) {
                lfn_count = 0;
                continue;
            }
            parse_entry(raw, offset, &e);
            memcpy(e.lfn_offsets, pending_lfn, sizeof(pending_lfn));
            e.lfn_count = lfn_count;
            lfn_count = 0;
            if (!visit(&e, ctx)) {
                free(buf);
                return;
            }
        }
        cluster = fat_get(cluster);
    }
    free(buf);
}

typedef struct {
    char      target[FAT_NAME_LEN];
    DirEntry *out;
    bool      found;
} FindCtx;

static bool find_visitor(const DirEntry *e, void *ctx)
{
    FindCtx *f = ctx;

    if (memcmp(e->raw_name, f->target, FAT_NAME_LEN) != 0)
        return true;
    *f->out = *e;
    f->found = true;
    return false;
}

bool dir_find(uint32_t dir_cluster, const char *name, DirEntry *out)
{
    FindCtx f;

    if (!name_to_fat(name, f.target))
        return false;
    f.out = out;
    f.found = false;
    dir_iterate(dir_cluster, find_visitor, &f);
    return f.found;
}

static bool empty_visitor(const DirEntry *e, void *ctx)
{
    if (entry_is_dot(e))
        return true;
    *(bool *)ctx = false;
    return false;
}

bool dir_is_empty(uint32_t dir_cluster)
{
    bool empty = true;

    dir_iterate(dir_cluster, empty_visitor, &empty);
    return empty;
}

static void fat_timestamp(uint16_t *time_out, uint16_t *date_out)
{
    time_t now = time(NULL);
    struct tm *t = localtime(&now);

    if (t == NULL || t->tm_year < 80) {
        *time_out = 0;
        *date_out = (1 << 5) | 1;  /* 1980-01-01 */
        return;
    }
    *time_out = (uint16_t)((t->tm_hour << 11) | (t->tm_min << 5) | (t->tm_sec / 2));
    *date_out = (uint16_t)(((t->tm_year - 80) << 9) | ((t->tm_mon + 1) << 5) |
                           t->tm_mday);
}

static void build_entry(RawDirEntry *raw, const char name[FAT_NAME_LEN],
                        uint8_t attr, uint32_t first_cluster, uint32_t size)
{
    uint16_t t, d;

    fat_timestamp(&t, &d);
    memset(raw, 0, sizeof(*raw));
    memcpy(raw->DIR_Name, name, FAT_NAME_LEN);
    raw->DIR_Attr = attr;
    raw->DIR_CrtTime = t;
    raw->DIR_CrtDate = d;
    raw->DIR_LstAccDate = d;
    raw->DIR_FstClusHI = (uint16_t)(first_cluster >> 16);
    raw->DIR_WrtTime = t;
    raw->DIR_WrtDate = d;
    raw->DIR_FstClusLO = (uint16_t)(first_cluster & 0xFFFF);
    raw->DIR_FileSize = size;
}

static long find_free_slot(uint32_t dir_cluster)
{
    uint8_t *buf = malloc(fs.cluster_size);
    uint32_t cluster = dir_cluster, last = dir_cluster, guard = 0;
    long slot = -1;

    if (buf == NULL)
        return -1;
    while (cluster_is_valid(cluster) && guard++ <= fs.total_clusters && slot < 0) {
        uint32_t i;
        if (!read_cluster(cluster, buf))
            break;
        for (i = 0; i < fs.cluster_size; i += DIR_ENTRY_SIZE) {
            if (buf[i] == ENTRY_END || buf[i] == ENTRY_DELETED) {
                slot = cluster_offset(cluster) + i;
                break;
            }
        }
        last = cluster;
        cluster = fat_get(cluster);
    }
    free(buf);

    if (slot < 0) {
        /* dir is full, add a cluster */
        uint32_t fresh = fat_alloc_cluster(last);
        if (fresh != 0)
            slot = cluster_offset(fresh);
    }
    return slot;
}

bool dir_add_entry(uint32_t dir_cluster, const char raw_name[FAT_NAME_LEN],
                   uint8_t attr, uint32_t first_cluster, uint32_t size,
                   DirEntry *out)
{
    RawDirEntry raw;
    long slot = find_free_slot(dir_cluster);

    if (slot < 0)
        return false;
    build_entry(&raw, raw_name, attr, first_cluster, size);
    if (!fs_write_bytes(slot, &raw, sizeof(raw)))
        return false;
    if (out != NULL)
        parse_entry(&raw, slot, out);
    return true;
}

bool dir_update_entry(const DirEntry *e)
{
    RawDirEntry raw;
    uint16_t t, d;

    if (!fs_read_bytes(e->offset, &raw, sizeof(raw)))
        return false;
    fat_timestamp(&t, &d);
    raw.DIR_LstAccDate = d;
    raw.DIR_FstClusHI = (uint16_t)(e->first_cluster >> 16);
    raw.DIR_WrtTime = t;
    raw.DIR_WrtDate = d;
    raw.DIR_FstClusLO = (uint16_t)(e->first_cluster & 0xFFFF);
    raw.DIR_FileSize = e->size;
    return fs_write_bytes(e->offset, &raw, sizeof(raw));
}

static bool is_last_entry(long offset)
{
    uint32_t cluster = cluster_of_offset(offset);
    long next = offset + DIR_ENTRY_SIZE;
    uint8_t first_byte;

    if (next >= cluster_offset(cluster) + (long)fs.cluster_size) {
        uint32_t next_cluster = fat_get(cluster);
        if (!cluster_is_valid(next_cluster))
            return true;
        next = cluster_offset(next_cluster);
    }
    if (!fs_read_bytes(next, &first_byte, 1))
        return false;
    return first_byte == ENTRY_END;
}

/* 0x00 if last entry, else 0xE5 */
bool dir_remove_entry(const DirEntry *e)
{
    uint8_t mark = is_last_entry(e->offset) ? ENTRY_END : ENTRY_DELETED;
    int i;

    if (!fs_write_bytes(e->offset, &mark, 1))
        return false;
    for (i = 0; i < e->lfn_count; i++)
        fs_write_bytes(e->lfn_offsets[i], &mark, 1);
    return true;
}

bool dir_rename_entry(const DirEntry *e, const char raw_name[FAT_NAME_LEN])
{
    uint8_t mark = ENTRY_DELETED;
    int i;

    for (i = 0; i < e->lfn_count; i++)
        fs_write_bytes(e->lfn_offsets[i], &mark, 1);
    return fs_write_bytes(e->offset, raw_name, FAT_NAME_LEN);
}

bool dir_move_entry(const DirEntry *e, uint32_t target_dir)
{
    RawDirEntry raw;
    long slot;

    if (!fs_read_bytes(e->offset, &raw, sizeof(raw)))
        return false;
    slot = find_free_slot(target_dir);
    if (slot < 0 || !fs_write_bytes(slot, &raw, sizeof(raw)))
        return false;
    return dir_remove_entry(e);
}

bool dir_set_parent(uint32_t dir_cluster, uint32_t parent_cluster)
{
    DirEntry dotdot;

    if (!dir_find(dir_cluster, "..", &dotdot))
        return false;
    dotdot.first_cluster = dir_cluster_to_entry(parent_cluster);
    return dir_update_entry(&dotdot);
}
