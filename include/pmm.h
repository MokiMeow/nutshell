#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PMM_PAGE_SIZE 4096

struct pmm_stats {
    uint64_t total_frames;
    uint64_t used_frames;
    uint64_t free_frames;
};

struct pmm_fragmentation {
    uint64_t free_runs;
    uint64_t largest_free_run;
    uint64_t allocated_frames;
    uint64_t reserved_frames;
};

bool pmm_init(uintptr_t multiboot_info_address);
uintptr_t pmm_alloc(void);
uintptr_t pmm_alloc_contiguous(size_t count);
/* Alignment is a nonzero power of two in frames. Zero means no fit. */
uintptr_t pmm_alloc_aligned(size_t count, size_t alignment_frames);
void pmm_free(uintptr_t frame);
/* Release only if every frame in the nonempty range is currently allocated. */
bool pmm_free_contiguous(uintptr_t first_frame, size_t count);
struct pmm_stats pmm_get_stats(void);
struct pmm_fragmentation pmm_get_fragmentation(void);
bool pmm_self_test(void);
#ifdef KERNEL_TEST
/* Returns zero on success, or the failing source line in pmm_test.c. */
int pmm_map_self_test(void);
#endif
