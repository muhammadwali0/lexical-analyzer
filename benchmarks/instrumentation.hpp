#pragma once
// Include once in each standalone measurement executable.
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <new>
#include <string>
#ifdef __linux__
#include <linux/perf_event.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
namespace {
std::size_t allocations, bytes;
}
void *operator new(std::size_t n) {
  auto p = std::malloc(n ? n : 1);
  if (!p)
    throw std::bad_alloc();
  ++allocations;
  bytes += n;
  return p;
}
void operator delete(void *p) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }

void *operator new[](std::size_t n) { return ::operator new(n); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete[](void *p, std::size_t) noexcept { std::free(p); }
void *operator new(std::size_t n, std::align_val_t alignment) {
  const auto a = static_cast<std::size_t>(alignment);
  const auto size = std::max(n, std::size_t{1});
  if (size > std::numeric_limits<std::size_t>::max() - (a - 1))
    throw std::bad_alloc();
  auto p = std::aligned_alloc(a, (size + a - 1) / a * a);
  if (!p)
    throw std::bad_alloc();
  ++allocations;
  bytes += n;
  return p;
}
void *operator new[](std::size_t n, std::align_val_t a) {
  return ::operator new(n, a);
}
void operator delete(void *p, std::align_val_t) noexcept { std::free(p); }
void operator delete[](void *p, std::align_val_t) noexcept { std::free(p); }
void operator delete(void *p, std::size_t, std::align_val_t) noexcept {
  std::free(p);
}
void operator delete[](void *p, std::size_t, std::align_val_t) noexcept {
  std::free(p);
}
struct Counters {
#ifdef __linux__
  int descriptors[6] = {-1, -1, -1, -1, -1, -1};
  Counters() {
    constexpr unsigned hardware[] = {
        PERF_COUNT_HW_CPU_CYCLES, PERF_COUNT_HW_INSTRUCTIONS,
        PERF_COUNT_HW_BRANCH_INSTRUCTIONS, PERF_COUNT_HW_BRANCH_MISSES,
        PERF_COUNT_HW_CACHE_MISSES};
    for (std::size_t i = 0; i < std::size(descriptors); ++i) {
      perf_event_attr attr{};
      attr.type = PERF_TYPE_HARDWARE;
      attr.size = sizeof attr;
      if (i < std::size(hardware))
        attr.config = hardware[i];
      else {
        attr.type = PERF_TYPE_HW_CACHE;
        attr.config = PERF_COUNT_HW_CACHE_L1D |
                      (PERF_COUNT_HW_CACHE_OP_READ << 8) |
                      (PERF_COUNT_HW_CACHE_RESULT_MISS << 16);
      }
      attr.disabled = 1;
      attr.exclude_kernel = 1;
      attr.exclude_hv = 1;
      attr.read_format =
          PERF_FORMAT_TOTAL_TIME_ENABLED | PERF_FORMAT_TOTAL_TIME_RUNNING;
      descriptors[i] = syscall(SYS_perf_event_open, &attr, 0, -1, -1, 0);
    }
  }
  ~Counters() {
    for (int fd : descriptors)
      if (fd >= 0)
        close(fd);
  }
#endif
  void start() {
#ifdef __linux__
    for (int fd : descriptors)
      if (fd >= 0)
        ioctl(fd, PERF_EVENT_IOC_ENABLE, 0);
#endif
  }
  void stop() {
#ifdef __linux__
    for (int fd : descriptors)
      if (fd >= 0)
        ioctl(fd, PERF_EVENT_IOC_DISABLE, 0);
#endif
  }
  void finish(std::size_t size, bool extended = false) {
#ifdef __linux__
    // ru_maxrss can retain the pre-exec launcher's resident set.
    std::ifstream status("/proc/self/status");
    std::cout << ',';
    for (std::string line; std::getline(status, line);) {
      if (line.starts_with("VmHWM:")) {
        std::cout << std::stoull(line.substr(6));
        break;
      }
    }
    for (int i = 0; i < (extended ? 6 : 5); ++i) {
      std::uint64_t values[3]{};
      std::cout << ',';
      if (descriptors[i] >= 0 &&
          read(descriptors[i], values, sizeof values) == sizeof values &&
          values[2])
        std::cout << double(values[0]) * values[1] / values[2] /
                         (i < 2 ? size : 1);
    }
#else
    std::cout << (extended ? ",,,,,,," : ",,,,,,");
#endif
  }
};
