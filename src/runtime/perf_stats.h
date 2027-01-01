#pragma once

#include <cstdint>
#include <string>

struct PerfSnapshot {
    double avg_fps = 0.0;
    double low_1pct_fps = 0.0;
    double p50_ms = 0.0;
    double p99_ms = 0.0;
    double max_ms = 0.0;
    double stddev_ms = 0.0;
    double last_frame_ms = 0.0;
    double last_guest_ms = 0.0;
    double last_present_ms = 0.0;

    uint64_t total_frames = 0;
    uint64_t hitches_2x = 0;
    uint64_t hitches_50ms = 0;
    uint64_t total_shader_hits = 0;
    uint64_t total_shader_misses = 0;
    double   total_shader_ms = 0.0;
    uint64_t total_tex_uploads = 0;
    double   total_tex_ms = 0.0;

    static constexpr int kGraphSamples = 120;
    float graph_ms[kGraphSamples]{};
    int   graph_count = 0;
};

void perf_set_csv_path(const std::string& path);
void perf_close_csv();
void perf_reset();

// Called at start and end of backend present() (frame boundary).
// Pass is_gameplay=false while the launcher UI is active so launcher frames
// do not pollute gameplay stats or CSV output.
void perf_frame_present_begin();
void perf_frame_present_end(int target_fps, bool is_gameplay);

// Thread-safe per-frame event accumulators.
void perf_add_shader_compile(double ms, bool cache_hit);
void perf_add_tex_upload(double ms);

PerfSnapshot perf_snapshot();
std::string  perf_summary_line(const char* label = nullptr);

// RAII timer helpers for upload/compile scopes.
struct PerfTexUploadScope {
    uint64_t t0_ns = 0;
    PerfTexUploadScope();
    ~PerfTexUploadScope();
};
