#include "app.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void ax_init_text_input(ax_gui_text_input_t *input, const char *initial) {
    memset(input, 0, sizeof(*input));
    if (initial != NULL) {
        size_t len = strlen(initial);
        if (len >= sizeof(input->text)) {
            len = sizeof(input->text) - 1u;
        }
        memcpy(input->text, initial, len);
        input->text[len] = '\0';
        input->len = len;
    }
}

const char *ax_app_resolve_bench_csv_path(void) {
    static const char *candidates[] = {
        "benchmarks/results/benchmark_results.csv",
        "../benchmarks/results/benchmark_results.csv",
        "../../benchmarks/results/benchmark_results.csv"
    };
    for (size_t i = 0u; i < sizeof(candidates) / sizeof(candidates[0]); ++i) {
        if (ax_platform_file_exists(candidates[i])) {
            return candidates[i];
        }
    }
    return "benchmarks/results/benchmark_results.csv";
}

static const char *ax_find_bench_executable(void) {
    static const char *candidates[] = {
        "build/bench_arena.exe",
        "build/Release/bench_arena.exe",
        "bench_arena.exe",
        "./bench_arena.exe",
        "../build/bench_arena.exe"
    };
    for (size_t i = 0u; i < sizeof(candidates) / sizeof(candidates[0]); ++i) {
        if (ax_platform_file_exists(candidates[i])) {
            return candidates[i];
        }
    }
    return NULL;
}

void ax_app_set_toast(ax_app_state_t *app, const char *msg, bool is_error) {
    if (app == NULL || msg == NULL) {
        return;
    }
    snprintf(app->toast_msg, sizeof(app->toast_msg), "%s", msg);
    app->toast_is_error = is_error;
    app->toast_timer = 4.0;
}

void ax_app_log_event(ax_app_state_t *app, const char *kind, const char *detail, ax_error_t err) {
    if (app == NULL) {
        return;
    }
    if (app->event_count == AX_GUI_MAX_EVENTS) {
        memmove(&app->events[1], &app->events[0], (AX_GUI_MAX_EVENTS - 1u) * sizeof(ax_ui_event_t));
    } else {
        memmove(&app->events[1], &app->events[0], app->event_count * sizeof(ax_ui_event_t));
        app->event_count += 1u;
    }

    ax_ui_event_t *ev = &app->events[0];
    memset(ev, 0, sizeof(*ev));
    ev->seq = ++app->next_event_seq;
    snprintf(ev->kind, sizeof(ev->kind), "%s", kind != NULL ? kind : "EVENT");
    snprintf(ev->detail, sizeof(ev->detail), "%s", detail != NULL ? detail : "");
    ev->error = err;
    ev->is_error = (err != AX_OK);
}

void ax_app_init(ax_app_state_t *app) {
    if (app == NULL) {
        return;
    }
    memset(app, 0, sizeof(*app));
    app->current_screen = AX_SCREEN_DASHBOARD;

    app->draft_cfg = ax_config_default();
    app->draft_cfg.initial_capacity = 4096u;
    app->draft_cfg.growth_policy = AX_GROWTH_GEOMETRIC;
    app->draft_cfg.flags = AX_FLAG_POISON | AX_FLAG_CANARIES;

    ax_init_text_input(&app->custom_cap_input, "4096");
    ax_init_text_input(&app->sim_size_input, "128");
    ax_init_text_input(&app->sim_align_input, "16");
    app->sim_selected_align = 16u;

    ax_init_text_input(&app->align_size_input, "64");
    ax_init_text_input(&app->align_custom_input, "32");
    app->align_lab_selected = 32u;
    app->align_pre_misalign = true;

    snprintf(app->bench_csv_path, sizeof(app->bench_csv_path), "%s", ax_app_resolve_bench_csv_path());
    if (!ax_app_load_benchmark_csv(app, app->bench_csv_path)) {
        snprintf(app->bench_status, sizeof(app->bench_status),
                 "No CSV loaded yet. Click 'Run Live Benchmarks' to generate results.");
    }

    ax_app_create_arena(app, &app->draft_cfg);
    ax_app_set_toast(app, "ARENA-X Studio initialized with live C17 arena engine.", false);
}

void ax_app_shutdown(ax_app_state_t *app) {
    if (app == NULL) {
        return;
    }
    ax_platform_close_process(&app->bench_proc);
    if (app->arena != NULL) {
        ax_arena_destroy(app->arena);
        app->arena = NULL;
    }
}

