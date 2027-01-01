#include "perf_stats.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <vector>

namespace fs = std::filesystem;

namespace {
using clock_t_perf = std::chrono::steady_clock;

constexpr size_t kRingSize = 1024;

inline uint64_t now_ns() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(
            clock_t_perf::now().time_since_epoch()).count());
}

// Lock-free SPSC-friendly ring of frame durations (double stored as uint64 bits)
std::array<std::atomic<uint64_t>, kRingSize> g_ring_bits{};
std::atomic<uint64_t> g_ring_write{0};

inline uint64_t dbl_to_u64(double v) {
    uint64_t u = 0;
    std::memcpy(&u, &v, sizeof(u));
    return u;
}

inline double u64_to_dbl(uint64_t u) {
    double v = 0.0;
    std::memcpy(&v, &u, sizeof(v));
    return v;
}

// Per-frame accumulators (thread-safe; may be hit from worker threads later)
std::atomic<uint64_t> g_cur_shader_hits{0};
std::atomic<uint64_t> g_cur_shader_misses{0};
std::atomic<uint64_t> g_cur_shader_ns{0};
std::atomic<uint64_t> g_cur_tex_uploads{0};
std::atomic<uint64_t> g_cur_tex_ns{0};

// Totals (gameplay frames only)
std::atomic<uint64_t> g_tot_frames{0};
std::atomic<uint64_t> g_tot_hitches_2x{0};
std::atomic<uint64_t> g_tot_hitches_50ms{0};
std::atomic<uint64_t> g_tot_shader_hits{0};
std::atomic<uint64_t> g_tot_shader_misses{0};
std::atomic<uint64_t> g_tot_shader_ns{0};
std::atomic<uint64_t> g_tot_tex_uploads{0};
std::atomic<uint64_t> g_tot_tex_ns{0};

// Last frame breakdown
std::atomic<uint64_t> g_last_frame_ms_bits{0};
std::atomic<uint64_t> g_last_guest_ms_bits{0};
std::atomic<uint64_t> g_last_present_ms_bits{0};

// Render-thread timestamps
uint64_t g_prev_present_end_ns = 0;
uint64_t g_cur_present_begin_ns = 0;
double   g_cur_guest_ms = 0.0;

// CSV output
std::mutex    g_csv_mtx;
std::ofstream g_csv_file;
std::string   g_csv_path;

// Full-run frame histogram / percentiles (protected by g_csv_mtx for shutdown summary)
std::vector<float> g_all_frame_ms;
std::atomic<double> g_total_time_ms_sum{0.0};

void reset_cur_accum() {
    g_cur_shader_hits.store(0, std::memory_order_relaxed);
    g_cur_shader_misses.store(0, std::memory_order_relaxed);
    g_cur_shader_ns.store(0, std::memory_order_relaxed);
    g_cur_tex_uploads.store(0, std::memory_order_relaxed);
    g_cur_tex_ns.store(0, std::memory_order_relaxed);
}
} // namespace

void perf_set_csv_path(const std::string& path) {
    std::lock_guard<std::mutex> lk(g_csv_mtx);
    if (g_csv_file.is_open()) g_csv_file.close();
    g_csv_path = path;
    if (path.empty()) return;
    std::error_code ec;
    fs::path p(path);
    if (p.has_parent_path()) fs::create_directories(p.parent_path(), ec);
    g_csv_file.open(path, std::ios::out | std::ios::trunc);
    if (g_csv_file.is_open()) {
        g_csv_file << "frame,ms,guest_ms,present_ms,shader_miss,shader_ms,tex_uploads,tex_ms\n";
        g_csv_file.flush();
    }
}

void perf_close_csv() {
    std::lock_guard<std::mutex> lk(g_csv_mtx);
    if (g_csv_file.is_open()) {
        g_csv_file.flush();
        g_csv_file.close();
    }
}

