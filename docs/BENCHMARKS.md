# ARENA-X Benchmarks

## 1. Benchmark Methodology
Source: `benchmarks/bench_arena.c`
Output CSV: `benchmarks/results/benchmark_results.csv`

To ensure fair, realistic measurements:
- **Timing:** Windows `QueryPerformanceCounter` (`timespec_get(..., TIME_UTC)` fallback on non-Windows).
- **Dead-code prevention:** Every allocated block is written (`first` and `last` byte) and folded into a `volatile uint64_t` sink so the optimizer cannot elide allocations.
- **Iterations:** Each workload/strategy performs 1 warmup pass followed by 5 timed runs; the best elapsed time is reported.
- **Strategies compared:**
  1. `malloc_free`: Standard C runtime `malloc()` + `free()`.
  2. `arena_fixed_buffer`: `AX_GROWTH_NONE` pre-sized buffer.
  3. `arena_growth_fixed`: `AX_GROWTH_FIXED` with `64 KiB` chunks.
  4. `arena_growth_geometric`: `AX_GROWTH_GEOMETRIC` (`2x` scaling from `4 KiB` chunks).
  5. `arena_canaries_poison`: `AX_GROWTH_GEOMETRIC` with `AX_FLAG_CANARIES | AX_FLAG_POISON` enabled (measures diagnostic overhead).

---

## 2. Measured Results (Release Build, Windows x64)
Environment: Windows x64, MSVC 19.42.34435.0 (`-std:c17 /O2 /Ob2 /DNDEBUG`), executed from `build\bench_arena.exe`.

| Workload | Strategy | Time (ms) | ns / alloc | M allocs / sec | Peak Used (B) | Speedup vs `malloc_free` |
| :--- | :--- | ---: | ---: | ---: | ---: | ---: |
| `small_uniform_64B_x50k` | `malloc_free` | 9.3238 | 186.48 | 5.36 | 3,200,000 | 1.00x |
| `small_uniform_64B_x50k` | `arena_fixed_buffer` | 2.1168 | 42.34 | 23.62 | 3,200,000 | 4.40x |
| `small_uniform_64B_x50k` | `arena_growth_fixed` | 3.1245 | 62.49 | 16.00 | 3,200,000 | 2.98x |
| `small_uniform_64B_x50k` | `arena_growth_geometric` | **1.7578** | **35.16** | **28.44** | 3,200,000 | **5.30x** |
| `small_uniform_64B_x50k` | `arena_canaries_poison` | 4.3492 | 86.98 | 11.50 | 5,600,000 | 2.14x |
| `mixed_sizes_16_to_2048B_x30k` | `malloc_free` | 19.3217 | 644.06 | 1.55 | 16,512,000 | 1.00x |
| `mixed_sizes_16_to_2048B_x30k` | `arena_fixed_buffer` | 6.5146 | 217.15 | 4.61 | 16,512,000 | 2.97x |
| `mixed_sizes_16_to_2048B_x30k` | `arena_growth_fixed` | 14.4702 | 482.34 | 2.07 | 16,512,000 | 1.34x |
| `mixed_sizes_16_to_2048B_x30k` | `arena_growth_geometric` | **5.9608** | **198.69** | **5.03** | 16,512,000 | **3.24x** |
| `mixed_sizes_16_to_2048B_x30k` | `arena_canaries_poison` | 19.2084 | 640.28 | 1.56 | 17,952,000 | 1.01x |
| `frame_reset_200x1000_64B` | `malloc_free` | 30.4013 | 152.01 | 6.58 | 64,000 | 1.00x |
| `frame_reset_200x1000_64B` | `arena_fixed_buffer` | 3.4765 | 17.38 | 57.53 | 64,000 | 8.74x |
| `frame_reset_200x1000_64B` | `arena_growth_fixed` | **3.0373** | **15.19** | **65.85** | 64,000 | **10.01x** |
| `frame_reset_200x1000_64B` | `arena_growth_geometric` | 3.1752 | 15.88 | 62.99 | 64,000 | 9.57x |
| `frame_reset_200x1000_64B` | `arena_canaries_poison` | 4.0838 | 20.42 | 48.97 | 112,000 | 7.44x |
| `checkpoint_rewind_500x500_128B` | `malloc_free` | 20.8160 | 83.26 | 12.01 | 64,256 | 1.00x |
| `checkpoint_rewind_500x500_128B` | `arena_fixed_buffer` | 5.2582 | 21.03 | 47.54 | 64,256 | 3.96x |
| `checkpoint_rewind_500x500_128B` | `arena_growth_fixed` | **3.7547** | **15.02** | **66.58** | 64,256 | **5.54x** |
| `checkpoint_rewind_500x500_128B` | `arena_growth_geometric` | 4.1188 | 16.48 | 60.70 | 64,256 | 5.05x |
| `checkpoint_rewind_500x500_128B` | `arena_canaries_poison` | 6.1172 | 24.47 | 40.87 | 88,304 | 3.40x |

---

## 3. Key Takeaways
1. **Frame-Reset & Rewind Dominance:** On `frame_reset_200x1000_64B`, ARENA-X reaches **65.85M allocs/sec** (`15.19 ns/alloc`), **10.01x faster** than `malloc`/`free`, because `AX_RESET_KEEP_CHUNKS` resets offsets in `O(chunks)` without invoking the OS/CRT heap per object.
2. **Geometric vs Fixed Chunk Growth:** On `mixed_sizes_16_to_2048B_x30k` (16.5 MiB total), `arena_growth_fixed` (64 KiB chunks) creates ~258 separate chunks (`14.47 ms`), whereas `arena_growth_geometric` doubles chunk sizes (`O(log N)` heap calls) and finishes in `5.96 ms` (**3.24x faster** than `malloc`/`free`).
3. **Honest Diagnostic Cost:** Enabling `AX_FLAG_CANARIES | AX_FLAG_POISON` writes canary records/guards and fills buffers with `0xCD`/`0xDD` poison bytes. In large bulk workloads (`17.95 MB` poisoned), memory bandwidth brings it near `malloc` speed (~`19.21 ms`), while in warm frame-reset loops it remains **7.44x faster** than `malloc`/`free`.
