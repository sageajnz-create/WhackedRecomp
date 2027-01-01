# WhackedRecomp Performance, Frame-Pacing & Stability Report

## Test Environment
- **Baseline:** `19c48a7` (`v1.0.6`) + Phase 1 instrumentation (`9bda4cd`)
- **Final:** Phases 1–6 (local commits `9bda4cd` .. `c53bedf`)
- **GPU:** AMD Radeon RX 6650 XT (hardware D3D11, Vulkan via DXVK 2.7.1, OpenGL 3.3 Core `26.12.1.261204`)
- **Displays:**
  - Display `0` (primary): `\\.\DISPLAY1`, `1920x1080 @ 155 Hz` (single muted pacing reference run)
  - Display `1` (secondary, default test monitor): `\\.\DISPLAY2`, `1920x1080 @ 75 Hz` (muted)
- **Workload:** `tools/perf_bench.ps1` — 5,400 frames from clean `UDATA`/`TDATA`/`Z_cache` (new profile -> Studio B -> Door B -> live arena combat, unpaused). Zero screenshot capture during timing runs (synchronous PNG save stalls `present_ms` by 124–171 ms).
- **Cold vs. Warm:** Cold wipes `{data}/cache` before launch; Warm reuses `{data}/cache` while resetting `UDATA`/`TDATA`/`Z_cache` for an identical menu path.

## Before (v1.0.6) vs. After (Final) — 5,400-Frame Matrix

| Run | Res / Disp | Avg FPS (Before → After) | 1% Low (Before → After) | p99 ms (Before → After) | Arena p99 ms (Before → After) | Arena >50 ms (Before → After) | Sh Miss (Before → After) | Sh Time ms (Before → After) |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| `d3d11_720p_cold` | 1280×720 / d1 (75 Hz) | 51.1 → **56.0** | 5.3 → **7.2** | 67.36 → **17.03** | 73.40 → **17.04** | 74 → **2** | 753 → **41** | 14,363 → **1,442** |
| `d3d11_720p_warm` | 1280×720 / d1 (75 Hz) | 53.4 → **56.9** | 6.9 → **9.2** | 62.92 → **16.86** | 65.95 → **16.80** | 49 → **0** | 586 → **1** | 10,140 → **12** |
| `opengl_720p_cold` | 1280×720 / d1 (75 Hz) | 55.9 → **56.8** | 7.1 → **8.8** | 16.67 → **16.90** | 16.67 → **16.83** | 0 → **0** | 1,905 → **95** | 96 → **50** |
| `opengl_720p_warm` | 1280×720 / d1 (75 Hz) | 56.5 → **56.8** | 8.3 → **8.9** | 16.68 → **16.92** | 16.92 → **16.86** | 6 → **0** | 3,148 → **54** | 262 → **19** |
| `vulkan_720p_cold` | 1280×720 / d1 (75 Hz) | 52.1 → **56.1** | 5.8 → **7.3** | 48.99 → **16.90** | 66.46 → **16.89** | 24 → **1** | 719 → **40** | 13,033 → **1,401** |
| `vulkan_720p_warm` | 1280×720 / d1 (75 Hz) | 52.0 → **56.9** | 6.9 → **9.2** | 63.11 → **17.03** | 65.52 → **17.05** | 64 → **0** | 861 → **1** | 13,743 → **12** |
| `d3d11_1080p_warm` | 1920×1080 / d1 (75 Hz) | 49.3 → **56.9** | 6.8 → **9.2** | 63.08 → **16.92** | 67.04 → **16.80** | 48 → **0** | 1,210 → **0** | 21,036 → **0** |
| `d3d11_720p_warm_disp0_155hz` | 1280×720 / d0 (155 Hz) | 53.4 → **56.9** | 6.8 → **9.2** | 50.83 → **16.87** | 69.61 → **16.85** | 39 → **0** | 558 → **0** | 9,439 → **0** |

All 8 runs maintained `p50 = 16.67 ms` and `ExitCode = 0`. Every warm run achieved **`ArenaH50 = 0`**, with shader stalls cut by **99.9–100%** on D3D11 and Vulkan (DXVK).

### Shader Cache Deduplication Impact

| Cache Category | Before (v1.0.6 Files) | Unique SHA-256 Payloads | After (Canonicalized Files) |
|---|---:|---:|---:|
| `ff_ps_v5_*.dxbc` | **3,059** | **7** | **7** (-99.8%) |
| `ff_vs_v5_*.dxbc` | 4 | 4 | 4 |
| `xvu_vs_v5_*.dxbc` | 32 | 32 | 32 |
| `xpu_ps_v5_*.dxbc` | 12 | 11 | 12 |
| `glprog_*.glbin` | **2,484** | **89** | ~55–95 (-96%+) |

**Root cause:** `Nv2aFFPSKey` previously hashed raw unused TSS stages after `D3DTOP_DISABLE`, unused operands (`SELECTARG1`/`SELECTARG2`), unmasked high bits, `alpha_func` when disabled, unused `lighting_enable`/`has_diffuse`, and texture masks for stages that never sampled `t[s]`. Fixing this via `nv2a_canonicalize_ff_ps_key` + `nv2a_hash_ff_ps_key` + content-hash second-level sharing + background DXBC/GLSL preload + committed `assets/shader_keys/ff_keys.txt` (11 canonical FF keys) eliminated virtually all runtime shader hitching.

