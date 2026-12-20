#include "core/api/far.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if defined(__APPLE__) || defined(__linux__)
  #include <sys/resource.h>
#endif

namespace {

struct Options {
  uint32_t width = 1280u;
  uint32_t height = 720u;
  uint32_t frames = 300u;
  uint32_t warmup = 30u;
  std::string format = "text";  // text | json | csv
};

void PrintUsage(const char* argv0) {
  std::fprintf(stderr,
               "Usage: %s [--width N] [--height N] [--frames N] [--warmup N] [--json|--csv]\n",
               argv0);
}

bool ParseArgs(int argc, char** argv, Options& opts) {
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--help" || arg == "-h") {
      PrintUsage(argv[0]);
      return false;
    } else if (arg == "--json") {
      opts.format = "json";
    } else if (arg == "--csv") {
      opts.format = "csv";
    } else if (arg == "--width" && i + 1 < argc) {
      opts.width = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
    } else if (arg == "--height" && i + 1 < argc) {
      opts.height = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
    } else if (arg == "--frames" && i + 1 < argc) {
      opts.frames = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
    } else if (arg == "--warmup" && i + 1 < argc) {
      opts.warmup = static_cast<uint32_t>(std::strtoul(argv[++i], nullptr, 10));
    } else {
      std::fprintf(stderr, "Unknown or incomplete argument: %s\n", arg.c_str());
      PrintUsage(argv[0]);
      return false;
    }
  }
  return opts.width > 0u && opts.height > 0u && opts.frames > 0u;
}

double Percentile(const std::vector<double>& sorted_ms, double p) {
  if (sorted_ms.empty()) {
    return 0.0;
  }
  const double idx = (p / 100.0) * static_cast<double>(sorted_ms.size() - 1u);
  const size_t lo = static_cast<size_t>(idx);
  const size_t hi = std::min(lo + 1u, sorted_ms.size() - 1u);
  const double frac = idx - static_cast<double>(lo);
  return sorted_ms[lo] + (sorted_ms[hi] - sorted_ms[lo]) * frac;
}

uint64_t GetPeakRssKb() {
#if defined(__APPLE__)
  struct rusage ru {};
  if (getrusage(RUSAGE_SELF, &ru) == 0) {
    return static_cast<uint64_t>(ru.ru_maxrss) / 1024u;  // macOS ru_maxrss is in bytes
  }
#elif defined(__linux__)
  struct rusage ru {};
  if (getrusage(RUSAGE_SELF, &ru) == 0) {
    return static_cast<uint64_t>(ru.ru_maxrss);  // Linux ru_maxrss is in kilobytes
  }
#endif
  return 0u;
}

}  // namespace

int main(int argc, char** argv) {
  Options opts;
  if (!ParseArgs(argc, argv, opts)) {
    return 1;
  }

  far_config_t cfg = far_config_default();
  cfg.log_level = FAR_LOG_LEVEL_ERROR;

  far_engine_t engine = nullptr;
  if (far_engine_create(&cfg, &engine) != FAR_STATUS_OK) {
    std::fprintf(stderr, "Failed to create far_engine\n");
    return 1;
  }

  std::vector<uint8_t> frame_buf(static_cast<size_t>(opts.width) * opts.height * 4u, 128u);
  far_frame_t frame = far_frame_default();
  frame.width = opts.width;
  frame.height = opts.height;
  frame.stride = opts.width * 4u;
  frame.data = frame_buf.data();
  frame.data_size = frame_buf.size();

  far_texture_t out_tex = far_texture_default();

  for (uint32_t i = 0; i < opts.warmup; ++i) {
    frame.timestamp_ns = static_cast<int64_t>(i) * 33333333LL;
    if (far_engine_process(engine, &frame, &out_tex) != FAR_STATUS_OK) {
      std::fprintf(stderr, "Warmup failed: %s\n", far_engine_get_last_error(engine));
      far_engine_destroy(engine);
      return 1;
    }
  }

  std::vector<double> latencies_ms;
  latencies_ms.reserve(opts.frames);

  const auto wall_start = std::chrono::steady_clock::now();
  for (uint32_t i = 0; i < opts.frames; ++i) {
    frame.timestamp_ns = static_cast<int64_t>(opts.warmup + i) * 33333333LL;
    const auto t0 = std::chrono::steady_clock::now();
    const far_status_t st = far_engine_process(engine, &frame, &out_tex);
    const auto t1 = std::chrono::steady_clock::now();
    if (st != FAR_STATUS_OK) {
      std::fprintf(stderr, "Process failed at frame %u: %s\n", i,
                   far_engine_get_last_error(engine));
      far_engine_destroy(engine);
      return 1;
    }
    const double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
    latencies_ms.push_back(ms);
  }
  const auto wall_end = std::chrono::steady_clock::now();

  const double total_sec = std::chrono::duration<double>(wall_end - wall_start).count();
  const double fps = (total_sec > 0.0) ? (static_cast<double>(opts.frames) / total_sec) : 0.0;

  std::sort(latencies_ms.begin(), latencies_ms.end());
  const double p50 = Percentile(latencies_ms, 50.0);
  const double p95 = Percentile(latencies_ms, 95.0);
  const double p99 = Percentile(latencies_ms, 99.0);
  const double min_ms = latencies_ms.front();
  const double max_ms = latencies_ms.back();
  const uint64_t peak_rss_kb = GetPeakRssKb();

  far_engine_release_gpu(engine);
  far_engine_destroy(engine);

  if (opts.format == "json") {
    std::printf(
        "{\"width\":%u,\"height\":%u,\"frames\":%u,\"warmup\":%u,"
        "\"fps\":%.2f,\"min_ms\":%.4f,\"p50_ms\":%.4f,\"p95_ms\":%.4f,"
        "\"p99_ms\":%.4f,\"max_ms\":%.4f,\"peak_rss_kb\":%llu}\n",
        opts.width, opts.height, opts.frames, opts.warmup, fps, min_ms, p50, p95, p99, max_ms,
        static_cast<unsigned long long>(peak_rss_kb));
  } else if (opts.format == "csv") {
    std::printf("width,height,frames,warmup,fps,min_ms,p50_ms,p95_ms,p99_ms,max_ms,peak_rss_kb\n");
    std::printf("%u,%u,%u,%u,%.2f,%.4f,%.4f,%.4f,%.4f,%.4f,%llu\n", opts.width, opts.height,
                opts.frames, opts.warmup, fps, min_ms, p50, p95, p99, max_ms,
                static_cast<unsigned long long>(peak_rss_kb));
  } else {
    std::printf("Face AR SDK Host Benchmark (%ux%u, %u frames, %u warmup)\n", opts.width,
                opts.height, opts.frames, opts.warmup);
    std::printf("  Throughput : %.2f FPS\n", fps);
    std::printf("  Latency ms : min=%.4f  p50=%.4f  p95=%.4f  p99=%.4f  max=%.4f\n", min_ms, p50,
                p95, p99, max_ms);
    std::printf("  Peak RSS   : %llu KB\n", static_cast<unsigned long long>(peak_rss_kb));
  }

  return 0;
}