void ax_app_update(ax_app_state_t *app, float dt) {
    if (app == NULL) {
        return;
    }

    if (app->toast_timer > 0.0) {
        app->toast_timer -= (double)dt;
        if (app->toast_timer < 0.0) {
            app->toast_timer = 0.0;
        }
    }

    if (app->bench_running) {
        bool finished = false;
        int exit_code = 0;
        if (ax_platform_poll_process(&app->bench_proc, &finished, &exit_code) && finished) {
            app->bench_running = false;
            if (exit_code == 0 && ax_app_load_benchmark_csv(app, app->bench_csv_path)) {
                snprintf(app->bench_status, sizeof(app->bench_status),
                         "Live benchmarks finished (%zu rows loaded from CSV).", app->bench_row_count);
                ax_app_log_event(app, "BENCHMARK", "Completed live benchmark suite & reloaded CSV.", AX_OK);
                ax_app_set_toast(app, "Live benchmarks finished and CSV updated.", false);
            } else {
                snprintf(app->bench_status, sizeof(app->bench_status),
                         "Benchmark process exited with code %d.", exit_code);
                ax_app_log_event(app, "BENCHMARK", app->bench_status, AX_ERR_OUT_OF_MEMORY);
                ax_app_set_toast(app, "Benchmark run failed.", true);
            }
        }
    }

    float target_used = 0.0f;
    float target_frag = 0.0f;
    if (app->arena != NULL) {
        ax_stats_t st;
        if (ax_arena_get_stats(app->arena, &st)) {
            if (st.total_reserved_bytes > 0u) {
                target_used = (float)st.total_used_bytes / (float)st.total_reserved_bytes;
            }
            target_frag = (float)st.internal_fragmentation_ratio;
        }
    }

    float blend = dt * 8.0f;
    if (blend > 1.0f) {
        blend = 1.0f;
    }
    app->anim_used_ratio += (target_used - app->anim_used_ratio) * blend;
    app->anim_frag_ratio += (target_frag - app->anim_frag_ratio) * blend;
}

bool ax_app_create_arena(ax_app_state_t *app, const ax_config_t *cfg) {
    if (app == NULL || cfg == NULL) {
        return false;
    }

    ax_arena_t *created = ax_arena_create(cfg);
    if (created == NULL) {
        ax_app_log_event(app, "CREATE_FAIL", "Invalid configuration or out of memory.", AX_ERR_INVALID_ARG);
        ax_app_set_toast(app, "Failed to create arena: check capacity/growth factor.", true);
        return false;
    }

    if (app->arena != NULL) {
        ax_arena_destroy(app->arena);
    }
    app->arena = created;
    app->using_static_buffer = false;
    app->alloc_history_count = 0u;
    app->has_last_alloc = false;
    app->align_history_count = 0u;
    app->checkpoint_count = 0u;
    app->has_canary_report = false;
    app->checkpoint_status[0] = '\0';

    char msg[128];
    snprintf(msg, sizeof(msg), "Created %s arena (init=%zu B, flags=0x%X)",
             ax_growth_policy_string(cfg->growth_policy),
             cfg->initial_capacity,
             cfg->flags);
    ax_app_log_event(app, "CREATE", msg, AX_OK);
    ax_app_set_toast(app, msg, false);
    return true;
}

bool ax_app_create_static_arena(ax_app_state_t *app, uint32_t flags) {
    if (app == NULL) {
        return false;
    }

    ax_arena_t *created = ax_arena_create_with_buffer(
        app->static_backing,
        sizeof(app->static_backing),
        flags
    );
    if (created == NULL) {
        ax_app_log_event(app, "CREATE_FAIL", "Failed to attach static backing buffer.", AX_ERR_INVALID_ARG);
        ax_app_set_toast(app, "Static buffer arena creation failed.", true);
        return false;
    }

    if (app->arena != NULL) {
        ax_arena_destroy(app->arena);
    }
    app->arena = created;
    app->using_static_buffer = true;
    app->alloc_history_count = 0u;
    app->has_last_alloc = false;
    app->align_history_count = 0u;
    app->checkpoint_count = 0u;
    app->has_canary_report = false;
    app->checkpoint_status[0] = '\0';

    ax_app_log_event(app, "CREATE_BUF", "Attached 2048 B static buffer (AX_GROWTH_NONE).", AX_OK);
    ax_app_set_toast(app, "Created 2048 B external buffer-backed arena.", false);
    return true;
}

