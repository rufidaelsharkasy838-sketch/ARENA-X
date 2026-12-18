#include "arena_x.h"
#include "test_framework.h"

#include <stdint.h>
#include <string.h>

static void test_fixed_chunk_growth_and_oversized(void) {
    ax_config_t cfg = ax_config_default();
    cfg.initial_capacity = 256u;
    cfg.growth_policy = AX_GROWTH_FIXED;

    ax_arena_t *arena = ax_arena_create(&cfg);
    AX_TEST_ASSERT(arena != NULL);

    void *a = ax_alloc(arena, 200u);
    AX_TEST_ASSERT(a != NULL);
    AX_TEST_ASSERT(ax_arena_chunk_count(arena) == 1u);

    /* Forces second 256-byte chunk */
    void *b = ax_alloc(arena, 200u);
    AX_TEST_ASSERT(b != NULL);
    AX_TEST_ASSERT(ax_arena_chunk_count(arena) == 2u);

    /* Oversized allocation (> initial_capacity) gets a dedicated larger chunk */
    void *big = ax_alloc_aligned(arena, 1024u, 64u);
    AX_TEST_ASSERT(big != NULL);
    AX_TEST_ASSERT(((uintptr_t)big % 64u) == 0u);
    AX_TEST_ASSERT(ax_arena_chunk_count(arena) == 3u);

    ax_chunk_info_t info2;
    AX_TEST_ASSERT(ax_arena_get_chunk_info(arena, 2u, &info2));
    AX_TEST_ASSERT(info2.capacity >= 1024u);
    AX_TEST_ASSERT(info2.is_current);

    /* Reset keeping chunks reuses existing chunks without growing chunk_count */
    AX_TEST_ASSERT(ax_arena_reset(arena, AX_RESET_KEEP_CHUNKS));
    AX_TEST_ASSERT(ax_arena_chunk_count(arena) == 3u);

    void *c = ax_alloc(arena, 180u);
    AX_TEST_ASSERT(c != NULL);
    void *d = ax_alloc(arena, 180u);
    AX_TEST_ASSERT(d != NULL);
    AX_TEST_ASSERT(ax_arena_chunk_count(arena) == 3u);

    /* Reset releasing extra chunks shrinks back to 1 chunk */
    AX_TEST_ASSERT(ax_arena_reset(arena, AX_RESET_RELEASE_CHUNKS));
    AX_TEST_ASSERT(ax_arena_chunk_count(arena) == 1u);

    ax_arena_destroy(arena);
}

static void test_geometric_growth_and_caps(void) {
    ax_config_t cfg = ax_config_default();
    cfg.initial_capacity = 128u;
    cfg.growth_policy = AX_GROWTH_GEOMETRIC;
    cfg.growth_factor_num = 2u;
    cfg.growth_factor_den = 1u;
    cfg.max_chunk_size = 512u;
    cfg.max_total_bytes = 1024u;

    ax_arena_t *arena = ax_arena_create(&cfg);
    AX_TEST_ASSERT(arena != NULL);

    /* Chunk 0: 128 */
    AX_TEST_ASSERT(ax_alloc(arena, 100u) != NULL);
    /* Chunk 1: 256 */
    AX_TEST_ASSERT(ax_alloc(arena, 200u) != NULL);
    /* Chunk 2: 512 (clamped at max_chunk_size), leaves 62 bytes */
    AX_TEST_ASSERT(ax_alloc(arena, 450u) != NULL);

    ax_chunk_info_t c0, c1, c2;
    AX_TEST_ASSERT(ax_arena_get_chunk_info(arena, 0u, &c0));
    AX_TEST_ASSERT(ax_arena_get_chunk_info(arena, 1u, &c1));
    AX_TEST_ASSERT(ax_arena_get_chunk_info(arena, 2u, &c2));
    AX_TEST_ASSERT(c0.capacity == 128u);
    AX_TEST_ASSERT(c1.capacity == 256u);
    AX_TEST_ASSERT(c2.capacity == 512u);

    /* Remaining total budget = 1024 - (128+256+512) = 128 bytes */
    AX_TEST_ASSERT(ax_alloc(arena, 100u) != NULL);
    ax_chunk_info_t c3;
    AX_TEST_ASSERT(ax_arena_get_chunk_info(arena, 3u, &c3));
    AX_TEST_ASSERT(c3.capacity == 128u);

    /* Exceeding max_total_bytes fails cleanly with AX_ERR_CAPACITY_LIMIT */
    AX_TEST_ASSERT(ax_alloc(arena, 64u) == NULL);
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_ERR_CAPACITY_LIMIT);

    ax_arena_destroy(arena);
}

