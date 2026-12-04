#include "fat32.h"

#include <stdlib.h>
#include <string.h>

FileSystem fs;

static bool is_power_of_two(uint32_t v)
{
    return v != 0 && (v & (v - 1)) == 0;
}

static bool load_boot_sector(const BPB *raw, const uint8_t *sector)
{
    BootSector *b = &fs.bpb;

    b->bytes_per_sector    = raw->BPB_BytsPerSec;
    b->sectors_per_cluster = raw->BPB_SecPerClus;
    b->reserved_sectors    = raw->BPB_RsvdSecCnt;
    b->num_fats            = raw->BPB_NumFATs;
    b->total_sectors       = raw->BPB_TotSec16 != 0 ? raw->BPB_TotSec16
                                                    : raw->BPB_TotSec32;
    b->fat_size            = raw->BPB_FATSz32;
    b->root_cluster        = raw->BPB_RootClus;
    b->fsinfo_sector       = raw->BPB_FSInfo;

    if (sector[510] != 0x55 || sector[511] != 0xAA)
        return false;
    if (b->bytes_per_sector < 512 || b->bytes_per_sector > 4096 ||
        !is_power_of_two(b->bytes_per_sector))
        return false;
    if (!is_power_of_two(b->sectors_per_cluster))
        return false;
    if (raw->BPB_FATSz16 != 0 || b->fat_size == 0 || b->num_fats == 0)
        return false;
    if (b->reserved_sectors == 0)
        return false;

    fs.cluster_size = (uint32_t)b->bytes_per_sector * b->sectors_per_cluster;
    fs.first_data_sector = b->reserved_sectors + b->num_fats * b->fat_size;
    if (fs.first_data_sector >= b->total_sectors)
        return false;
    fs.total_clusters = (b->total_sectors - fs.first_data_sector) /
                        b->sectors_per_cluster;
    fs.fat_entries = b->fat_size * (b->bytes_per_sector / 4);

    if (fs.fat_entries < fs.total_clusters + 2)
        fs.total_clusters = fs.fat_entries - 2;

    return cluster_is_valid(b->root_cluster);
}

bool fs_mount(const char *path)
{
    uint8_t sector[512];
    BPB raw;
    const char *base;

    memset(&fs, 0, sizeof(fs));
    fs.fp = fopen(path, "r+b");
    if (fs.fp == NULL) {
        printf("error: cannot open image file '%s'\n", path);
        return false;
    }

    if (fseek(fs.fp, 0, SEEK_END) != 0 || (fs.image_size = ftell(fs.fp)) < 512) {
        printf("error: '%s' is too small to be a FAT32 image\n", path);
        fs_unmount();
        return false;
    }

    if (!fs_read_bytes(0, sector, sizeof(sector)) || !fs_read_bytes(0, &raw, sizeof(raw)) ||
        !load_boot_sector(&raw, sector)) {
        printf("error: '%s' is not a valid FAT32 image\n", path);
        fs_unmount();
        return false;
    }

    base = strrchr(path, '/');
    base = (base != NULL) ? base + 1 : path;
    strncpy(fs.image_name, base, sizeof(fs.image_name) - 1);
    return true;
}

void fs_unmount(void)
{
    if (fs.fp != NULL) {
        fflush(fs.fp);
        fclose(fs.fp);
        fs.fp = NULL;
    }
}

bool fs_read_bytes(long offset, void *buf, size_t len)
{
    if (offset < 0 || fseek(fs.fp, offset, SEEK_SET) != 0)
        return false;
    return fread(buf, 1, len, fs.fp) == len;
}

bool fs_write_bytes(long offset, const void *buf, size_t len)
{
    if (offset < 0 || fseek(fs.fp, offset, SEEK_SET) != 0)
        return false;
    if (fwrite(buf, 1, len, fs.fp) != len)
        return false;
    return fflush(fs.fp) == 0;
}

bool cluster_is_valid(uint32_t cluster)
{
    return cluster >= 2 && cluster < fs.total_clusters + 2;
}

long first_sector_of_cluster(uint32_t cluster)
{
    return (long)fs.first_data_sector + (long)(cluster - 2) * fs.bpb.sectors_per_cluster;
}

long cluster_offset(uint32_t cluster)
{
    return first_sector_of_cluster(cluster) * fs.bpb.bytes_per_sector;
}