bool ax_app_reset_arena(ax_app_state_t *app, ax_reset_mode_t mode) {
    if (app == NULL || app->arena == NULL) {
        ax_app_set_toast(app, "No active arena to reset.", true);
        return false;
    }

    bool ok = ax_arena_reset(app->arena, mode);
    ax_error_t err = ax_arena_last_error(app->arena);
    if (!ok) {
        ax_app_log_event(app, "RESET_FAIL", ax_error_string(err), err);
        ax_app_set_toast(app, "Arena reset failed.", true);
        return false;
    }

    app->has_canary_report = false;
    char msg[128];
    snprintf(msg, sizeof(msg), "Reset (%s) -> gen %llu",
             mode == AX_RESET_KEEP_CHUNKS ? "KEEP_CHUNKS" : "RELEASE_CHUNKS",
             (unsigned long long)ax_arena_generation(app->arena));
    ax_app_log_event(app, "RESET", msg, AX_OK);
    ax_app_set_toast(app, msg, false);
    return true;
}

void ax_app_destroy_arena(ax_app_state_t *app) {
    if (app == NULL || app->arena == NULL) {
        ax_app_set_toast(app, "No active arena to destroy.", true);
        return;
    }
    ax_arena_destroy(app->arena);
    app->arena = NULL;
    app->using_static_buffer = false;
    app->checkpoint_count = 0u;
    app->has_canary_report = false;
    ax_app_log_event(app, "DESTROY", "Destroyed active arena and released owned chunks.", AX_OK);
    ax_app_set_toast(app, "Active arena destroyed.", false);
}

bool ax_app_simulate_alloc(ax_app_state_t *app, size_t size, size_t align, bool zero_init) {
    if (app == NULL) {
        return false;
    }
    if (app->arena == NULL) {
        ax_app_log_event(app, "ALLOC_FAIL", "No active arena.", AX_ERR_INVALID_ARG);
        ax_app_set_toast(app, "Create an arena first.", true);
        return false;
    }

    ax_stats_t before;
    ax_arena_get_stats(app->arena, &before);

    void *ptr = zero_init
                    ? ax_alloc_zero_aligned(app->arena, size, align)
                    : ax_alloc_aligned(app->arena, size, align);

    ax_error_t err = ax_arena_last_error(app->arena);
    ax_stats_t after;
    ax_arena_get_stats(app->arena, &after);

    size_t chunk_idx = 0u;
    size_t total_chunks = ax_arena_chunk_count(app->arena);
    for (size_t i = 0u; i < total_chunks; ++i) {
        ax_chunk_info_t info;
        if (ax_arena_get_chunk_info(app->arena, i, &info) && info.is_current) {
            chunk_idx = i;
            break;
        }
    }

    ax_alloc_entry_t entry;
    entry.address = (uintptr_t)ptr;
    entry.size = size;
    entry.align = align;
    entry.chunk_index = chunk_idx;
    entry.total_delta = after.total_used_bytes >= before.total_used_bytes
                            ? (after.total_used_bytes - before.total_used_bytes)
                            : 0u;
    entry.zeroed = zero_init;
    entry.success = (ptr != NULL);
    entry.error = err;

    app->last_alloc = entry;
    app->has_last_alloc = true;

    if (app->alloc_history_count == AX_GUI_MAX_ALLOC_LOG) {
        memmove(&app->alloc_history[1], &app->alloc_history[0],
                (AX_GUI_MAX_ALLOC_LOG - 1u) * sizeof(ax_alloc_entry_t));
    } else {
        memmove(&app->alloc_history[1], &app->alloc_history[0],
                app->alloc_history_count * sizeof(ax_alloc_entry_t));
        app->alloc_history_count += 1u;
    }
    app->alloc_history[0] = entry;

    char msg[128];
    if (ptr != NULL) {
        snprintf(msg, sizeof(msg), "%s %zu B (align %zu) -> 0x%llX [chunk %zu]",
                 zero_init ? "ZERO_ALLOC" : "ALLOC",
                 size, align,
                 (unsigned long long)(uintptr_t)ptr,
                 chunk_idx);
        ax_app_log_event(app, zero_init ? "ALLOC_ZERO" : "ALLOC", msg, AX_OK);
        ax_app_set_toast(app, "Allocation succeeded.", false);
        return true;
    }

    snprintf(msg, sizeof(msg), "Alloc(%zu, align=%zu) failed: %s",
             size, align, ax_error_string(err));
    ax_app_log_event(app, "ALLOC_FAIL", msg, err);
    ax_app_set_toast(app, msg, true);
    return false;
}