static void test_checkpoints_and_multichunk_rewind(void) {
    ax_config_t cfg = ax_config_default();
    cfg.initial_capacity = 256u;
    cfg.growth_policy = AX_GROWTH_FIXED;
    cfg.flags = AX_FLAG_POISON;

    ax_arena_t *arena = ax_arena_create(&cfg);
    AX_TEST_ASSERT(arena != NULL);

    void *keep = ax_alloc(arena, 64u);
    AX_TEST_ASSERT(keep != NULL);
    memset(keep, 0x11, 64u);

    ax_checkpoint_t cp1 = ax_arena_mark(arena);
    AX_TEST_ASSERT(cp1.valid);

    ax_stats_t stats_at_cp1;
    AX_TEST_ASSERT(ax_arena_get_stats(arena, &stats_at_cp1));

    /* Allocate enough to spill across multiple chunks */
    uint8_t *temp1 = (uint8_t *)ax_alloc(arena, 200u);
    AX_TEST_ASSERT(temp1 != NULL);
    memset(temp1, 0x22, 200u);

    ax_checkpoint_t cp2 = ax_arena_mark(arena);
    AX_TEST_ASSERT(cp2.valid);

    uint8_t *temp2 = (uint8_t *)ax_alloc(arena, 200u);
    AX_TEST_ASSERT(temp2 != NULL);
    memset(temp2, 0x33, 200u);

    AX_TEST_ASSERT(ax_arena_chunk_count(arena) == 3u);

    /* Rewind to cp2 (chunk 1) */
    AX_TEST_ASSERT(ax_arena_rewind(arena, cp2));
    /* temp2 in chunk 2 should now be poisoned with 0xDD */
    AX_TEST_ASSERT(temp2[0] == 0xDDu);
    AX_TEST_ASSERT(temp2[199] == 0xDDu);
    /* Rewinding again to future cp2 is idempotent and valid */
    AX_TEST_ASSERT(ax_arena_rewind(arena, cp2));

    /* Rewind back to cp1 (chunk 0) */
    AX_TEST_ASSERT(ax_arena_rewind(arena, cp1));

    ax_stats_t stats_after_rewind;
    AX_TEST_ASSERT(ax_arena_get_stats(arena, &stats_after_rewind));
    AX_TEST_ASSERT(stats_after_rewind.total_used_bytes == stats_at_cp1.total_used_bytes);
    AX_TEST_ASSERT(stats_after_rewind.live_requested_bytes == stats_at_cp1.live_requested_bytes);
    AX_TEST_ASSERT(stats_after_rewind.live_alloc_count == stats_at_cp1.live_alloc_count);
    AX_TEST_ASSERT(stats_after_rewind.rewind_count == 3u);

    /* Kept data before cp1 must remain untouched */
    for (size_t i = 0u; i < 64u; ++i) {
        AX_TEST_ASSERT(((uint8_t *)keep)[i] == 0x11u);
    }

    /* Resetting invalidates cp1 */
    AX_TEST_ASSERT(ax_arena_reset(arena, AX_RESET_KEEP_CHUNKS));
    AX_TEST_ASSERT(!ax_arena_rewind(arena, cp1));
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_ERR_INVALID_CHECKPOINT);

    ax_arena_destroy(arena);
}

