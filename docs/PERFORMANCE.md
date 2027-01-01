# WhackedRecomp Performance & Frame-Pacing Baseline

## Test Environment
- **Commit:** `19c48a7` (`v1.0.6`) + Phase 1 instrumentation (`perf_stats`, `--perf-log`, `--display`, `--mute`, `--volume`, `--shot-times`)
- **GPU:** AMD Radeon RX 6650 XT (hardware D3D11, Vulkan via DXVK 2.7.1, OpenGL 3.3 Core `26.12.1.261204`)
- **Displays:**
  - Display `0` (primary): `\\.\DISPLAY1`, `1920x1080 @ 155 Hz` (pacing reference run only, muted)
  - Display `1` (secondary, default test monitor): `\\.\DISPLAY2`, `1920x1080 @ 75 Hz` (muted)
- **Workload:** `tools/perf_bench.ps1` — 5,400 frames from clean `UDATA`/`TDATA`/`Z_cache` (new profile -> Studio B -> Door B -> live arena combat, unpaused). No screenshot capture during timing runs (synchronous PNG save stalls `present_ms` by 124–171 ms).
- **Cold vs. Warm:** Cold wipes `{data}/cache` before launch; Warm reuses `{data}/cache` from the Cold run while resetting `UDATA`/`TDATA`/`Z_cache` for an identical menu path.

## Baseline Matrix (v1.0.6, vsync=1, fps-cap=60)

| Run | Res | Display | Wall (s) | Avg FPS | 1% Low | p50 (ms) | p99 (ms) | Max (ms) | StdDev (ms) | Hitch >50 ms | Sh Miss | Sh Time (ms) | Tex Time (ms) | Arena p99 (ms) | Arena >50 ms |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| `d3d11_720p_cold` | 1280×720 | 1 (75 Hz) | 109.0 | 51.1 | 5.3 | 16.67 | 67.36 | 2026.4 | 39.08 | 98 | 753 | 14,363 | 821 | 73.40 | 74 |
| `d3d11_720p_warm` | 1280×720 | 1 (75 Hz) | 105.0 | 53.4 | 6.9 | 16.67 | 62.92 | 1871.6 | 30.10 | 65 | 586 | 10,140 | 727 | 65.95 | 49 |
| `opengl_720p_cold` | 1280×720 | 1 (75 Hz) | 100.8 | 55.9 | 7.1 | 16.67 | 16.67 | 1906.1 | 35.43 | 19 | 1905 | 96 | 760 | 16.67 | 0 |
| `opengl_720p_warm` | 1280×720 | 1 (75 Hz) | 98.9 | 56.5 | 8.3 | 16.67 | 16.68 | 1944.7 | 30.68 | 19 | 3148 | 262 | 758 | 16.92 | 6 |
| `vulkan_720p_cold` | 1280×720 | 1 (75 Hz) | 108.1 | 52.1 | 5.8 | 16.67 | 48.99 | 1967.9 | 38.02 | 42 | 719 | 13,033 | 758 | 66.46 | 24 |
| `vulkan_720p_warm` | 1280×720 | 1 (75 Hz) | 107.0 | 52.0 | 6.9 | 16.67 | 63.11 | 1923.3 | 30.79 | 79 | 861 | 13,743 | 686 | 65.52 | 64 |
| `d3d11_1080p_warm` | 1920×1080 | 1 (75 Hz) | 113.0 | 49.3 | 6.8 | 16.67 | 63.08 | 1906.4 | 30.94 | 63 | 1210 | 21,036 | 769 | 67.04 | 48 |
| `d3d11_720p_warm_disp0_155hz` | 1280×720 | 0 (155 Hz) | 104.1 | 53.4 | 6.8 | 16.67 | 50.83 | 1929.2 | 30.81 | 55 | 558 | 9,439 | 706 | 69.61 | 39 |

Clean arena frames (frame >= 4000, zero shader misses, <50 ms) already pace tightly at `16.667 ms` (min `16.66–16.67 ms`, p50 `16.67 ms`, p99 `16.67 ms`, max `16.69–16.71 ms`). On steady-state arena frames, `guest_ms` averages ~`2.1–2.5 ms` and `present_ms` (including `gfx_pace_frame`) is ~`14.1–14.6 ms`.

## Top Hitch Sources (Measured)

### 1. Redundant Fixed-Function Pixel Shader Compiles (CRITICAL — 10–21 s per match on D3D11/Vulkan)
Hashing the cached shader payloads in `build_work/perf/baseline/data_d3d11/cache/shaders` and `data_opengl/cache/shaders`:

