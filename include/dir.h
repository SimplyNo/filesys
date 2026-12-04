#pragma once

#include <stdint.h>
#include <stdbool.h>

#define DIR_ENTRY_SIZE   32
#define FAT_NAME_LEN     11  /* 8.3, space padded */
#define MAX_NAME_LEN     12
#define MAX_LFN_ENTRIES  20

#define ATTR_READ_ONLY   0x01
#define ATTR_HIDDEN      0x02
#define ATTR_SYSTEM      0x04
#define ATTR_VOLUME_ID   0x08
#define ATTR_DIRECTORY   0x10
#define ATTR_ARCHIVE     0x20
#define ATTR_LONG_NAME   0x0F

#define ENTRY_END        0x00  /* end of dir */
#define ENTRY_DELETED    0xE5  /* free slot */

/* on-disk dir entry */
typedef struct __attribute__((packed)) {
    uint8_t  DIR_Name[FAT_NAME_LEN];
    uint8_t  DIR_Attr;
    uint8_t  DIR_NTRes;
    uint8_t  DIR_CrtTimeTenth;
    uint16_t DIR_CrtTime;
    uint16_t DIR_CrtDate;
    uint16_t DIR_LstAccDate;
    uint16_t DIR_FstClusHI;
    uint16_t DIR_WrtTime;
    uint16_t DIR_WrtDate;
    uint16_t DIR_FstClusLO;
    uint32_t DIR_FileSize;
} RawDirEntry;

typedef struct {
    char     raw_name[FAT_NAME_LEN];
    char     name[MAX_NAME_LEN];
    uint8_t  attr;
    uint32_t first_cluster;
    uint32_t size;
    long     offset;
    long     lfn_offsets[MAX_LFN_ENTRIES];
    int      lfn_count;  /* lfn entries before it */
} DirEntry;

/* return false to stop */
typedef bool (*dir_visitor)(const DirEntry *entry, void *ctx);

bool name_to_fat(const char *name, char out[FAT_NAME_LEN]);
void fat_to_name(const char raw[FAT_NAME_LEN], char *out);

bool entry_is_dir(const DirEntry *e);
bool entry_is_dot(const DirEntry *e);

uint32_t dir_cluster_from_entry(uint32_t cluster);
uint32_t dir_cluster_to_entry(uint32_t cluster);

void dir_iterate(uint32_t dir_cluster, dir_visitor visit, void *ctx);
bool dir_find(uint32_t dir_cluster, const char *name, DirEntry *out);
bool dir_is_empty(uint32_t dir_cluster);

bool dir_add_entry(uint32_t dir_cluster, const char raw_name[FAT_NAME_LEN],
                   uint8_t attr, uint32_t first_cluster, uint32_t size,
                   DirEntry *out);
bool dir_update_entry(const DirEntry *e);
bool dir_remove_entry(const DirEntry *e);
bool dir_rename_entry(const DirEntry *e, const char raw_name[FAT_NAME_LEN]);
bool dir_move_entry(const DirEntry *e, uint32_t target_dir);
bool dir_set_parent(uint32_t dir_cluster, uint32_t parent_cluster);
