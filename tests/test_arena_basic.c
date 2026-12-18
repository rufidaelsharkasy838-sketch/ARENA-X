#include "arena_x.h"
#include "test_framework.h"

#include <stdint.h>
#include <string.h>

static void test_create_destroy_default(void) {
    ax_arena_t *arena = ax_arena_create(NULL);
    AX_TEST_ASSERT(arena != NULL);
    AX_TEST_ASSERT(ax_arena_chunk_count(arena) == 1u);
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_OK);

    ax_stats_t stats;
    AX_TEST_ASSERT(ax_arena_get_stats(arena, &stats));
    AX_TEST_ASSERT(stats.total_reserved_bytes == AX_DEFAULT_CHUNK_SIZE);
    AX_TEST_ASSERT(stats.total_used_bytes == 0u);
    AX_TEST_ASSERT(stats.alloc_count == 0u);

    ax_config_t cfg_out;
    AX_TEST_ASSERT(ax_arena_get_config(arena, &cfg_out));
    AX_TEST_ASSERT(cfg_out.initial_capacity == AX_DEFAULT_CHUNK_SIZE);
    AX_TEST_ASSERT(cfg_out.growth_policy == AX_GROWTH_GEOMETRIC);
    AX_TEST_ASSERT(ax_arena_generation(arena) == 1u);
    AX_TEST_ASSERT(!ax_arena_get_config(NULL, &cfg_out));
    AX_TEST_ASSERT(!ax_arena_get_config(arena, NULL));
    AX_TEST_ASSERT(ax_arena_generation(NULL) == 0u);

    ax_arena_destroy(arena);
    ax_arena_destroy(NULL);
}

static void test_invalid_inputs(void) {
    AX_TEST_ASSERT(ax_alloc(NULL, 16u) == NULL);
    AX_TEST_ASSERT(ax_alloc_aligned(NULL, 16u, 8u) == NULL);
    AX_TEST_ASSERT(ax_alloc_zero(NULL, 16u) == NULL);
    AX_TEST_ASSERT(ax_strdup(NULL, "hello") == NULL);
    AX_TEST_ASSERT(ax_memdup(NULL, "hello", 5u) == NULL);
    AX_TEST_ASSERT(!ax_arena_reset(NULL, AX_RESET_KEEP_CHUNKS));
    AX_TEST_ASSERT(ax_arena_chunk_count(NULL) == 0u);
    AX_TEST_ASSERT(ax_arena_last_error(NULL) == AX_ERR_INVALID_ARG);

    ax_checkpoint_t bad_cp = ax_arena_mark(NULL);
    AX_TEST_ASSERT(!bad_cp.valid);

    AX_TEST_ASSERT(ax_arena_create_with_buffer(NULL, 64u, AX_FLAG_NONE) == NULL);
    uint8_t buf[32];
    AX_TEST_ASSERT(ax_arena_create_with_buffer(buf, 0u, AX_FLAG_NONE) == NULL);

    ax_config_t bad_cfg = ax_config_default();
    bad_cfg.growth_policy = AX_GROWTH_GEOMETRIC;
    bad_cfg.growth_factor_num = 1u;
    bad_cfg.growth_factor_den = 2u; /* < 1x growth is invalid */
    AX_TEST_ASSERT(ax_arena_create(&bad_cfg) == NULL);

    ax_config_t cap_cfg = ax_config_default();
    cap_cfg.initial_capacity = 2048u;
    cap_cfg.max_total_bytes = 1024u; /* initial exceeds max total */
    AX_TEST_ASSERT(ax_arena_create(&cap_cfg) == NULL);

    ax_arena_t *arena = ax_arena_create(NULL);
    AX_TEST_ASSERT(arena != NULL);

    AX_TEST_ASSERT(ax_alloc(arena, 0u) == NULL);
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_ERR_INVALID_SIZE);

    AX_TEST_ASSERT(ax_alloc_aligned(arena, 16u, 0u) == NULL);
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_ERR_INVALID_ALIGN);

    AX_TEST_ASSERT(ax_alloc_aligned(arena, 16u, 3u) == NULL);
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_ERR_INVALID_ALIGN);

    AX_TEST_ASSERT(ax_alloc_aligned(arena, 16u, 12u) == NULL);
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_ERR_INVALID_ALIGN);

    AX_TEST_ASSERT(ax_alloc_aligned(arena, SIZE_MAX, 16u) == NULL);
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_ERR_OVERFLOW ||
                   ax_arena_last_error(arena) == AX_ERR_OUT_OF_MEMORY);

    AX_TEST_ASSERT(ax_strdup(arena, NULL) == NULL);
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_ERR_INVALID_ARG);

    AX_TEST_ASSERT(ax_memdup(arena, NULL, 8u) == NULL);
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_ERR_INVALID_ARG);

    AX_TEST_ASSERT(!ax_arena_reset(arena, (ax_reset_mode_t)99));
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_ERR_INVALID_ARG);

    ax_arena_destroy(arena);
}