void perf_reset() {
    for (auto& s : g_ring_bits) s.store(0, std::memory_order_relaxed);
    g_ring_write.store(0, std::memory_order_release);
    reset_cur_accum();
    g_tot_frames.store(0, std::memory_order_relaxed);
    g_tot_hitches_2x.store(0, std::memory_order_relaxed);
    g_tot_hitches_50ms.store(0, std::memory_order_relaxed);
    g_tot_shader_hits.store(0, std::memory_order_relaxed);
    g_tot_shader_misses.store(0, std::memory_order_relaxed);
    g_tot_shader_ns.store(0, std::memory_order_relaxed);
    g_tot_tex_uploads.store(0, std::memory_order_relaxed);
    g_tot_tex_ns.store(0, std::memory_order_relaxed);
    g_last_frame_ms_bits.store(0, std::memory_order_relaxed);
    g_last_guest_ms_bits.store(0, std::memory_order_relaxed);
    g_last_present_ms_bits.store(0, std::memory_order_relaxed);
    g_prev_present_end_ns = 0;
    g_cur_present_begin_ns = 0;
    g_cur_guest_ms = 0.0;
    g_total_time_ms_sum.store(0.0, std::memory_order_relaxed);
    std::lock_guard<std::mutex> lk(g_csv_mtx);
    g_all_frame_ms.clear();
}

void perf_frame_present_begin() {
    uint64_t t = now_ns();
    g_cur_present_begin_ns = t;
    if (g_prev_present_end_ns > 0 && t >= g_prev_present_end_ns) {
        g_cur_guest_ms = static_cast<double>(t - g_prev_present_end_ns) * 1e-6;
    } else {
        g_cur_guest_ms = 0.0;
    }
}

void perf_frame_present_end(int target_fps, bool is_gameplay) {
    uint64_t t_end = now_ns();
    double present_ms = (g_cur_present_begin_ns > 0 && t_end >= g_cur_present_begin_ns)
        ? static_cast<double>(t_end - g_cur_present_begin_ns) * 1e-6 : 0.0;
    double frame_ms = (g_prev_present_end_ns > 0 && t_end >= g_prev_present_end_ns)
        ? static_cast<double>(t_end - g_prev_present_end_ns) * 1e-6 : present_ms;
    double guest_ms = g_cur_guest_ms;
    g_prev_present_end_ns = t_end;

    uint64_t sh_hits   = g_cur_shader_hits.exchange(0, std::memory_order_relaxed);
    uint64_t sh_misses = g_cur_shader_misses.exchange(0, std::memory_order_relaxed);
    uint64_t sh_ns     = g_cur_shader_ns.exchange(0, std::memory_order_relaxed);
    uint64_t tx_cnt    = g_cur_tex_uploads.exchange(0, std::memory_order_relaxed);
    uint64_t tx_ns     = g_cur_tex_ns.exchange(0, std::memory_order_relaxed);
    double sh_ms = static_cast<double>(sh_ns) * 1e-6;
    double tx_ms = static_cast<double>(tx_ns) * 1e-6;

    if (!is_gameplay) return;

    uint64_t frame_idx = g_tot_frames.fetch_add(1, std::memory_order_relaxed) + 1;
    // Skip very first transition frame from launcher -> game for ring/hitch stats
    if (frame_idx == 1) {
        g_prev_present_end_ns = t_end;
        return;
    }

    uint64_t w = g_ring_write.load(std::memory_order_relaxed);
    g_ring_bits[w % kRingSize].store(dbl_to_u64(frame_ms), std::memory_order_relaxed);
    g_ring_write.store(w + 1, std::memory_order_release);

    g_last_frame_ms_bits.store(dbl_to_u64(frame_ms), std::memory_order_relaxed);
    g_last_guest_ms_bits.store(dbl_to_u64(guest_ms), std::memory_order_relaxed);
    g_last_present_ms_bits.store(dbl_to_u64(present_ms), std::memory_order_relaxed);

    double target_ms = (target_fps > 0) ? (1000.0 / static_cast<double>(target_fps)) : (1000.0 / 60.0);
    if (frame_ms > 2.0 * target_ms) g_tot_hitches_2x.fetch_add(1, std::memory_order_relaxed);
    if (frame_ms > 50.0) g_tot_hitches_50ms.fetch_add(1, std::memory_order_relaxed);

    g_tot_shader_hits.fetch_add(sh_hits, std::memory_order_relaxed);
    g_tot_shader_misses.fetch_add(sh_misses, std::memory_order_relaxed);
    g_tot_shader_ns.fetch_add(sh_ns, std::memory_order_relaxed);
    g_tot_tex_uploads.fetch_add(tx_cnt, std::memory_order_relaxed);
    g_tot_tex_ns.fetch_add(tx_ns, std::memory_order_relaxed);

    double prev_sum = g_total_time_ms_sum.load(std::memory_order_relaxed);
    g_total_time_ms_sum.store(prev_sum + frame_ms, std::memory_order_relaxed);

    std::lock_guard<std::mutex> lk(g_csv_mtx);
    if (g_all_frame_ms.size() < 200000) {
        g_all_frame_ms.push_back(static_cast<float>(frame_ms));
    }
    if (g_csv_file.is_open()) {
        char line[256];
        std::snprintf(line, sizeof(line), "%llu,%.3f,%.3f,%.3f,%llu,%.3f,%llu,%.3f\n",
                      static_cast<unsigned long long>(frame_idx),
                      frame_ms, guest_ms, present_ms,
                      static_cast<unsigned long long>(sh_misses), sh_ms,
                      static_cast<unsigned long long>(tx_cnt), tx_ms);
        g_csv_file << line;
    }
}