| Cache Category | Total Files | Unique SHA-256 Payloads | Redundant |
|---|---:|---:|---:|
| `ff_ps_v5_*.dxbc` | **3,059** | **7** | **3,052 (99.8%)** |
| `ff_vs_v5_*.dxbc` | 4 | 4 | 0% |
| `xvu_vs_v5_*.dxbc` | 32 | 32 | 0% |
| `xpu_ps_v5_*.dxbc` | 12 | 11 | 1 (8.3%) |
| `glprog_*.glbin` | **2,484** | **89** | **2,395 (96.4%)** |

**Root cause:** `hle_d3d8.cpp` (`~L754–772`) fills `Nv2aFFPSKey` from raw guest TSS registers and hashes the full struct in `nv2a_shaders.cpp` (`nv2a_get_ff_ps`). However, `generate_ff_ps`:
- ignores `lighting_enable` and `has_diffuse`;
- stops at the first stage with `stage_color_op[s] <= 1` (`D3DTOP_DISABLE`), ignoring all later stages;
- ignores `alpha_func` when `alpha_test_enable == 0`;
- ignores unused `arg1`/`arg2` fields (e.g. `SELECTARG1`/`SELECTARG2` or disabled alpha ops);
- masks `arg` with `0x3Fu` (`0x0F` base + `0x10` complement + `0x20` alpha replicate), ignoring upper bits;
- ignores `tex_bound_mask` / `tex_is_cube_mask` / `tex_is_volume_mask` bits on stages that do not sample that texture.

Each redundant `ff_ps` miss calls `D3DCompile` synchronously at ~17–20 ms (vs ~0.05 ms for GLSL `glCompileShader`). Even on "warm" runs, slightly different stage/arena states trigger 558–1,210 brand-new duplicate keys (9.4–21.0 seconds of stalls).

### 2. Synchronous Level / Transition Load Spikes (All Backends, Cold & Warm)
Every single backend exhibits the same non-shader frame spikes on identical frames:
- Frame `2`: `504–529 ms` (first boot frame)
- Frame `951`: `103–266 ms` (menu transition)
- Frame `1101`: `115–159 ms` (menu/Bink transition)
- Frame `1701` / `1702`: `583–600 ms` + `589–633 ms` (entering Studio B; 55 textures uploaded on 1702 = 4–9 ms)
- Frame `3801` / `3802`: `507–528 ms` + `1,871–1,945 ms` (entering arena; `sh_m=0`, `tex=1`)

These are unrelated to shader compilation and are identical across D3D11, OpenGL, and Vulkan.

### 3. Texture Upload Bursts (~0.7–0.8 s total per run)
~4,060–4,087 texture uploads take `686–821 ms` cumulative (~0.18 ms/upload), with one arena-entry burst on frame `4001` (`138–140` uploads = `24–30 ms`).

### Instrumentation Note: Screenshot Stalls
In the initial probe run (`--shot-frames`), synchronous PNG readback/encoding inside `present` stalled `present_ms` by `124–171 ms` per screenshot. All benchmark runs in the table above omit `--shot-frames` and `--shot-times`.

## Simulation Timing Model Experiment
Ran the arena script with `--vsync 0`, muted, on Display 1 (`75 Hz`), warm D3D11 shader cache, 4,600 frames per cap:

| `--fps-cap` | Wall (s) | Avg FPS | p50 (ms) | Studio B Load Spike (Frame @ Wall Time) | Arena Load Spike (Frame @ Wall Time) |
|---:|---:|---:|---:|---|---|
| `30` | 169.72 | 27.7 | 33.33 | `f=1551–1552 @ 53.08 s` | `f=2321–2322 @ 80.13 s` |
| `60` | 88.86 | 54.1 | 16.67 | `f=1701–1702 @ 29.97 s` | `f=3801–3802 @ 66.20 s` |
| `120` | 44.47 | 112.3 | 8.33 | `f=1701–1702 @ 15.96 s` | *(did not reach within 4,600 frames)* |
| `0` (uncapped) | 11.10 | 608.1 | 1.52 | `f=2321–2322 @ 3.00 s` | *(did not reach within 4,600 frames)* |

**Conclusion: Frame-locked (hybrid menus).**
- At `120 FPS`, Studio B reached the exact same frame (`1701–1702`) in **15.96 s** instead of **29.97 s** (~1.88× faster wall-clock time).
- Uncapped (`608 FPS`), Studio B loaded in **3.00 s** (~10× faster wall-clock time).
- `30 FPS` triggered Studio B slightly earlier in frame count (`1551` vs `1701`) because some intro timers/Bink streams advance partially in wall-clock time, while rendering/transitions advance per presented frame.
- Exposing >60 or uncapped gameplay caps speeds up the game unless decoupled; gameplay should be capped at **60 (Original)** (with 30 as a low-end fallback).