bool ax_app_run_alignment_probe(ax_app_state_t *app, size_t size, size_t align, bool pre_misalign) {
    if (app == NULL || app->arena == NULL) {
        ax_app_set_toast(app, "No active arena for alignment probe.", true);
        return false;
    }

    if (pre_misalign) {
        (void)ax_alloc_aligned(app->arena, 1u, 1u);
    }

    ax_stats_t before;
    ax_arena_get_stats(app->arena, &before);

    void *ptr = ax_alloc_aligned(app->arena, size, align);
    ax_error_t err = ax_arena_last_error(app->arena);

    ax_stats_t after;
    ax_arena_get_stats(app->arena, &after);

    ax_align_entry_t entry;
    entry.address = (uintptr_t)ptr;
    entry.requested_size = size;
    entry.alignment = align;
    entry.padding_bytes = after.alignment_waste_bytes >= before.alignment_waste_bytes
                              ? (after.alignment_waste_bytes - before.alignment_waste_bytes)
                              : 0u;
    entry.success = (ptr != NULL);
    entry.aligned_ok = (ptr != NULL) && (align != 0u) && (((uintptr_t)ptr % (uintptr_t)align) == 0u);
    entry.error = err;

    if (app->align_history_count == AX_GUI_MAX_ALIGN_LOG) {
        memmove(&app->align_history[1], &app->align_history[0],
                (AX_GUI_MAX_ALIGN_LOG - 1u) * sizeof(ax_align_entry_t));
    } else {
        memmove(&app->align_history[1], &app->align_history[0],
                app->align_history_count * sizeof(ax_align_entry_t));
        app->align_history_count += 1u;
    }
    app->align_history[0] = entry;

    char msg[128];
    if (ptr != NULL) {
        snprintf(msg, sizeof(msg), "Probe %zu B @ align %zu -> 0x%llX (pad %zu B)",
                 size, align, (unsigned long long)(uintptr_t)ptr, entry.padding_bytes);
        ax_app_log_event(app, "ALIGN_PROBE", msg, AX_OK);
        ax_app_set_toast(app, msg, false);
        return true;
    }

    snprintf(msg, sizeof(msg), "Probe(%zu, align=%zu) rejected: %s",
             size, align, ax_error_string(err));
    ax_app_log_event(app, "ALIGN_ERR", msg, err);
    ax_app_set_toast(app, msg, true);
    return false;
}

bool ax_app_create_checkpoint(ax_app_state_t *app) {
    if (app == NULL || app->arena == NULL) {
        ax_app_set_toast(app, "No active arena for checkpoint.", true);
        return false;
    }

    ax_checkpoint_t cp = ax_arena_mark(app->arena);
    if (!cp.valid) {
        snprintf(app->checkpoint_status, sizeof(app->checkpoint_status),
                 "Failed to create checkpoint.");
        app->checkpoint_status_err = true;
        return false;
    }

    ax_stats_t st;
    ax_arena_get_stats(app->arena, &st);

    if (app->checkpoint_count == AX_GUI_MAX_CHECKPOINTS) {
        memmove(&app->checkpoints[0], &app->checkpoints[1],
                (AX_GUI_MAX_CHECKPOINTS - 1u) * sizeof(ax_saved_checkpoint_t));
        app->checkpoint_count -= 1u;
    }

    ax_saved_checkpoint_t *slot = &app->checkpoints[app->checkpoint_count++];
    snprintf(slot->label, sizeof(slot->label), "CP-%llu",
             (unsigned long long)(++app->next_checkpoint_id));
    slot->cp = cp;
    slot->used_at_mark = st.total_used_bytes;

    snprintf(app->checkpoint_status, sizeof(app->checkpoint_status),
             "Created %s at chunk %zu, offset %zu (gen %llu).",
             slot->label, cp.chunk_index, cp.chunk_used, (unsigned long long)cp.generation);
    app->checkpoint_status_err = false;
    ax_app_log_event(app, "MARK", app->checkpoint_status, AX_OK);
    ax_app_set_toast(app, app->checkpoint_status, false);
    return true;
}

