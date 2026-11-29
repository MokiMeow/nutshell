#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "pmm.h"
#include "string.h"

#define MULTIBOOT_TAG_END 0
#define MULTIBOOT_TAG_MODULE 3
#define MULTIBOOT_TAG_MEMORY_MAP 6
#define MULTIBOOT_MEMORY_AVAILABLE 1
#define MULTIBOOT_TAG_ALIGNMENT 8
#define IDENTITY_MAP_LIMIT (1ULL << 30)
#define MAX_FRAME_COUNT (IDENTITY_MAP_LIMIT / PMM_PAGE_SIZE)
#define BITMAP_WORD_BITS 64
#define BITMAP_WORD_COUNT (MAX_FRAME_COUNT / BITMAP_WORD_BITS)

struct multiboot_header {
    uint32_t total_size;
    uint32_t reserved;
};

struct multiboot_tag {
    uint32_t type;
    uint32_t size;
};

struct multiboot_memory_map_tag {
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
};

struct multiboot_module_tag {
    uint32_t type;
    uint32_t size;
    uint32_t start;
    uint32_t finish;
    char command_line[];
};

struct multiboot_memory_map_entry {
    uint64_t address;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
} __attribute__((packed));

extern uint8_t end[];

static uint64_t frame_bitmap[BITMAP_WORD_COUNT];
static uint64_t allocation_bitmap[BITMAP_WORD_COUNT];
static uint64_t frame_count;
static uint64_t used_frame_count;

static uintptr_t align_up(uintptr_t value, uintptr_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}

static bool frame_is_used(uint64_t frame) {
    return (frame_bitmap[frame / BITMAP_WORD_BITS]
            & (1ULL << (frame % BITMAP_WORD_BITS))) != 0;
}

static bool frame_is_allocated(uint64_t frame) {
    return (allocation_bitmap[frame / BITMAP_WORD_BITS]
            & (1ULL << (frame % BITMAP_WORD_BITS))) != 0;
}

static void mark_frame_allocated(uint64_t frame) {
    allocation_bitmap[frame / BITMAP_WORD_BITS]
        |= 1ULL << (frame % BITMAP_WORD_BITS);
}

static void mark_frame_unallocated(uint64_t frame) {
    allocation_bitmap[frame / BITMAP_WORD_BITS]
        &= ~(1ULL << (frame % BITMAP_WORD_BITS));
}

static void mark_frame_used(uint64_t frame) {
    if (frame < frame_count && !frame_is_used(frame)) {
        frame_bitmap[frame / BITMAP_WORD_BITS]
            |= 1ULL << (frame % BITMAP_WORD_BITS);
        used_frame_count++;
    }
}

static void mark_frame_free(uint64_t frame) {
    if (frame < frame_count && frame_is_used(frame)) {
        frame_bitmap[frame / BITMAP_WORD_BITS]
            &= ~(1ULL << (frame % BITMAP_WORD_BITS));
        used_frame_count--;
    }
}

