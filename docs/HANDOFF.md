# Session Handoff

## What changed
- **Phase 1 (`9bda4cd`):** Added `perf_stats.h/.cpp` (lock-free 1,024-frame ring, guest/present/shader/texture accumulators, CSV logger, shutdown summary), extended the F1 FPS HUD with frame ms / 1% low / `ImGui::PlotLines` graph, added `--perf-log`, `--display`, `--mute`, `--volume`, and `--shot-times` CLI flags, added `tools/perf_bench.ps1`, and established baseline metrics + frame-locked timing-model proof.
- **Phase 2 (`05c7741`):** Added header-only `nv2a_canonicalize_ff_ps_key` / `nv2a_hash_ff_ps_key` + unit test, content-hash second-level shader sharing (`g_vs_by_src`/`g_ps_by_src` single owners), released `g_sh_mtx` across `D3DCompile`, added background disk-cache preloading (DXBC & GL `.glbin`), added `ff_keys.txt` recording + background FF shader warmup, and committed `assets/shader_keys/ff_keys.txt` (11 canonical keys).
- **Phase 3 (`f6ea85e`):** Upgraded D3D11/Vulkan (DXVK) to `IDXGISwapChain2` waitable swap chain (latency=1) + `ALLOW_TEARING` probe + matching `ResizeBuffers` flags + smart presentation mode (integer `SyncInterval` on multiples; tear-free flip-discard mailbox on 75/155 Hz), replaced `gfx_pace_frame` with an absolute-deadline high-res waitable timer (`CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` / `clock_nanosleep TIMER_ABSTIME`), added live OpenGL adaptive swap interval, and standardized gameplay cap to `30` / `60 (Original)` with legacy config migration.
- **Phase 4 (`9e041a3`):** Replaced `g_krnl_mtx` critical-section lookup with a `thread_local` 4-entry direct-mapped cache backed by `std::shared_mutex` + generation invalidation, made `record_hle_op` lock-free, and empirically verified keeping `/O1;/Ob1;/Oi` on `RECOMP_SOURCES` (106.4 s vs >660 s incomplete for `/O2;/Ob2;/Oi`).
- **Phase 5 (`c53bedf`):** Added internal render scale (`50–200%`), MSAA `Off/2x/4x/8x` (with legacy `msaa_4x` migration), `Low/Medium/High/Ultra` quality presets + first-launch VRAM/WARP auto-detect, `--render-scale` and extended `--msaa` CLI flags, and updated unit tests.
- **Phase 6:** Passed native WSL `Ubuntu-24.04` (GCC 13.3.0) `linux-release` build + `ctest` + CLI smoke check on the first try. Passed 3× 15-minute (53,998-frame each) soak runs across `d3d11`, `opengl`, and `vulkan` (DXVK) with 0 crashes, 0 shader errors, 0 stall dumps, and bounded memory.
- **Phase 7:** Completed final 8-run benchmark matrix (`build_work/perf/final/summary.csv`), updated `docs/PERFORMANCE.md` and `README.md`, and wrote this handoff.

## Evidence
- Full before/after tables, cache SHA-256 deduplication counts, timing-model data, `/O2` vs `/O1` build timings, load-spike audit, and soak memory stability table: [PERFORMANCE.md](file:///c:/Users/sagea/Projects/WhackedRecomp/docs/PERFORMANCE.md).
- Headline warm results: D3D11/Vulkan `ArenaH50` dropped from `39–64` → **`0`**, `ArenaP99` from `65.5–69.6 ms` → **`16.80–17.05 ms`**, warm shader misses from `558–1,210` (`9.4–21.0 s`) → **`0–1` (`0–12 ms`)**, and `ff_ps` cache count from `3,059` → **`7`** (`-99.8%`).
- Visual regression screenshots verified cleanly at D3D11 `75%` (MSAA 1x), `100%` (4x), `150%` (4x), OpenGL `100%`, and Vulkan `100%` (zero HUD/fog/particle/aspect regressions).

## Build/test commands
- Windows build & tests: `.\tools\build.bat; ctest --test-dir build --output-on-failure`
- Linux build & tests (WSL `Ubuntu-24.04`): `cmake --preset linux-release && cmake --build --preset linux-release -j"$(nproc)" && ctest --test-dir build_linux --output-on-failure`
- Benchmark suite (secondary display, muted): `.\tools\perf_bench.ps1 -Display 1 -IncludeNative1080 -IncludePrimaryRef -OutRoot build_work\perf\final`

## Results
- Windows `WhackedRuntimeTests`: **1/1 Passed** (1.52 s).
- Linux WSL `WhackedRuntimeTests`: **1/1 Passed** (0.19 s).
- Linux CLI smoke (`--version`, `--help`): Passed (`WhackedRecomp 1.0.6`).
- 3× 15-min soak runs (161,994 frames total): **0 fatal/crash, 0 shader errors, 0 stalls, clean shutdown**.
- Final 8-run benchmark matrix: **8/8 ExitCode=0, all 5 warm runs `ArenaH50=0`**.

## Known issues
- Synchronous guest level-load frames (`f=2`: ~0.5 s, `f=1701/1702`: ~0.58 s each entering Studio B, `f=3801/3802`: ~0.5 s + ~1.85 s entering the arena) remain intrinsic to the original game's loading flow across all backends.
- Pre-existing `-Wunused-result` GCC warning on `std::system` in `src/runtime/launcher_ui.cpp:110` (unrelated to this pass).
- Version strings are still `1.0.6`; commits are local only (not pushed/tagged/published).

## Files changed
- `CMakeLists.txt`, `README.md`, `assets/shader_keys/ff_keys.txt`, `docs/PERFORMANCE.md`, `docs/HANDOFF.md`
- `src/main.cpp`, `src/runtime/app_config.h`, `src/runtime/app_config.cpp`, `src/runtime/gfx_backend.h`, `src/runtime/gfx_dispatch.cpp`, `src/runtime/d3d11_renderer.h`, `src/runtime/d3d11_renderer.cpp`, `src/runtime/gfx_opengl.cpp`, `src/runtime/hle_kernel.cpp`, `src/runtime/launcher_ui.cpp`, `src/runtime/nv2a_shaders.h`, `src/runtime/nv2a_shaders.cpp`, `src/runtime/perf_stats.h`, `src/runtime/perf_stats.cpp`
- `tests/whacked_tests.cpp`, `tools/perf_bench.ps1`

## Tooling status
- Windows: MSVC Build Tools + Ninja + CMake + DXVK 2.7.1 + GitHub CLI (`gh`) — **READY**.
- Linux (WSL `Ubuntu-24.04`): GCC 13.3.0 + Ninja + CMake + pkg-config + SDL2 2.30.0 — **READY** (note: `BF2-Linux-Test` WSL distro has a missing vhdx).
- Displays: Display `0` (`\\.\DISPLAY1`, 1920×1080 @ 155 Hz), Display `1` (`\\.\DISPLAY2`, 1920×1080 @ 75 Hz).

## Next highest-value task
- Review and optionally apply the `/learn` proposal artifact (`learning_proposal.md`), then confirm whether to bump version strings to `v1.0.7`, push commits, and publish a release.
