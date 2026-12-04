#include "commands.h"
#include "fat32.h"
#include "state.h"

#include <stdio.h>
#include <string.h>

bool expect_args(const tokenlist *tokens, size_t count, const char *usage)
{
    if (tokens->size == count)
        return true;
    printf("error: wrong number of arguments. Usage: %s\n", usage);
    return false;
}

bool parse_u32(const char *text, uint32_t *out)
{
    uint64_t value = 0;

    if (*text == '\0')
        return false;
    for (; *text != '\0'; text++) {
        if (*text < '0' || *text > '9')
            return false;
        value = value * 10 + (uint64_t)(*text - '0');
        if (value > 0xFFFFFFFFu)
            return false;
    }
    *out = (uint32_t)value;
    return true;
}

bool find_in_cwd(const char *name, DirEntry *out)
{
    if (dir_find(cwd.cluster, name, out))
        return true;
    printf("error: '%s' does not exist\n", name);
    return false;
}

bool check_new_name(const char *name, char raw[FAT_NAME_LEN])
{
    DirEntry existing;

    if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0 || !name_to_fat(name, raw)) {
        printf("error: '%s' is not a valid name (1-8 letters/digits, "
               "optional 1-3 character extension)\n", name);
        return false;
    }
    if (dir_find(cwd.cluster, name, &existing)) {
        printf("error: a %s named '%s' already exists\n",
               entry_is_dir(&existing) ? "directory" : "file", existing.name);
        return false;
    }
    return true;
}

/* 0 if the chain is too short */
uint32_t cluster_at_index(uint32_t first_cluster, uint32_t index)
{
    uint32_t c = first_cluster;

    while (index-- > 0 && cluster_is_valid(c))
        c = fat_get(c);
    return cluster_is_valid(c) ? c : 0;
}
