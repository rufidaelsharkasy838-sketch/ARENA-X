#include "arena_x.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#endif

static volatile uint64_t g_bench_sink = 0u;

static double bench_now_seconds(void) {
#ifdef _WIN32
    static LARGE_INTEGER freq;
    static int initialized = 0;
    if (!initialized) {
        QueryPerformanceFrequency(&freq);
        initialized = 1;
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (double)now.QuadPart / (double)freq.QuadPart;
#else
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec + ((double)ts.tv_nsec * 1e-9);
#endif
}

typedef enum bench_strategy {
    STRAT_MALLOC_FREE = 0,
    STRAT_ARENA_FIXED_BUF,
    STRAT_ARENA_GROWTH_FIXED,
    STRAT_ARENA_GROWTH_GEOM,
    STRAT_ARENA_DIAGNOSTIC,
    STRAT_COUNT
} bench_strategy_t;

static const char *strategy_name(bench_strategy_t s) {
    switch (s) {
    case STRAT_MALLOC_FREE:
        return "malloc_free";
    case STRAT_ARENA_FIXED_BUF:
        return "arena_fixed_buffer";
    case STRAT_ARENA_GROWTH_FIXED:
        return "arena_growth_fixed";
    case STRAT_ARENA_GROWTH_GEOM:
        return "arena_growth_geometric";
    case STRAT_ARENA_DIAGNOSTIC:
        return "arena_canaries_poison";
    default:
        return "unknown";
    }
}

typedef struct bench_result {
    const char *workload;
    const char *strategy;
    size_t total_allocs;
    double elapsed_ms;
    double ns_per_alloc;
    double m_allocs_per_sec;
    size_t peak_reserved_bytes;
    size_t peak_used_bytes;
} bench_result_t;

static ax_arena_t *create_strategy_arena(bench_strategy_t s, size_t fixed_buf_cap) {
    ax_config_t cfg = ax_config_default();
    switch (s) {
    case STRAT_ARENA_FIXED_BUF:
        cfg.initial_capacity = fixed_buf_cap;
        cfg.growth_policy = AX_GROWTH_NONE;
        break;
    case STRAT_ARENA_GROWTH_FIXED:
        cfg.initial_capacity = 64u * 1024u;
        cfg.growth_policy = AX_GROWTH_FIXED;
        break;
    case STRAT_ARENA_GROWTH_GEOM:
        cfg.initial_capacity = 4096u;
        cfg.growth_policy = AX_GROWTH_GEOMETRIC;
        cfg.growth_factor_num = 2u;
        cfg.growth_factor_den = 1u;
        break;
    case STRAT_ARENA_DIAGNOSTIC:
        cfg.initial_capacity = 4096u;
        cfg.growth_policy = AX_GROWTH_GEOMETRIC;
        cfg.growth_factor_num = 2u;
        cfg.growth_factor_den = 1u;
        cfg.flags = AX_FLAG_CANARIES | AX_FLAG_POISON;
        break;
    default:
        return NULL;
    }
    return ax_arena_create(&cfg);
}

static void touch_mem(void *ptr, size_t size, size_t idx) {
    uint8_t *p = (uint8_t *)ptr;
    p[0] = (uint8_t)(idx & 0xFFu);
    if (size > 1u) {
        p[size - 1u] = (uint8_t)((idx >> 8u) & 0xFFu);
    }
    g_bench_sink += (uint64_t)p[0];
}

static bench_result_t run_small_uniform(bench_strategy_t s) {
    const size_t n = 50000u;
    const size_t sz = 64u;
    const int runs = 5;
    double best_sec = 1e30;
    size_t peak_res = 0u;
    size_t peak_used = 0u;

    void **ptrs = (void **)malloc(n * sizeof(void *));
    if (ptrs == NULL) {
        fprintf(stderr, "OOM allocating pointer table\n");
        exit(EXIT_FAILURE);
    }

    for (int r = 0; r <= runs; ++r) {
        double t0 = bench_now_seconds();
        if (s == STRAT_MALLOC_FREE) {
            for (size_t i = 0u; i < n; ++i) {
                ptrs[i] = malloc(sz);
                if (ptrs[i] == NULL) {
                    exit(EXIT_FAILURE);
                }
                touch_mem(ptrs[i], sz, i);
            }
            for (size_t i = 0u; i < n; ++i) {
                free(ptrs[i]);
            }
            peak_res = n * sz;
            peak_used = n * sz;
        } else {
            ax_arena_t *arena = create_strategy_arena(s, n * 80u);
            if (arena == NULL) {
                exit(EXIT_FAILURE);
            }
            for (size_t i = 0u; i < n; ++i) {
                void *p = ax_alloc(arena, sz);
                if (p == NULL) {
                    exit(EXIT_FAILURE);
                }
                touch_mem(p, sz, i);
            }
            ax_stats_t st;
            ax_arena_get_stats(arena, &st);
            peak_res = st.peak_reserved_bytes;
            peak_used = st.peak_used_bytes;
            ax_arena_destroy(arena);
        }
        double dt = bench_now_seconds() - t0;
        if (r > 0 && dt < best_sec) {
            best_sec = dt;
        }
    }

    free(ptrs);

    bench_result_t res;
    res.workload = "small_uniform_64B_x50k";
    res.strategy = strategy_name(s);
    res.total_allocs = n;
    res.elapsed_ms = best_sec * 1000.0;
    res.ns_per_alloc = (best_sec * 1e9) / (double)n;
    res.m_allocs_per_sec = ((double)n / best_sec) / 1e6;
    res.peak_reserved_bytes = peak_res;
    res.peak_used_bytes = peak_used;
    return res;
}

static bench_result_t run_mixed_sizes(bench_strategy_t s) {
    const size_t n = 30000u;
    const size_t sizes[5] = {16u, 48u, 128u, 512u, 2048u};
    const int runs = 5;
    double best_sec = 1e30;
    size_t peak_res = 0u;
    size_t peak_used = 0u;

    void **ptrs = (void **)malloc(n * sizeof(void *));
    if (ptrs == NULL) {
        exit(EXIT_FAILURE);
    }

    for (int r = 0; r <= runs; ++r) {
        size_t req_sum = 0u;
        double t0 = bench_now_seconds();
        if (s == STRAT_MALLOC_FREE) {
            for (size_t i = 0u; i < n; ++i) {
                size_t sz = sizes[i % 5u];
                req_sum += sz;
                ptrs[i] = malloc(sz);
                if (ptrs[i] == NULL) {
                    exit(EXIT_FAILURE);
                }
                touch_mem(ptrs[i], sz, i);
            }
            for (size_t i = 0u; i < n; ++i) {
                free(ptrs[i]);
            }
            peak_res = req_sum;
            peak_used = req_sum;
        } else {
            ax_arena_t *arena = create_strategy_arena(s, 18u * 1024u * 1024u);
            if (arena == NULL) {
                exit(EXIT_FAILURE);
            }
            for (size_t i = 0u; i < n; ++i) {
                size_t sz = sizes[i % 5u];
                void *p = ax_alloc(arena, sz);
                if (p == NULL) {
                    exit(EXIT_FAILURE);
                }
                touch_mem(p, sz, i);
            }
            ax_stats_t st;
            ax_arena_get_stats(arena, &st);
            peak_res = st.peak_reserved_bytes;
            peak_used = st.peak_used_bytes;
            ax_arena_destroy(arena);
        }
        double dt = bench_now_seconds() - t0;
        if (r > 0 && dt < best_sec) {
            best_sec = dt;
        }
    }

    free(ptrs);

    bench_result_t res;
    res.workload = "mixed_sizes_16_to_2048B_x30k";
    res.strategy = strategy_name(s);
    res.total_allocs = n;
    res.elapsed_ms = best_sec * 1000.0;
    res.ns_per_alloc = (best_sec * 1e9) / (double)n;
    res.m_allocs_per_sec = ((double)n / best_sec) / 1e6;
    res.peak_reserved_bytes = peak_res;
    res.peak_used_bytes = peak_used;
    return res;
}

static bench_result_t run_frame_reset_loop(bench_strategy_t s) {
    const size_t frames = 200u;
    const size_t per_frame = 1000u;
    const size_t total_allocs = frames * per_frame;
    const size_t sz = 64u;
    const int runs = 5;
    double best_sec = 1e30;
    size_t peak_res = 0u;
    size_t peak_used = 0u;

    void **ptrs = (void **)malloc(per_frame * sizeof(void *));
    if (ptrs == NULL) {
        exit(EXIT_FAILURE);
    }

    for (int r = 0; r <= runs; ++r) {
        double t0 = bench_now_seconds();
        if (s == STRAT_MALLOC_FREE) {
            for (size_t f = 0u; f < frames; ++f) {
                for (size_t i = 0u; i < per_frame; ++i) {
                    ptrs[i] = malloc(sz);
                    if (ptrs[i] == NULL) {
                        exit(EXIT_FAILURE);
                    }
                    touch_mem(ptrs[i], sz, i);
                }
                for (size_t i = 0u; i < per_frame; ++i) {
                    free(ptrs[i]);
                }
            }
            peak_res = per_frame * sz;
            peak_used = per_frame * sz;
        } else {
            ax_arena_t *arena = create_strategy_arena(s, per_frame * 80u);
            if (arena == NULL) {
                exit(EXIT_FAILURE);
            }
            for (size_t f = 0u; f < frames; ++f) {
                for (size_t i = 0u; i < per_frame; ++i) {
                    void *p = ax_alloc(arena, sz);
                    if (p == NULL) {
                        exit(EXIT_FAILURE);
                    }
                    touch_mem(p, sz, i);
                }
                ax_arena_reset(arena, AX_RESET_KEEP_CHUNKS);
            }
            ax_stats_t st;
            ax_arena_get_stats(arena, &st);
            peak_res = st.peak_reserved_bytes;
            peak_used = st.peak_used_bytes;
            ax_arena_destroy(arena);
        }
        double dt = bench_now_seconds() - t0;
        if (r > 0 && dt < best_sec) {
            best_sec = dt;
        }
    }

    free(ptrs);

    bench_result_t res;
    res.workload = "frame_reset_200x1000_64B";
    res.strategy = strategy_name(s);
    res.total_allocs = total_allocs;
    res.elapsed_ms = best_sec * 1000.0;
    res.ns_per_alloc = (best_sec * 1e9) / (double)total_allocs;
    res.m_allocs_per_sec = ((double)total_allocs / best_sec) / 1e6;
    res.peak_reserved_bytes = peak_res;
    res.peak_used_bytes = peak_used;
    return res;
}

static bench_result_t run_checkpoint_rewind(bench_strategy_t s) {
    const size_t bursts = 500u;
    const size_t per_burst = 500u;
    const size_t total_allocs = bursts * per_burst;
    const size_t sz = 128u;
    const int runs = 5;
    double best_sec = 1e30;
    size_t peak_res = 0u;
    size_t peak_used = 0u;

    void **ptrs = (void **)malloc(per_burst * sizeof(void *));
    if (ptrs == NULL) {
        exit(EXIT_FAILURE);
    }

    for (int r = 0; r <= runs; ++r) {
        double t0 = bench_now_seconds();
        if (s == STRAT_MALLOC_FREE) {
            void *keep = malloc(256u);
            touch_mem(keep, 256u, 1u);
            for (size_t b = 0u; b < bursts; ++b) {
                for (size_t i = 0u; i < per_burst; ++i) {
                    ptrs[i] = malloc(sz);
                    if (ptrs[i] == NULL) {
                        exit(EXIT_FAILURE);
                    }
                    touch_mem(ptrs[i], sz, i);
                }
                for (size_t i = 0u; i < per_burst; ++i) {
                    free(ptrs[i]);
                }
            }
            free(keep);
            peak_res = per_burst * sz + 256u;
            peak_used = per_burst * sz + 256u;
        } else {
            ax_arena_t *arena = create_strategy_arena(s, per_burst * 160u + 1024u);
            if (arena == NULL) {
                exit(EXIT_FAILURE);
            }
            void *keep = ax_alloc(arena, 256u);
            touch_mem(keep, 256u, 1u);
            ax_checkpoint_t cp = ax_arena_mark(arena);
            for (size_t b = 0u; b < bursts; ++b) {
                for (size_t i = 0u; i < per_burst; ++i) {
                    void *p = ax_alloc(arena, sz);
                    if (p == NULL) {
                        exit(EXIT_FAILURE);
                    }
                    touch_mem(p, sz, i);
                }
                ax_arena_rewind(arena, cp);
            }
            ax_stats_t st;
            ax_arena_get_stats(arena, &st);
            peak_res = st.peak_reserved_bytes;
            peak_used = st.peak_used_bytes;
            ax_arena_destroy(arena);
        }
        double dt = bench_now_seconds() - t0;
        if (r > 0 && dt < best_sec) {
            best_sec = dt;
        }
    }

    free(ptrs);

    bench_result_t res;
    res.workload = "checkpoint_rewind_500x500_128B";
    res.strategy = strategy_name(s);
    res.total_allocs = total_allocs;
    res.elapsed_ms = best_sec * 1000.0;
    res.ns_per_alloc = (best_sec * 1e9) / (double)total_allocs;
    res.m_allocs_per_sec = ((double)total_allocs / best_sec) / 1e6;
    res.peak_reserved_bytes = peak_res;
    res.peak_used_bytes = peak_used;
    return res;
}

int main(int argc, char **argv) {
    const char *csv_path = "benchmarks/results/benchmark_results.csv";
    for (int i = 1; i + 1 < argc; ++i) {
        if (strcmp(argv[i], "--out") == 0) {
            csv_path = argv[i + 1];
        }
    }

    bench_result_t results[4 * STRAT_COUNT];
    size_t count = 0u;

    for (int s = 0; s < STRAT_COUNT; ++s) {
        results[count++] = run_small_uniform((bench_strategy_t)s);
    }
    for (int s = 0; s < STRAT_COUNT; ++s) {
        results[count++] = run_mixed_sizes((bench_strategy_t)s);
    }
    for (int s = 0; s < STRAT_COUNT; ++s) {
        results[count++] = run_frame_reset_loop((bench_strategy_t)s);
    }
    for (int s = 0; s < STRAT_COUNT; ++s) {
        results[count++] = run_checkpoint_rewind((bench_strategy_t)s);
    }

    printf("%-30s | %-22s | %10s | %10s | %12s | %12s\n",
           "Workload", "Strategy", "Time (ms)", "ns/alloc", "M allocs/s", "Peak Used B");
    printf("-------------------------------+------------------------+------------+------------+--------------+-------------\n");
    for (size_t i = 0u; i < count; ++i) {
        printf("%-30s | %-22s | %10.4f | %10.2f | %12.2f | %12zu\n",
               results[i].workload,
               results[i].strategy,
               results[i].elapsed_ms,
               results[i].ns_per_alloc,
               results[i].m_allocs_per_sec,
               results[i].peak_used_bytes);
    }

    FILE *fp = fopen(csv_path, "w");
    if (fp == NULL) {
        fprintf(stderr, "Warning: could not open CSV output path '%s'\n", csv_path);
        return EXIT_FAILURE;
    }

    fprintf(fp, "workload,strategy,total_allocs,elapsed_ms,ns_per_alloc,m_allocs_per_sec,peak_reserved_bytes,peak_used_bytes\n");
    for (size_t i = 0u; i < count; ++i) {
        fprintf(fp, "%s,%s,%zu,%.6f,%.3f,%.3f,%zu,%zu\n",
                results[i].workload,
                results[i].strategy,
                results[i].total_allocs,
                results[i].elapsed_ms,
                results[i].ns_per_alloc,
                results[i].m_allocs_per_sec,
                results[i].peak_reserved_bytes,
                results[i].peak_used_bytes);
    }
    fclose(fp);

    printf("\nSaved CSV results to: %s (sink=%llu)\n",
           csv_path, (unsigned long long)g_bench_sink);
    return EXIT_SUCCESS;
}