bool ax_app_rewind_checkpoint(ax_app_state_t *app, size_t index) {
    if (app == NULL || app->arena == NULL || index >= app->checkpoint_count) {
        return false;
    }

    ax_saved_checkpoint_t *slot = &app->checkpoints[index];
    bool ok = ax_arena_rewind(app->arena, slot->cp);
    ax_error_t err = ax_arena_last_error(app->arena);

    if (ok) {
        snprintf(app->checkpoint_status, sizeof(app->checkpoint_status),
                 "Rewound to %s (chunk %zu, offset %zu).",
                 slot->label, slot->cp.chunk_index, slot->cp.chunk_used);
        app->checkpoint_status_err = false;
        ax_app_log_event(app, "REWIND", app->checkpoint_status, AX_OK);
        ax_app_set_toast(app, app->checkpoint_status, false);
        return true;
    }

    snprintf(app->checkpoint_status, sizeof(app->checkpoint_status),
             "Rewind to %s rejected: %s", slot->label, ax_error_string(err));
    app->checkpoint_status_err = true;
    ax_app_log_event(app, "REWIND_ERR", app->checkpoint_status, err);
    ax_app_set_toast(app, app->checkpoint_status, true);
    return false;
}

bool ax_app_verify_canaries(ax_app_state_t *app) {
    if (app == NULL || app->arena == NULL) {
        ax_app_set_toast(app, "No active arena to verify.", true);
        return false;
    }

    ax_canary_report_t report;
    bool ok = ax_arena_verify_canaries(app->arena, &report);
    app->last_canary_report = report;
    app->has_canary_report = true;

    char msg[128];
    if (ok) {
        snprintf(msg, sizeof(msg), "Canary check passed (%zu allocations verified).",
                 report.checked_allocs);
        ax_app_log_event(app, "CANARY_OK", msg, AX_OK);
        ax_app_set_toast(app, msg, false);
    } else {
        snprintf(msg, sizeof(msg),
                 "Canary corruption! bad=%zu (chunk %zu @ +%zu)",
                 report.corrupted_allocs, report.first_bad_chunk, report.first_bad_offset);
        ax_app_log_event(app, "CANARY_FAIL", msg, AX_ERR_CANARY_CORRUPTED);
        ax_app_set_toast(app, msg, true);
    }
    return ok;
}

bool ax_app_run_sandbox_canary_selftest(ax_app_state_t *app) {
    if (app == NULL) {
        return false;
    }

    ax_config_t cfg = ax_config_default();
    cfg.initial_capacity = 512u;
    cfg.growth_policy = AX_GROWTH_NONE;
    cfg.flags = AX_FLAG_CANARIES | AX_FLAG_POISON;

    ax_arena_t *sandbox = ax_arena_create(&cfg);
    if (sandbox == NULL) {
        return false;
    }

    uint8_t *buf = (uint8_t *)ax_alloc_aligned(sandbox, 32u, 16u);
    bool detected = false;
    ax_canary_report_t rep;
    memset(&rep, 0, sizeof(rep));

    if (buf != NULL) {
        buf[32] = 0xAAu; /* Deliberate 1-byte overflow in isolated disposable sandbox */
        detected = !ax_arena_verify_canaries(sandbox, &rep);
    }
    ax_arena_destroy(sandbox);

    app->has_sandbox_canary_msg = true;
    if (detected) {
        snprintf(app->sandbox_canary_msg, sizeof(app->sandbox_canary_msg),
                 "Isolated sandbox test PASSED: 1-byte tail overflow detected (corrupted=%zu).",
                 rep.corrupted_allocs);
        ax_app_log_event(app, "SELFTEST", app->sandbox_canary_msg, AX_OK);
        ax_app_set_toast(app, "Isolated canary self-test caught 1-byte overflow.", false);
        return true;
    }

    snprintf(app->sandbox_canary_msg, sizeof(app->sandbox_canary_msg),
             "Isolated sandbox self-test did not detect overflow.");
    ax_app_log_event(app, "SELFTEST_ERR", app->sandbox_canary_msg, AX_ERR_CANARY_CORRUPTED);
    return false;
}

