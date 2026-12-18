#ifndef ARENA_X_GUI_PLATFORM_WIN_H
#define ARENA_X_GUI_PLATFORM_WIN_H

#include <stdbool.h>

typedef struct ax_platform_proc {
    void *handle;
    bool running;
    int exit_code;
} ax_platform_proc_t;

bool ax_platform_launch_benchmark(ax_platform_proc_t *proc, const char *exe_path, const char *csv_out_path);
bool ax_platform_poll_process(ax_platform_proc_t *proc, bool *out_finished, int *out_exit_code);
void ax_platform_close_process(ax_platform_proc_t *proc);
bool ax_platform_file_exists(const char *path);
bool ax_platform_ensure_dir(const char *dir_path);
bool ax_platform_copy_file(const char *src_path, const char *dst_path);

#endif /* ARENA_X_GUI_PLATFORM_WIN_H */
