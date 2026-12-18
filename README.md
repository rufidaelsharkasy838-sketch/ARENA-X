# ARENA-X & ARENA-X Studio

**ARENA-X** is a high-performance, zero-global-state **ISO C17 Arena Allocator Library** paired with **ARENA-X Studio**, a native Windows desktop memory-analysis and visualization application built in **C17 + Raylib**.

---

## Screenshots (ARENA-X Studio)

| Main Telemetry Dashboard | Live Chunk & Memory Map |
| :---: | :---: |
| ![Dashboard](docs/screenshots/01_dashboard.png) | ![Live Memory Map](docs/screenshots/04_memory_map.png) |

| Benchmark Laboratory | Strategy Comparison Matrix |
| :---: | :---: |
| ![Benchmark Lab](docs/screenshots/08_benchmark_lab.png) | ![Strategy Comparison](docs/screenshots/09_strategy_comparison.png) |

Additional screens in `docs/screenshots/`: [Arena Manager](docs/screenshots/02_arena_manager.png), [Alloc Simulator](docs/screenshots/03_alloc_simulator.png), [Alignment Lab](docs/screenshots/05_alignment_lab.png), [Checkpoints](docs/screenshots/06_checkpoints.png), [Debug Center](docs/screenshots/07_debug_center.png).

---

## Feature List

### Core C17 Engine (`arena_x`)
- **O(1) Bump Allocation:** `ax_alloc`, `ax_alloc_aligned`, `ax_alloc_zero`, `ax_alloc_zero_aligned`, `ax_strdup`, `ax_memdup`.
- **Safe Error & Overflow Handling:** Validates `NULL` pointers, zero sizes (`AX_ERR_INVALID_SIZE`), non-power-of-two alignments (`AX_ERR_INVALID_ALIGN`), and `size_t` / `uintptr_t` overflows (`AX_ERR_OVERFLOW`).
- **Chunked Growth Policies:** `AX_GROWTH_NONE` (including caller-owned static/stack buffers via `ax_arena_create_with_buffer`), `AX_GROWTH_FIXED`, and `AX_GROWTH_GEOMETRIC` with optional `max_chunk_size` and `max_total_bytes` caps.
- **Checkpoints & Resets:** Multi-chunk `ax_arena_mark` / `ax_arena_rewind` with `generation` validation (`AX_ERR_INVALID_CHECKPOINT`), plus `AX_RESET_KEEP_CHUNKS` (zero-malloc reuse) and `AX_RESET_RELEASE_CHUNKS`.
- **Safety & Telemetry (Bonus):** Optional 8-byte head/tail canary guards (`AX_FLAG_CANARIES` + `ax_arena_verify_canaries`), deterministic memory poisoning (`AX_FLAG_POISON`: `0xCD`/`0xDD`/`0xFE`), `AX_FLAG_ZERO_ON_RESET`, and exact chunk/fragmentation metrics (`ax_arena_get_stats`, `ax_arena_get_chunk_info`, `ax_arena_get_config`, `ax_arena_generation`).

### Native Desktop Studio (`arena_x_studio`)
- **9 Interactive Screens:** Dashboard, Arena Manager, Allocation Simulator, Live Memory Map, Alignment Laboratory, Checkpoint & Rollback Center, Memory Debug Center, Benchmark Laboratory (non-blocking background execution of `bench_arena.exe` + CSV reload/export), and Strategy Comparison Matrix.
- **Real Engine Integration:** Zero hardcoded metrics or fake blocks; every control invokes the actual `arena_x` C17 API and `bench_arena.exe`.

---

## Architecture & Algorithms
- **Engine (`include/`, `src/`):** Singly-linked chain of `ax_chunk_t` memory slabs owned by an opaque `ax_arena_t`. Address alignment uses overflow-checked power-of-two masking `(addr + mask) & ~mask`. Canary mode writes a `memcpy`-safe record plus offset-XORed head/tail guards without polluting the non-canary fast path.
- **Studio (`gui/`):** Modular C17 + Raylib UI (`app.c`, `theme.c`, `navigation.c`, `platform_win.c`, and 9 dedicated screen modules). Win32 process launching (`CreateProcessA`) is isolated in `gui/platform_win.c` so `raylib.h` and `windows.h` never collide.

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) and [docs/API_REFERENCE.md](docs/API_REFERENCE.md).

---

## Installation & Build Instructions

### Prerequisites
- **CMake >= 3.20**
- **Ninja** (recommended)
- **Compiler:** Visual Studio 2022 MSVC C17 (`cl.exe`) or MSYS2 UCRT64 GCC (`gcc.exe`)
- **Raylib 5.5:** Automatically discovered via `find_package(raylib)` or fetched/built via CMake `FetchContent` when `-DARENA_X_BUILD_GUI=ON`.

### Build & Run (PowerShell)
```powershell
.\scripts\build_and_test.ps1 -BuildType Release -RunBenchmarks
.\build\arena_x_studio.exe
```

### Build & Run (MSYS2 UCRT64 GCC)
```bash
./scripts/build_msys2.sh Release
./build/arena_x_studio.exe
```

### Manual CMake (Visual Studio 2022 x64 Developer Prompt)
```cmd
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DARENA_X_BUILD_GUI=ON
cmake --build build
ctest --test-dir build --output-on-failure -V
build\bench_arena.exe --out benchmarks\results\benchmark_results.csv
build\arena_x_studio.exe
```

---

## Testing & Benchmarks
- **Unit & GUI Integration Tests:** Registered in CTest (`arena_x_basic`, `arena_x_advanced`, `arena_x_gui_integration`). See [docs/TESTING.md](docs/TESTING.md).
- **Benchmark Methodology:** Uses Windows `QueryPerformanceCounter` (`timespec_get` fallback), anti-DCE `volatile` memory touches, 1 warmup + 5 timed runs across 4 workloads and 5 strategies, exporting `benchmarks/results/benchmark_results.csv`. See [docs/BENCHMARKS.md](docs/BENCHMARKS.md).

---

## Documentation
- [Architecture](docs/ARCHITECTURE.md)
- [API Reference](docs/API_REFERENCE.md)
- [Testing Guide](docs/TESTING.md)
- [Benchmark Report](docs/BENCHMARKS.md)
- [Defense Guide (Full Presentation & Q&A)](docs/DEFENSE_GUIDE.md)
- [Project Status](PROJECT_STATUS.md)
