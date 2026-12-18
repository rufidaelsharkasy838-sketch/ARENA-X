#include "platform_win.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

bool ax_platform_launch_benchmark(ax_platform_proc_t *proc, const char *exe_path, const char *csv_out_path) {
    if (proc == NULL || exe_path == NULL || csv_out_path == NULL) {
        return false;
    }

    ax_platform_close_process(proc);

    char cmd_line[1024];
    int written = snprintf(cmd_line, sizeof(cmd_line), "\"%s\" --out \"%s\"", exe_path, csv_out_path);
    if (written <= 0 || (size_t)written >= sizeof(cmd_line)) {
        return false;
    }

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    memset(&si, 0, sizeof(si));
    memset(&pi, 0, sizeof(pi));
    si.cb = (DWORD)sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    BOOL ok = CreateProcessA(
        NULL,
        cmd_line,
        NULL,
        NULL,
        FALSE,
        CREATE_NO_WINDOW,
        NULL,
        NULL,
        &si,
        &pi
    );

    if (!ok) {
        return false;
    }

    CloseHandle(pi.hThread);
    proc->handle = (void *)pi.hProcess;
    proc->running = true;
    proc->exit_code = 0;
    return true;
}

bool ax_platform_poll_process(ax_platform_proc_t *proc, bool *out_finished, int *out_exit_code) {
    if (proc == NULL || out_finished == NULL) {
        return false;
    }
    if (!proc->running || proc->handle == NULL) {
        *out_finished = true;
        if (out_exit_code != NULL) {
            *out_exit_code = proc->exit_code;
        }
        return true;
    }

    HANDLE hProc = (HANDLE)proc->handle;
    DWORD wait_res = WaitForSingleObject(hProc, 0u);
    if (wait_res == WAIT_TIMEOUT) {
        *out_finished = false;
        return true;
    }

    DWORD code = 1u;
    if (wait_res == WAIT_OBJECT_0) {
        GetExitCodeProcess(hProc, &code);
    }
    CloseHandle(hProc);
    proc->handle = NULL;
    proc->running = false;
    proc->exit_code = (int)code;

    *out_finished = true;
    if (out_exit_code != NULL) {
        *out_exit_code = proc->exit_code;
    }
    return true;
}

void ax_platform_close_process(ax_platform_proc_t *proc) {
    if (proc == NULL) {
        return;
    }
    if (proc->handle != NULL) {
        HANDLE hProc = (HANDLE)proc->handle;
        if (proc->running) {
            WaitForSingleObject(hProc, 2000u);
        }
        CloseHandle(hProc);
    }
    proc->handle = NULL;
    proc->running = false;
}

bool ax_platform_file_exists(const char *path) {
    if (path == NULL) {
        return false;
    }
    DWORD attrs = GetFileAttributesA(path);
    return (attrs != INVALID_FILE_ATTRIBUTES) && ((attrs & FILE_ATTRIBUTE_DIRECTORY) == 0u);
}

bool ax_platform_ensure_dir(const char *dir_path) {
    if (dir_path == NULL || dir_path[0] == '\0') {
        return false;
    }
    char buf[512];
    size_t len = strlen(dir_path);
    if (len >= sizeof(buf)) {
        return false;
    }
    memcpy(buf, dir_path, len + 1u);

    for (size_t i = 0u; i < len; ++i) {
        if (buf[i] == '/' || buf[i] == '\\') {
            if (i > 0u && buf[i - 1u] != ':') {
                char saved = buf[i];
                buf[i] = '\0';
                CreateDirectoryA(buf, NULL);
                buf[i] = saved;
            }
        }
    }
    CreateDirectoryA(buf, NULL);
    DWORD attrs = GetFileAttributesA(buf);
    return (attrs != INVALID_FILE_ATTRIBUTES) && ((attrs & FILE_ATTRIBUTE_DIRECTORY) != 0u);
}

#else
#include <sys/stat.h>

bool ax_platform_launch_benchmark(ax_platform_proc_t *proc, const char *exe_path, const char *csv_out_path) {
    if (proc == NULL || exe_path == NULL || csv_out_path == NULL) {
        return false;
    }
    char cmd[1024];
    int n = snprintf(cmd, sizeof(cmd), "\"%s\" --out \"%s\"", exe_path, csv_out_path);
    if (n <= 0 || (size_t)n >= sizeof(cmd)) {
        return false;
    }
    int rc = system(cmd);
    proc->handle = NULL;
    proc->running = false;
    proc->exit_code = rc;
    return rc == 0;
}

bool ax_platform_poll_process(ax_platform_proc_t *proc, bool *out_finished, int *out_exit_code) {
    if (proc == NULL || out_finished == NULL) {
        return false;
    }
    *out_finished = true;
    if (out_exit_code != NULL) {
        *out_exit_code = proc->exit_code;
    }
    return true;
}

void ax_platform_close_process(ax_platform_proc_t *proc) {
    if (proc != NULL) {
        proc->handle = NULL;
        proc->running = false;
    }
}

bool ax_platform_file_exists(const char *path) {
    struct stat st;
    return path != NULL && stat(path, &st) == 0;
}

bool ax_platform_ensure_dir(const char *dir_path) {
    return dir_path != NULL && mkdir(dir_path, 0755) == 0;
}
#endif

bool ax_platform_copy_file(const char *src_path, const char *dst_path) {
    if (src_path == NULL || dst_path == NULL) {
        return false;
    }
    FILE *src = fopen(src_path, "rb");
    if (src == NULL) {
        return false;
    }
    FILE *dst = fopen(dst_path, "wb");
    if (dst == NULL) {
        fclose(src);
        return false;
    }

    char buf[4096];
    size_t n = 0u;
    bool ok = true;
    while ((n = fread(buf, 1u, sizeof(buf), src)) > 0u) {
        if (fwrite(buf, 1u, n, dst) != n) {
            ok = false;
            break;
        }
    }
    if (ferror(src)) {
        ok = false;
    }

    fclose(dst);
    fclose(src);
    return ok;
}