static void test_alignment_invariants(void) {
    ax_config_t cfg = ax_config_default();
    cfg.initial_capacity = 8192u;
    cfg.growth_policy = AX_GROWTH_NONE;
    ax_arena_t *arena = ax_arena_create(&cfg);
    AX_TEST_ASSERT(arena != NULL);

    const size_t alignments[] = {1u, 2u, 4u, 8u, 16u, 32u, 64u, 128u, 256u};
    for (size_t i = 0u; i < sizeof(alignments) / sizeof(alignments[0]); ++i) {
        /* Force unaligned cursor first using a 1-byte allocation */
        void *unaligner = ax_alloc_aligned(arena, 1u, 1u);
        AX_TEST_ASSERT(unaligner != NULL);

        size_t align = alignments[i];
        void *ptr = ax_alloc_aligned(arena, 17u, align);
        AX_TEST_ASSERT(ptr != NULL);
        AX_TEST_ASSERT(((uintptr_t)ptr % (uintptr_t)align) == 0u);
        memset(ptr, 0xA5, 17u);
    }

    ax_arena_destroy(arena);
}

static void test_zero_initialized_and_helpers(void) {
    ax_config_t cfg = ax_config_default();
    cfg.initial_capacity = 1024u;
    cfg.flags = AX_FLAG_POISON; /* Ensure zero_alloc overrides poison bytes */
    ax_arena_t *arena = ax_arena_create(&cfg);
    AX_TEST_ASSERT(arena != NULL);

    uint8_t *z = (uint8_t *)ax_alloc_zero(arena, 128u);
    AX_TEST_ASSERT(z != NULL);
    for (size_t i = 0u; i < 128u; ++i) {
        AX_TEST_ASSERT(z[i] == 0u);
    }

    uint8_t *za = (uint8_t *)ax_alloc_zero_aligned(arena, 64u, 64u);
    AX_TEST_ASSERT(za != NULL);
    AX_TEST_ASSERT(((uintptr_t)za % 64u) == 0u);
    for (size_t i = 0u; i < 64u; ++i) {
        AX_TEST_ASSERT(za[i] == 0u);
    }

    char *s = ax_strdup(arena, "ARENA-X");
    AX_TEST_ASSERT(s != NULL);
    AX_TEST_ASSERT(strcmp(s, "ARENA-X") == 0);

    const uint32_t src[4] = {10u, 20u, 30u, 40u};
    uint32_t *dup = (uint32_t *)ax_memdup(arena, src, sizeof(src));
    AX_TEST_ASSERT(dup != NULL);
    AX_TEST_ASSERT(memcmp(dup, src, sizeof(src)) == 0);

    ax_arena_destroy(arena);
}

static void test_fixed_capacity_bounds_and_reset(void) {
    uint8_t backing[128];
    ax_arena_t *arena = ax_arena_create_with_buffer(backing, sizeof(backing), AX_FLAG_ZERO_ON_RESET);
    AX_TEST_ASSERT(arena != NULL);

    void *p1 = ax_alloc_aligned(arena, 64u, 16u);
    AX_TEST_ASSERT(p1 != NULL);
    memset(p1, 0x5A, 64u);

    /* Remaining space cannot fit another 96 bytes */
    void *p2 = ax_alloc_aligned(arena, 96u, 16u);
    AX_TEST_ASSERT(p2 == NULL);
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_ERR_OUT_OF_MEMORY);

    AX_TEST_ASSERT(ax_arena_reset(arena, AX_RESET_KEEP_CHUNKS));

    /* Backing buffer should have been zeroed on reset */
    for (size_t i = 0u; i < 64u; ++i) {
        AX_TEST_ASSERT(((uint8_t *)p1)[i] == 0u);
    }

    /* Full 64-byte allocation succeeds again after reset */
    void *p3 = ax_alloc_aligned(arena, 64u, 16u);
    AX_TEST_ASSERT(p3 != NULL);

    ax_arena_destroy(arena);
}

int main(void) {
    AX_RUN_TEST(test_create_destroy_default);
    AX_RUN_TEST(test_invalid_inputs);
    AX_RUN_TEST(test_alignment_invariants);
    AX_RUN_TEST(test_zero_initialized_and_helpers);
    AX_RUN_TEST(test_fixed_capacity_bounds_and_reset);
    AX_TEST_SUMMARY("test_arena_basic");
}
