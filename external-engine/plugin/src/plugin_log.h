// A short text log next to the plugin. Thread-safe; lines carry a time stamp.
// It starts empty each time RPCS3 starts and stops growing past kLimit bytes.
#pragma once

#include <cstdio>
#include <mutex>
#include <string>

namespace kenzan {

class Log {
 public:
  static constexpr long kLimit = 1 << 20;

  Log() = default;
  ~Log();
  Log(const Log&) = delete;
  Log& operator=(const Log&) = delete;

  // Opens (and empties) the file. Without a successful Open, lines are dropped.
  bool Open(const std::wstring& path);
  void Line(const char* format, ...);

 private:
  std::mutex mutex_;
  FILE* file_ = nullptr;
  bool full_ = false;
};

}  // namespace kenzan