void perf_add_shader_compile(double ms, bool cache_hit) {
    uint64_t ns = (ms > 0.0) ? static_cast<uint64_t>(ms * 1e6) : 0ull;
    if (cache_hit) g_cur_shader_hits.fetch_add(1, std::memory_order_relaxed);
    else           g_cur_shader_misses.fetch_add(1, std::memory_order_relaxed);
    g_cur_shader_ns.fetch_add(ns, std::memory_order_relaxed);
}

void perf_add_tex_upload(double ms) {
    uint64_t ns = (ms > 0.0) ? static_cast<uint64_t>(ms * 1e6) : 0ull;
    g_cur_tex_uploads.fetch_add(1, std::memory_order_relaxed);
    g_cur_tex_ns.fetch_add(ns, std::memory_order_relaxed);
}

PerfTexUploadScope::PerfTexUploadScope() : t0_ns(now_ns()) {}
PerfTexUploadScope::~PerfTexUploadScope() {
    uint64_t t1 = now_ns();
    if (t1 >= t0_ns) {
        perf_add_tex_upload(static_cast<double>(t1 - t0_ns) * 1e-6);
    }
}

static void compute_percentiles(std::vector<double>& samples, double& avg_fps, double& low_1pct_fps,
                                double& p50_ms, double& p99_ms, double& max_ms, double& stddev_ms) {
    avg_fps = low_1pct_fps = p50_ms = p99_ms = max_ms = stddev_ms = 0.0;
    if (samples.empty()) return;
    double sum = 0.0;
    for (double v : samples) sum += v;
    double mean = sum / static_cast<double>(samples.size());
    double var = 0.0;
    for (double v : samples) {
        double d = v - mean;
        var += d * d;
    }
    stddev_ms = std::sqrt(var / static_cast<double>(samples.size()));
    avg_fps = (mean > 1e-6) ? (1000.0 / mean) : 0.0;

    std::sort(samples.begin(), samples.end());
    size_t n = samples.size();
    p50_ms = samples[n / 2];
    size_t p99_idx = std::min(n - 1, (n * 99) / 100);
    p99_ms = samples[p99_idx];
    max_ms = samples[n - 1];

    // 1% low FPS = 1000 / mean(slowest 1% of frames)
    size_t slow_n = std::max<size_t>(1, n / 100);
    double slow_sum = 0.0;
    for (size_t i = n - slow_n; i < n; ++i) slow_sum += samples[i];
    double slow_mean = slow_sum / static_cast<double>(slow_n);
    low_1pct_fps = (slow_mean > 1e-6) ? (1000.0 / slow_mean) : 0.0;
}