static void reserve_range(uintptr_t start, uintptr_t finish) {
    if (start >= finish || start >= IDENTITY_MAP_LIMIT)
        return;
    if (finish > IDENTITY_MAP_LIMIT)
        finish = IDENTITY_MAP_LIMIT;

    uint64_t first = start / PMM_PAGE_SIZE;
    uint64_t last = align_up(finish, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;

    if (last > frame_count)
        last = frame_count;
    for (uint64_t frame = first; frame < last; frame++)
        mark_frame_used(frame);
}

static bool valid_memory_map(const struct multiboot_memory_map_tag *map) {
    /* Larger records and future versions retain the common 24-byte prefix. */
    return map->size >= sizeof(*map)
        && map->entry_size >= sizeof(struct multiboot_memory_map_entry)
        && map->entry_size % MULTIBOOT_TAG_ALIGNMENT == 0
        && (map->size - sizeof(*map)) % map->entry_size == 0;
}

static bool valid_module(const struct multiboot_module_tag *module) {
    if (module->size <= sizeof(*module) || module->start > module->finish)
        return false;

    for (size_t i = 0; i < module->size - sizeof(*module); i++) {
        if (module->command_line[i] == '\0')
            return true;
    }
    return false;
}

static const struct multiboot_memory_map_tag *find_memory_map(
        uintptr_t multiboot_address, uintptr_t multiboot_end) {
    uintptr_t cursor = multiboot_address + sizeof(struct multiboot_header);
    const struct multiboot_memory_map_tag *memory_map = NULL;

    while (multiboot_end - cursor >= sizeof(struct multiboot_tag)) {
        const struct multiboot_tag *tag = (const struct multiboot_tag *)cursor;
        uintptr_t remaining = multiboot_end - cursor;
        uintptr_t padded_size;

        if (tag->size < sizeof(struct multiboot_tag)
                || tag->size > remaining)
            return NULL;
        if (tag->type == MULTIBOOT_TAG_END)
            return tag->size == sizeof(*tag) && remaining == sizeof(*tag)
                ? memory_map : NULL;
        if (tag->type == MULTIBOOT_TAG_MEMORY_MAP) {
            const struct multiboot_memory_map_tag *candidate =
                (const struct multiboot_memory_map_tag *)tag;

            /* Multiple maps are ambiguous; do not silently pick one. */
            if (memory_map != NULL || !valid_memory_map(candidate))
                return NULL;
            memory_map = candidate;
        } else if (tag->type == MULTIBOOT_TAG_MODULE
                && !valid_module((const struct multiboot_module_tag *)tag)) {
            return NULL;
        }

        padded_size = align_up(tag->size, MULTIBOOT_TAG_ALIGNMENT);
        if (padded_size > remaining)
            return NULL;
        cursor += padded_size;
    }

    return NULL;
}

static uint64_t clipped_entry_end(
        const struct multiboot_memory_map_entry *entry) {
    uint64_t maximum_length;

    if (entry->address >= IDENTITY_MAP_LIMIT)
        return 0;
    maximum_length = IDENTITY_MAP_LIMIT - entry->address;
    if (entry->length > maximum_length)
        return IDENTITY_MAP_LIMIT;
    return entry->address + entry->length;
}

static bool configure_frames(const struct multiboot_memory_map_tag *memory_map) {
    uintptr_t entries_start = (uintptr_t)memory_map + sizeof(*memory_map);
    uintptr_t entries_end = (uintptr_t)memory_map + memory_map->size;
    uint64_t highest_address = 0;

    for (uintptr_t cursor = entries_start;
            cursor + memory_map->entry_size <= entries_end;
            cursor += memory_map->entry_size) {
        struct multiboot_memory_map_entry *entry =
            (struct multiboot_memory_map_entry *)cursor;
        uint64_t entry_end = clipped_entry_end(entry);

        if (entry->length != 0 && entry_end > highest_address)
            highest_address = entry_end;
    }

    frame_count = highest_address / PMM_PAGE_SIZE;
    if (frame_count == 0 || frame_count > MAX_FRAME_COUNT)
        return false;

    memset(frame_bitmap, 0xFF, sizeof(frame_bitmap));
    memset(allocation_bitmap, 0, sizeof(allocation_bitmap));
    used_frame_count = frame_count;

    for (uintptr_t cursor = entries_start;
            cursor + memory_map->entry_size <= entries_end;
            cursor += memory_map->entry_size) {
        struct multiboot_memory_map_entry *entry =
            (struct multiboot_memory_map_entry *)cursor;
        uint64_t entry_end = clipped_entry_end(entry);
        uint64_t first;
        uint64_t last;

        if (entry->type != MULTIBOOT_MEMORY_AVAILABLE || entry_end == 0)
            continue;
        first = align_up(entry->address, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;
        last = entry_end / PMM_PAGE_SIZE;
        for (uint64_t frame = first; frame < last; frame++)
            mark_frame_free(frame);
    }

    /* Restrictive entries win regardless of firmware map ordering. Even one
     * unavailable byte makes its containing page unsafe for allocation. */
    for (uintptr_t cursor = entries_start; cursor < entries_end;
            cursor += memory_map->entry_size) {
        const struct multiboot_memory_map_entry *entry =
            (const struct multiboot_memory_map_entry *)cursor;

        if (entry->type != MULTIBOOT_MEMORY_AVAILABLE && entry->length != 0)
            reserve_range(entry->address, clipped_entry_end(entry));
    }

    return true;
}

static void reserve_modules(uintptr_t multiboot_address,
                            uintptr_t multiboot_end) {
    uintptr_t cursor = multiboot_address + sizeof(struct multiboot_header);

    /* The complete chain has already been validated by find_memory_map. */
    while (cursor < multiboot_end) {
        const struct multiboot_tag *tag = (const struct multiboot_tag *)cursor;

        if (tag->type == MULTIBOOT_TAG_END)
            break;
        if (tag->type == MULTIBOOT_TAG_MODULE) {
            const struct multiboot_module_tag *module =
                (const struct multiboot_module_tag *)tag;
            reserve_range(module->start, module->finish);
        }
        cursor += align_up(tag->size, MULTIBOOT_TAG_ALIGNMENT);
    }
}

bool pmm_init(uintptr_t multiboot_info_address) {
    const struct multiboot_header *header;
    uintptr_t multiboot_end;
    const struct multiboot_memory_map_tag *memory_map;

    /* Fail closed on every unsuccessful initialization, including retries. */
    frame_count = 0;
    used_frame_count = 0;

    if (multiboot_info_address == 0
            || multiboot_info_address % MULTIBOOT_TAG_ALIGNMENT != 0
            || multiboot_info_address > IDENTITY_MAP_LIMIT - sizeof(*header))
        return false;
    header = (const struct multiboot_header *)multiboot_info_address;
    if (header->total_size < sizeof(*header) + sizeof(struct multiboot_tag)
            || header->total_size % MULTIBOOT_TAG_ALIGNMENT != 0
            || header->total_size > IDENTITY_MAP_LIMIT - multiboot_info_address)
        return false;

    multiboot_end = multiboot_info_address + header->total_size;
    memory_map = find_memory_map(multiboot_info_address, multiboot_end);
    if (memory_map == NULL || !configure_frames(memory_map))
        return false;

    reserve_range(0, (uintptr_t)end);
    reserve_range(multiboot_info_address, multiboot_end);
    reserve_modules(multiboot_info_address, multiboot_end);
    if (used_frame_count == frame_count) {
        frame_count = 0;
        used_frame_count = 0;
        return false;
    }
    return true;
}

uintptr_t pmm_alloc(void) {
    return pmm_alloc_contiguous(1);
}

uintptr_t pmm_alloc_contiguous(size_t count) {
    return pmm_alloc_aligned(count, 1);
}

static uint64_t skip_full_words(uint64_t start) {
    while (start < frame_count) {
        uint64_t word = start / BITMAP_WORD_BITS;
        if (frame_bitmap[word] != UINT64_MAX)
            return start;
        start = (word + 1) * BITMAP_WORD_BITS;
    }
    return frame_count;
}

uintptr_t pmm_alloc_aligned(size_t count, size_t alignment_frames) {
    if (count == 0 || count > frame_count || alignment_frames == 0
            || alignment_frames > frame_count
            || (alignment_frames & (alignment_frames - 1)) != 0)
        return 0;

    uint64_t start = 0;
    uint64_t max_start = frame_count - count;
    while (start <= max_start) {
        start = align_up(skip_full_words(start), alignment_frames);
        if (start > max_start)
            break;
        size_t available = 0;

        while (available < count && !frame_is_used(start + available))
            available++;
        if (available == count) {
            for (size_t offset = 0; offset < count; offset++) {
                mark_frame_used(start + offset);
                mark_frame_allocated(start + offset);
            }
            return start * PMM_PAGE_SIZE;
        }
        /* Every start through the occupied frame would overlap it. */
        start = align_up(start + available + 1, alignment_frames);
    }

    return 0;
}

void pmm_free(uintptr_t frame) {
    (void)pmm_free_contiguous(frame, 1);
}

bool pmm_free_contiguous(uintptr_t first_frame, size_t count) {
    uint64_t frame = first_frame / PMM_PAGE_SIZE;
    if (first_frame % PMM_PAGE_SIZE != 0 || count == 0 || frame >= frame_count
            || count > frame_count - frame)
        return false;

    for (size_t offset = 0; offset < count; offset++) {
        if (!frame_is_allocated(frame + offset))
            return false;
    }
    for (size_t offset = 0; offset < count; offset++) {
        mark_frame_unallocated(frame + offset);
        mark_frame_free(frame + offset);
    }
    return true;
}

struct pmm_stats pmm_get_stats(void) {
    struct pmm_stats stats = {
        .total_frames = frame_count,
        .used_frames = used_frame_count,
        .free_frames = frame_count - used_frame_count,
    };

    return stats;
}

struct pmm_fragmentation pmm_get_fragmentation(void) {
    struct pmm_fragmentation stats = {0};
    uint64_t free_run = 0;

    for (uint64_t frame = 0; frame < frame_count; frame++) {
        if (frame_is_used(frame)) {
            free_run = 0;
            if (frame_is_allocated(frame))
                stats.allocated_frames++;
            continue;
        }
        if (free_run == 0)
            stats.free_runs++;
        free_run++;
        if (free_run > stats.largest_free_run)
            stats.largest_free_run = free_run;
    }
    stats.reserved_frames = used_frame_count - stats.allocated_frames;
    return stats;
}

bool pmm_self_test(void) {
    uintptr_t first = pmm_alloc();
    uintptr_t second = pmm_alloc();
    uintptr_t third = pmm_alloc();
    uintptr_t recycled;
    bool valid = first != 0 && second != 0 && third != 0
        && first != second && first != third && second != third;

    if (!valid) {
        if (first != 0)
            pmm_free(first);
        if (second != 0)
            pmm_free(second);
        if (third != 0)
            pmm_free(third);
        return false;
    }

    pmm_free(second);
    recycled = pmm_alloc();
    valid = recycled == second;

    pmm_free(first);
    pmm_free(third);
    if (recycled != 0)
        pmm_free(recycled);
    return valid;
}
