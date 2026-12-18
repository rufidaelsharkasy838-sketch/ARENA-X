#ifndef ARENA_X_GUI_APP_H
#define ARENA_X_GUI_APP_H

#include "arena_x.h"
#include "platform_win.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AX_GUI_MAX_EVENTS       64
#define AX_GUI_MAX_ALLOC_LOG    32
#define AX_GUI_MAX_ALIGN_LOG    24
#define AX_GUI_MAX_CHECKPOINTS  16
#define AX_GUI_MAX_BENCH_ROWS   32
#define AX_GUI_STATIC_BUF_SIZE  2048

typedef enum ax_screen_id {
    AX_SCREEN_DASHBOARD = 0,
    AX_SCREEN_ARENA_MANAGER,
    AX_SCREEN_ALLOC_SIMULATOR,
    AX_SCREEN_MEMORY_MAP,
    AX_SCREEN_ALIGNMENT_LAB,
    AX_SCREEN_CHECKPOINTS,
    AX_SCREEN_DEBUG_CENTER,
    AX_SCREEN_BENCHMARK_LAB,
    AX_SCREEN_STRATEGY_COMPARE,
    AX_SCREEN_COUNT
} ax_screen_id_t;

typedef struct ax_ui_event {
    uint64_t seq;
    char kind[24];
    char detail[128];
    ax_error_t error;
    bool is_error;
} ax_ui_event_t;

typedef struct ax_alloc_entry {
    uintptr_t address;
    size_t size;
    size_t align;
    size_t chunk_index;
    size_t total_delta;
    bool zeroed;
    bool success;
    ax_error_t error;
} ax_alloc_entry_t;

typedef struct ax_align_entry {
    uintptr_t address;
    size_t requested_size;
    size_t alignment;
    size_t padding_bytes;
    bool aligned_ok;
    bool success;
    ax_error_t error;
} ax_align_entry_t;

typedef struct ax_saved_checkpoint {
    char label[32];
    ax_checkpoint_t cp;
    size_t used_at_mark;
} ax_saved_checkpoint_t;

typedef struct ax_bench_row {
    char workload[48];
    char strategy[32];
    size_t total_allocs;
    double elapsed_ms;
    double ns_per_alloc;
    double m_allocs_per_sec;
    size_t peak_reserved_bytes;
    size_t peak_used_bytes;
} ax_bench_row_t;

typedef struct ax_gui_text_input {
    char text[32];
    size_t len;
    bool focused;
} ax_gui_text_input_t;

typedef struct ax_app_state {
    ax_screen_id_t current_screen;
    ax_arena_t *arena;
    bool using_static_buffer;
    uint8_t static_backing[AX_GUI_STATIC_BUF_SIZE];

    /* Arena Manager draft configuration */
    ax_config_t draft_cfg;
    ax_gui_text_input_t custom_cap_input;

    /* Allocation Simulator state */
    ax_gui_text_input_t sim_size_input;
    ax_gui_text_input_t sim_align_input;
    size_t sim_selected_align;
    ax_alloc_entry_t alloc_history[AX_GUI_MAX_ALLOC_LOG];
    size_t alloc_history_count;
    bool has_last_alloc;
    ax_alloc_entry_t last_alloc;

    /* Alignment Lab state */
    ax_gui_text_input_t align_size_input;
    ax_gui_text_input_t align_custom_input;
    size_t align_lab_selected;
    bool align_pre_misalign;
    ax_align_entry_t align_history[AX_GUI_MAX_ALIGN_LOG];
    size_t align_history_count;

    /* Checkpoints */
    ax_saved_checkpoint_t checkpoints[AX_GUI_MAX_CHECKPOINTS];
    size_t checkpoint_count;
    uint64_t next_checkpoint_id;
    char checkpoint_status[128];
    bool checkpoint_status_err;

    /* Debug & Canary state */
    bool has_canary_report;
    ax_canary_report_t last_canary_report;
    char sandbox_canary_msg[128];
    bool has_sandbox_canary_msg;

    /* Benchmark Lab state */
    ax_bench_row_t bench_rows[AX_GUI_MAX_BENCH_ROWS];
    size_t bench_row_count;
    int selected_workload_idx;
    char bench_csv_path[260];
    char bench_status[128];
    bool bench_running;
    ax_platform_proc_t bench_proc;

    /* Strategy Comparison state */
    int strategy_selected_card;

    /* Memory Map UI scroll */
    float memory_map_scroll;

    /* Event Log & Toast */
    ax_ui_event_t events[AX_GUI_MAX_EVENTS];
    size_t event_count;
    uint64_t next_event_seq;
    char toast_msg[128];
    double toast_timer;
    bool toast_is_error;

    /* Animated visual smoothers */
    float anim_used_ratio;
    float anim_frag_ratio;
} ax_app_state_t;

void ax_app_init(ax_app_state_t *app);
void ax_app_shutdown(ax_app_state_t *app);
void ax_app_update(ax_app_state_t *app, float dt);

void ax_app_set_toast(ax_app_state_t *app, const char *msg, bool is_error);
void ax_app_log_event(ax_app_state_t *app, const char *kind, const char *detail, ax_error_t err);

bool ax_app_create_arena(ax_app_state_t *app, const ax_config_t *cfg);
bool ax_app_create_static_arena(ax_app_state_t *app, uint32_t flags);
bool ax_app_reset_arena(ax_app_state_t *app, ax_reset_mode_t mode);
void ax_app_destroy_arena(ax_app_state_t *app);

bool ax_app_simulate_alloc(ax_app_state_t *app, size_t size, size_t align, bool zero_init);
bool ax_app_run_alignment_probe(ax_app_state_t *app, size_t size, size_t align, bool pre_misalign);

bool ax_app_create_checkpoint(ax_app_state_t *app);
bool ax_app_rewind_checkpoint(ax_app_state_t *app, size_t index);

bool ax_app_verify_canaries(ax_app_state_t *app);
bool ax_app_run_sandbox_canary_selftest(ax_app_state_t *app);

bool ax_app_load_benchmark_csv(ax_app_state_t *app, const char *path);
bool ax_app_start_live_benchmarks(ax_app_state_t *app);
bool ax_app_export_benchmark_csv(ax_app_state_t *app, const char *export_path);

const char *ax_app_resolve_bench_csv_path(void);

#endif /* ARENA_X_GUI_APP_H */