/* 0 if not in the data region */
uint32_t cluster_of_offset(long offset)
{
    long sector = offset / fs.bpb.bytes_per_sector;

    if (sector < (long)fs.first_data_sector)
        return 0;
    return (uint32_t)((sector - fs.first_data_sector) / fs.bpb.sectors_per_cluster) + 2;
}

bool read_cluster(uint32_t cluster, void *buf)
{
    if (!cluster_is_valid(cluster))
        return false;
    return fs_read_bytes(cluster_offset(cluster), buf, fs.cluster_size);
}

bool zero_cluster(uint32_t cluster)
{
    uint8_t *zeros;
    bool ok;

    if (!cluster_is_valid(cluster))
        return false;
    zeros = calloc(1, fs.cluster_size);
    if (zeros == NULL)
        return false;
    ok = fs_write_bytes(cluster_offset(cluster), zeros, fs.cluster_size);
    free(zeros);
    return ok;
}

static long fat_entry_offset(uint32_t fat_index, uint32_t cluster)
{
    long fat_start = (long)fs.bpb.reserved_sectors + (long)fat_index * fs.bpb.fat_size;
    return fat_start * fs.bpb.bytes_per_sector + (long)cluster * 4;
}

uint32_t fat_get(uint32_t cluster)
{
    uint32_t value;

    if (cluster >= fs.fat_entries ||
        !fs_read_bytes(fat_entry_offset(0, cluster), &value, sizeof(value)))
        return FAT_EOC;
    return value & FAT_ENTRY_MASK;
}

/* writes every fat copy */
bool fat_set(uint32_t cluster, uint32_t value)
{
    uint32_t old, i;

    if (cluster >= fs.fat_entries)
        return false;
    for (i = 0; i < fs.bpb.num_fats; i++) {
        long off = fat_entry_offset(i, cluster);
        if (!fs_read_bytes(off, &old, sizeof(old)))
            return false;
        old = (old & ~FAT_ENTRY_MASK) | (value & FAT_ENTRY_MASK);
        if (!fs_write_bytes(off, &old, sizeof(old)))
            return false;
    }
    return true;
}

bool fat_is_eoc(uint32_t value)
{
    return value >= FAT_EOC_MIN;
}

uint32_t fat_count_free(uint32_t limit)
{
    uint32_t c, count = 0;

    for (c = 2; c < fs.total_clusters + 2 && count < limit; c++)
        if (fat_get(c) == FAT_FREE)
            count++;
    return count;
}

uint32_t fat_chain_length(uint32_t first_cluster)
{
    uint32_t c = first_cluster, n = 0;

    while (cluster_is_valid(c) && n <= fs.total_clusters) {
        n++;
        c = fat_get(c);
    }
    return n;
}

static void fsinfo_adjust_free(int delta)
{
    long off;
    uint32_t count;

    if (fs.bpb.fsinfo_sector == 0 || fs.bpb.fsinfo_sector == 0xFFFF)
        return;
    off = (long)fs.bpb.fsinfo_sector * fs.bpb.bytes_per_sector + 488;  /* FSI_Free_Count */
    if (!fs_read_bytes(off, &count, sizeof(count)) || count == FSINFO_UNKNOWN)
        return;
    count = (uint32_t)((int64_t)count + delta);
    fs_write_bytes(off, &count, sizeof(count));
}

/* 0 if the disk is full */
uint32_t fat_alloc_cluster(uint32_t prev_cluster)
{
    uint32_t c;

    for (c = 2; c < fs.total_clusters + 2; c++) {
        if (fat_get(c) != FAT_FREE)
            continue;
        if (!fat_set(c, FAT_EOC) || !zero_cluster(c))
            return 0;
        if (cluster_is_valid(prev_cluster))
            fat_set(prev_cluster, c);
        fsinfo_adjust_free(-1);
        return c;
    }
    return 0;
}

void fat_free_chain(uint32_t first_cluster)
{
    uint32_t c = first_cluster, guard = 0;

    while (cluster_is_valid(c) && guard++ <= fs.total_clusters) {
        uint32_t next = fat_get(c);
        fat_set(c, FAT_FREE);
        fsinfo_adjust_free(1);
        c = next;
    }
}