## Presentation & Frame-Pacing Architecture
- **D3D11 / Vulkan (DXVK):** `IDXGISwapChain2` waitable swap chain (`SetMaximumFrameLatency(1)`), `DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING` probed via `IDXGIFactory5`, matching flags passed to `ResizeBuffers`, and smart mode selection:
  - Exact integer refresh multiples (`disp_hz % fps_cap == 0`, 1–4×): hardware VSync lock (`SyncInterval = disp_hz / fps_cap`).
  - Non-multiple refresh rates (such as `75 Hz` and `155 Hz`): tear-free `VSync flip-discard mailbox (SyncInterval=0, flags=0)` paired with the high-resolution deadline pacer.
  - VSync OFF: `DXGI_PRESENT_ALLOW_TEARING` (VRR-ready in borderless fullscreen).
- **Frame Pacer:** Absolute-deadline scheduling (`deadline += period`, resyncing after long spikes) using `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` on Windows (and `clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME)` on Linux) with a short `< 0.4 ms` final yield spin.
- **OpenGL:** Live `SDL_GL_SetSwapInterval(-1)` adaptive VSync (fallback `1`) + the same deadline pacer.

## Load-Spike Audit (Remaining Non-Shader Frames >50 ms)
All 3 backends share the same transition load spikes on identical frames with `sh_miss = 0`:
- `f=2`: `~473–529 ms` (first boot frame)
- `f=951` / `1101` / `1351` / `1551`: `~50–112 ms` (menu transitions)
- `f=1701` / `1702`: `~570–585 ms` each (Studio B load; 55 textures uploaded on `f=1702` = `4–9 ms`)
- `f=3801` / `3802`: `~505–509 ms` + `~1,827–1,941 ms` (arena load; `sh_m=0`, `tex=1`)
- `f=4001`: `~62–112 ms` (arena texture burst: 138–141 uploads = `24–30 ms`)

Timing `hle_BinkOpen` showed `5.6–12.7 ms` per open (`49.8 ms` once for the 4,095-frame intro movie), confirming `ffmpeg` process spawning is not the dominant cause of the `1.8–1.9 s` arena load spike; the majority is synchronous guest level loading/decompression inside the transition frame.

## Simulation Timing Model Experiment
Ran the arena script with `--vsync 0`, muted, on Display 1 (`75 Hz`), warm D3D11 cache, 4,600 frames per cap:

| `--fps-cap` | Wall (s) | Avg FPS | p50 (ms) | Studio B Load Spike (Frame @ Wall Time) | Arena Load Spike (Frame @ Wall Time) |
|---:|---:|---:|---:|---|---|
| `30` | 169.72 | 27.7 | 33.33 | `f=1551–1552 @ 53.08 s` | `f=2321–2322 @ 80.13 s` |
| `60` | 88.86 | 54.1 | 16.67 | `f=1701–1702 @ 29.97 s` | `f=3801–3802 @ 66.20 s` |
| `120` | 44.47 | 112.3 | 8.33 | `f=1701–1702 @ 15.96 s` | *(did not reach within 4,600 frames)* |
| `0` (uncapped) | 11.10 | 608.1 | 1.52 | `f=2321–2322 @ 3.00 s` | *(did not reach within 4,600 frames)* |

**Conclusion: Frame-locked (hybrid menus).** `120 FPS` runs transitions ~1.88× fast and uncapped runs ~10× fast. Gameplay cap is therefore standardized to **60 FPS (Original)** and **30 FPS (Battery / Low-End)**, with legacy `0` / `>60` INI values migrated cleanly to `60`.

## CPU Optimization: `/O1;/Ob1;/Oi` vs. `/O2;/Ob2;/Oi` on `RECOMP_SOURCES`
- **`/O1;/Ob1;/Oi` (retained):** Full 33-unit rebuild in **`106.4 s`**, clean arena `guest_ms`: `avg = 2.949 ms`, `p50 = 2.886 ms`, `p95 = 3.702 ms`, `p99 = 4.587 ms`, `max = 5.966 ms`.
- **`/O2;/Ob2;/Oi` (rejected):** Still compiling at `28/37` units after **`660 s` (11 min)** — >6× build-time penalty while guest CPU already consumes only 17.7% of a 16.67 ms frame.
- HLE hot paths were improved separately with a `thread_local` 4-entry direct-mapped cache + `std::shared_mutex` + generation invalidation in `get_or_create_cs` and lock-free atomic indexing in `record_hle_op`.

## 3× 15-Minute Stability Soak Results (Display 1 @ 75 Hz, Muted)

| Backend | Frames | Wall (s) | Avg FPS | p50 (ms) | p99 (ms) | WS Start → Mid → End (Max) MB | Fatal/Crash | Shader Err | Stall Dumps | Shutdown |
|---|---:|---:|---:|---:|---:|---|---:|---:|---:|---|
| `d3d11` | 53,998 | 915.9 | 59.3 | 16.67 | 16.81 | `193.5 → 284.2 → 226.7 (284.4)` | 0 | 0 | 0 | Clean |
| `opengl` | 53,998 | 921.6 | 58.8 | 16.67 | 16.87 | `206.7 → 348.6 → 234.4 (348.6)` | 0 | 0 | 0 | Clean |
| `vulkan` (DXVK) | 53,998 | 925.6 | 58.7 | 16.67 | 16.86 | `331.8 → 350.7 → 200.2 (447.5)` | 0 | 0 | 0 | Clean |

Total soak coverage: **161,994 frames (~46 minutes)** across all three backends with zero crashes, zero shader errors, zero stalls, and bounded memory usage.