bool ax_app_load_benchmark_csv(ax_app_state_t *app, const char *path) {
    if (app == NULL || path == NULL) {
        return false;
    }

    FILE *fp = fopen(path, "r");
    if (fp == NULL) {
        return false;
    }

    char line[512];
    if (fgets(line, (int)sizeof(line), fp) == NULL) {
        fclose(fp);
        return false;
    }

    size_t count = 0u;
    while (count < AX_GUI_MAX_BENCH_ROWS && fgets(line, (int)sizeof(line), fp) != NULL) {
        ax_bench_row_t row;
        memset(&row, 0, sizeof(row));
        unsigned long long total_allocs = 0ULL;
        unsigned long long peak_res = 0ULL;
        unsigned long long peak_used = 0ULL;
        int parsed = sscanf(
            line,
            "%47[^,],%31[^,],%llu,%lf,%lf,%lf,%llu,%llu",
            row.workload,
            row.strategy,
            &total_allocs,
            &row.elapsed_ms,
            &row.ns_per_alloc,
            &row.m_allocs_per_sec,
            &peak_res,
            &peak_used
        );
        if (parsed == 8) {
            row.total_allocs = (size_t)total_allocs;
            row.peak_reserved_bytes = (size_t)peak_res;
            row.peak_used_bytes = (size_t)peak_used;
            app->bench_rows[count++] = row;
        }
    }

    fclose(fp);
    app->bench_row_count = count;
    if (count > 0u) {
        snprintf(app->bench_csv_path, sizeof(app->bench_csv_path), "%s", path);
        snprintf(app->bench_status, sizeof(app->bench_status),
                 "Loaded %zu rows (%s)", count, path);
        return true;
    }
    return false;
}

bool ax_app_start_live_benchmarks(ax_app_state_t *app) {
    if (app == NULL) {
        return false;
    }
    if (app->bench_running) {
        ax_app_set_toast(app, "Benchmarks are already running...", false);
        return false;
    }

    const char *exe = ax_find_bench_executable();
    if (exe == NULL) {
        snprintf(app->bench_status, sizeof(app->bench_status),
                 "bench_arena.exe not found in build/ directory.");
        ax_app_log_event(app, "BENCH_ERR", app->bench_status, AX_ERR_INVALID_ARG);
        ax_app_set_toast(app, app->bench_status, true);
        return false;
    }

    ax_platform_ensure_dir("benchmarks/results");
    const char *out_csv = "benchmarks/results/benchmark_results.csv";
    snprintf(app->bench_csv_path, sizeof(app->bench_csv_path), "%s", out_csv);

    if (!ax_platform_launch_benchmark(&app->bench_proc, exe, out_csv)) {
        snprintf(app->bench_status, sizeof(app->bench_status),
                 "Failed to launch %s", exe);
        ax_app_log_event(app, "BENCH_ERR", app->bench_status, AX_ERR_OUT_OF_MEMORY);
        ax_app_set_toast(app, app->bench_status, true);
        return false;
    }

    app->bench_running = true;
    snprintf(app->bench_status, sizeof(app->bench_status),
             "Running live bench_arena.exe in background...");
    ax_app_log_event(app, "BENCH_START", "Launched bench_arena.exe asynchronously.", AX_OK);
    ax_app_set_toast(app, "Running live benchmarks in background...", false);
    return true;
}

bool ax_app_export_benchmark_csv(ax_app_state_t *app, const char *export_path) {
    if (app == NULL || export_path == NULL || app->bench_row_count == 0u) {
        ax_app_set_toast(app, "No benchmark rows available to export.", true);
        return false;
    }

    ax_platform_ensure_dir("benchmarks/results");
    FILE *fp = fopen(export_path, "w");
    if (fp == NULL) {
        ax_app_set_toast(app, "Could not open export CSV path.", true);
        return false;
    }

    fprintf(fp, "workload,strategy,total_allocs,elapsed_ms,ns_per_alloc,m_allocs_per_sec,peak_reserved_bytes,peak_used_bytes\n");
    for (size_t i = 0u; i < app->bench_row_count; ++i) {
        const ax_bench_row_t *r = &app->bench_rows[i];
        fprintf(fp, "%s,%s,%zu,%.6f,%.3f,%.3f,%zu,%zu\n",
                r->workload,
                r->strategy,
                r->total_allocs,
                r->elapsed_ms,
                r->ns_per_alloc,
                r->m_allocs_per_sec,
                r->peak_reserved_bytes,
                r->peak_used_bytes);
    }
    fclose(fp);

    char msg[128];
    snprintf(msg, sizeof(msg), "Exported %zu rows to %s", app->bench_row_count, export_path);
    ax_app_log_event(app, "CSV_EXPORT", msg, AX_OK);
    ax_app_set_toast(app, msg, false);
    return true;
}