PerfSnapshot perf_snapshot() {
    PerfSnapshot s{};
    uint64_t w = g_ring_write.load(std::memory_order_acquire);
    size_t n = static_cast<size_t>(std::min<uint64_t>(w, kRingSize));
    std::vector<double> samples;
    samples.reserve(n);
    uint64_t start = w - n;
    for (size_t i = 0; i < n; ++i) {
        samples.push_back(u64_to_dbl(g_ring_bits[(start + i) % kRingSize].load(std::memory_order_relaxed)));
    }

    int gcount = static_cast<int>(std::min<size_t>(n, PerfSnapshot::kGraphSamples));
    s.graph_count = gcount;
    for (int i = 0; i < gcount; ++i) {
        s.graph_ms[i] = static_cast<float>(samples[n - static_cast<size_t>(gcount) + static_cast<size_t>(i)]);
    }

    compute_percentiles(samples, s.avg_fps, s.low_1pct_fps, s.p50_ms, s.p99_ms, s.max_ms, s.stddev_ms);

    s.last_frame_ms   = u64_to_dbl(g_last_frame_ms_bits.load(std::memory_order_relaxed));
    s.last_guest_ms   = u64_to_dbl(g_last_guest_ms_bits.load(std::memory_order_relaxed));
    s.last_present_ms = u64_to_dbl(g_last_present_ms_bits.load(std::memory_order_relaxed));

    s.total_frames        = g_tot_frames.load(std::memory_order_relaxed);
    s.hitches_2x          = g_tot_hitches_2x.load(std::memory_order_relaxed);
    s.hitches_50ms        = g_tot_hitches_50ms.load(std::memory_order_relaxed);
    s.total_shader_hits   = g_tot_shader_hits.load(std::memory_order_relaxed);
    s.total_shader_misses = g_tot_shader_misses.load(std::memory_order_relaxed);
    s.total_shader_ms     = static_cast<double>(g_tot_shader_ns.load(std::memory_order_relaxed)) * 1e-6;
    s.total_tex_uploads   = g_tot_tex_uploads.load(std::memory_order_relaxed);
    s.total_tex_ms        = static_cast<double>(g_tot_tex_ns.load(std::memory_order_relaxed)) * 1e-6;
    return s;
}

std::string perf_summary_line(const char* label) {
    std::vector<double> samples;
    {
        std::lock_guard<std::mutex> lk(g_csv_mtx);
        samples.reserve(g_all_frame_ms.size());
        for (float v : g_all_frame_ms) samples.push_back(static_cast<double>(v));
    }
    double avg_fps = 0, low1 = 0, p50 = 0, p99 = 0, mx = 0, sd = 0;
    compute_percentiles(samples, avg_fps, low1, p50, p99, mx, sd);
    char buf[512];
    std::snprintf(buf, sizeof(buf),
                  "[PERF] %sframes=%zu avg=%.1ffps 1%%low=%.1ffps p50=%.2fms p99=%.2fms max=%.2fms sd=%.2fms "
                  "hitch2x=%llu hitch50ms=%llu sh_hit=%llu sh_miss=%llu sh_ms=%.1f tex=%llu tex_ms=%.1f",
                  label ? label : "",
                  samples.size(), avg_fps, low1, p50, p99, mx, sd,
                  static_cast<unsigned long long>(g_tot_hitches_2x.load(std::memory_order_relaxed)),
                  static_cast<unsigned long long>(g_tot_hitches_50ms.load(std::memory_order_relaxed)),
                  static_cast<unsigned long long>(g_tot_shader_hits.load(std::memory_order_relaxed)),
                  static_cast<unsigned long long>(g_tot_shader_misses.load(std::memory_order_relaxed)),
                  static_cast<double>(g_tot_shader_ns.load(std::memory_order_relaxed)) * 1e-6,
                  static_cast<unsigned long long>(g_tot_tex_uploads.load(std::memory_order_relaxed)),
                  static_cast<double>(g_tot_tex_ns.load(std::memory_order_relaxed)) * 1e-6);
    return buf;
}
