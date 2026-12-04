#pragma once

#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#define FAT_ENTRY_MASK   0x0FFFFFFFu
#define FAT_FREE         0x00000000u
#define FAT_EOC_MIN      0x0FFFFFF8u
#define FAT_EOC          0x0FFFFFFFu
#define FAT_BAD          0x0FFFFFF7u
#define FSINFO_UNKNOWN   0xFFFFFFFFu

/* boot sector, read in with one fread */
typedef struct __attribute__((packed)) {
    uint8_t  BS_jmpBoot[3];
    uint8_t  BS_OEMName[8];
    uint16_t BPB_BytsPerSec;
    uint8_t  BPB_SecPerClus;
    uint16_t BPB_RsvdSecCnt;
    uint8_t  BPB_NumFATs;
    uint16_t BPB_RootEntCnt;
    uint16_t BPB_TotSec16;
    uint8_t  BPB_Media;
    uint16_t BPB_FATSz16;
    uint16_t BPB_SecPerTrk;
    uint16_t BPB_NumHeads;
    uint32_t BPB_HiddSec;
    uint32_t BPB_TotSec32;
    uint32_t BPB_FATSz32;
    uint16_t BPB_ExtFlags;
    uint16_t BPB_FSVer;
    uint32_t BPB_RootClus;
    uint16_t BPB_FSInfo;
    uint16_t BPB_BkBootSec;
    uint8_t  BPB_Reserved[12];
    uint8_t  BS_DrvNum;
    uint8_t  BS_Reserved1;
    uint8_t  BS_BootSig;
    uint32_t BS_VolID;
    uint8_t  BS_VolLab[11];
    uint8_t  BS_FilSysType[8];
} BPB;

typedef struct {
    uint16_t bytes_per_sector;
    uint8_t  sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t  num_fats;
    uint32_t total_sectors;
    uint32_t fat_size;  /* per fat */
    uint32_t root_cluster;
    uint16_t fsinfo_sector;
} BootSector;

typedef struct {
    FILE      *fp;
    char       image_name[256];
    BootSector bpb;
    uint32_t   cluster_size;
    uint32_t   first_data_sector;
    uint32_t   total_clusters;
    uint32_t   fat_entries;
    long       image_size;
} FileSystem;

extern FileSystem fs;

bool fs_mount(const char *path);
void fs_unmount(void);

bool fs_read_bytes(long offset, void *buf, size_t len);
bool fs_write_bytes(long offset, const void *buf, size_t len);

long     first_sector_of_cluster(uint32_t cluster);
long     cluster_offset(uint32_t cluster);
uint32_t cluster_of_offset(long offset);
bool     cluster_is_valid(uint32_t cluster);
bool     read_cluster(uint32_t cluster, void *buf);
bool     zero_cluster(uint32_t cluster);

uint32_t fat_get(uint32_t cluster);
bool     fat_set(uint32_t cluster, uint32_t value);
bool     fat_is_eoc(uint32_t value);
uint32_t fat_count_free(uint32_t limit);
uint32_t fat_chain_length(uint32_t first_cluster);
uint32_t fat_alloc_cluster(uint32_t prev_cluster);
void     fat_free_chain(uint32_t first_cluster);
