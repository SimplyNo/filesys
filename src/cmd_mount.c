#include "commands.h"
#include "fat32.h"

#include <stdio.h>

void cmd_info(tokenlist *tokens, const char *line)
{
    if (!expect_args(tokens, 1, "info"))
        return;

    printf("Bytes Per Sector: %u\n", fs.bpb.bytes_per_sector);
    printf("Sectors Per Cluster: %u\n", fs.bpb.sectors_per_cluster);
    printf("Total clusters in Data Region: %u\n", fs.total_clusters);
    printf("# of entries in one FAT: %u\n", fs.fat_entries);
    printf("Size of Image (bytes): %ld\n", fs.image_size);
    printf("Root Cluster: %u\n", fs.bpb.root_cluster);
}
