/* Staged PDP-6 process storage map: no scheduler or swap-record modification. */
#include "proc_storage_map.h"
#include "proc.h"

int
proc_storage_map_init(struct proc_storage_map *map,
    kword_t *words, unsigned int slots)
{
        if (!map || !words || map->words || map->slots ||
            slots < PROC_MIN_SLOTS || slots > PROC_MAX_SLOTS)
                return -1;
        map->words = words;
        map->slots = slots;
        return 0;
}

/** @brief Extract the two-bit mode for a valid slot from the supplied map; return -1 for invalid map or slot. */
int
proc_storage_get(const struct proc_storage_map *map,
    unsigned int slot)
{
        unsigned int offset;
        unsigned int index;

        if (!map || !map->words || slot >= map->slots)
                return -1;
        index = slot / PROC_STMAP_SLOTS_WORD;
        offset = (slot % PROC_STMAP_SLOTS_WORD) * 2U;
        return (int)((map->words[index] >> offset) & 3UL);
}

/** @brief Replace only a valid nonzero slot's mode if its observed mode matches the expected old value. */
int
proc_storage_change(struct proc_storage_map *map,
    unsigned int slot, unsigned int old_state, unsigned int new_state)
{
        unsigned int offset;
        unsigned int index;
        kword_t mask;

        if (!map || !map->words || slot == 0U || slot >= map->slots ||
            old_state > PROC_STORAGE_PACKED ||
            new_state > PROC_STORAGE_PACKED ||
            proc_storage_get(map, slot) != (int)old_state)
                return -1;
        index = slot / PROC_STMAP_SLOTS_WORD;
        offset = (slot % PROC_STMAP_SLOTS_WORD) * 2U;
        mask = (kword_t)3UL << offset;
        map->words[index] = (map->words[index] & ~mask) |
            ((kword_t)new_state << offset);
        return 0;
}