static void test_canary_guards_detect_underflow_and_overflow(void) {
    ax_config_t cfg = ax_config_default();
    cfg.initial_capacity = 512u;
    cfg.growth_policy = AX_GROWTH_FIXED;
    cfg.flags = AX_FLAG_CANARIES | AX_FLAG_POISON;

    ax_arena_t *arena = ax_arena_create(&cfg);
    AX_TEST_ASSERT(arena != NULL);

    uint8_t *a = (uint8_t *)ax_alloc_aligned(arena, 32u, 16u);
    uint8_t *b = (uint8_t *)ax_alloc_aligned(arena, 48u, 32u);
    uint8_t *c = (uint8_t *)ax_alloc(arena, 64u);
    AX_TEST_ASSERT(a != NULL && b != NULL && c != NULL);

    memset(a, 0xAA, 32u);
    memset(b, 0xBB, 48u);
    memset(c, 0xCC, 64u);

    ax_canary_report_t report;
    AX_TEST_ASSERT(ax_arena_verify_canaries(arena, &report));
    AX_TEST_ASSERT(report.ok);
    AX_TEST_ASSERT(report.checked_allocs == 3u);
    AX_TEST_ASSERT(report.corrupted_allocs == 0u);

    /* Deliberate 1-byte buffer overflow past allocation `b` */
    b[48] = 0x99u;
    AX_TEST_ASSERT(!ax_arena_verify_canaries(arena, &report));
    AX_TEST_ASSERT(!report.ok);
    AX_TEST_ASSERT(report.corrupted_allocs >= 1u);
    AX_TEST_ASSERT(ax_arena_last_error(arena) == AX_ERR_CANARY_CORRUPTED);

    /* Reset restores clean state; test 1-byte underflow before `p` */
    AX_TEST_ASSERT(ax_arena_reset(arena, AX_RESET_KEEP_CHUNKS));
    uint8_t *p = (uint8_t *)ax_alloc_aligned(arena, 24u, 16u);
    AX_TEST_ASSERT(p != NULL);
    AX_TEST_ASSERT(ax_arena_verify_canaries(arena, &report));
    AX_TEST_ASSERT(report.ok);

    p[-1] = 0x77u;
    AX_TEST_ASSERT(!ax_arena_verify_canaries(arena, &report));
    AX_TEST_ASSERT(!report.ok);
    AX_TEST_ASSERT(report.corrupted_allocs >= 1u);

    ax_arena_destroy(arena);
}

static void test_statistics_and_fragmentation_metrics(void) {
    ax_config_t cfg = ax_config_default();
    cfg.initial_capacity = 256u;
    cfg.growth_policy = AX_GROWTH_FIXED;
    cfg.flags = AX_FLAG_CANARIES;

    ax_arena_t *arena = ax_arena_create(&cfg);
    AX_TEST_ASSERT(arena != NULL);

    void *p1 = ax_alloc_aligned(arena, 10u, 8u);
    void *p2 = ax_alloc_aligned(arena, 10u, 64u);
    AX_TEST_ASSERT(p1 != NULL && p2 != NULL);

    ax_stats_t stats;
    AX_TEST_ASSERT(ax_arena_get_stats(arena, &stats));
    AX_TEST_ASSERT(stats.live_requested_bytes == 20u);
    AX_TEST_ASSERT(stats.live_alloc_count == 2u);
    AX_TEST_ASSERT(stats.alloc_count == 2u);
    AX_TEST_ASSERT(stats.canary_overhead_bytes > 0u);
    AX_TEST_ASSERT(stats.total_used_bytes ==
                   stats.live_requested_bytes +
                       stats.alignment_waste_bytes +
                       stats.canary_overhead_bytes);
    AX_TEST_ASSERT(stats.utilization_ratio > 0.0 && stats.utilization_ratio <= 1.0);
    AX_TEST_ASSERT(stats.internal_fragmentation_ratio > 0.0 &&
                   stats.internal_fragmentation_ratio <= 1.0);

    ax_arena_destroy(arena);
}

int main(void) {
    AX_RUN_TEST(test_fixed_chunk_growth_and_oversized);
    AX_RUN_TEST(test_geometric_growth_and_caps);
    AX_RUN_TEST(test_checkpoints_and_multichunk_rewind);
    AX_RUN_TEST(test_canary_guards_detect_underflow_and_overflow);
    AX_RUN_TEST(test_statistics_and_fragmentation_metrics);
    AX_TEST_SUMMARY("test_arena_advanced");
}
