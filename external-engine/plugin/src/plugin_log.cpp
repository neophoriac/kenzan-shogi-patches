#include "plugin_log.h"

#include <windows.h>

#include <cstdarg>
#include <share.h>

namespace kenzan {

Log::~Log() {
  if (file_) std::fclose(file_);
}

bool Log::Open(const std::wstring& path) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (file_) std::fclose(file_);
  // Others may read it while RPCS3 runs.
  file_ = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
  full_ = false;
  return file_ != nullptr;
}

void Log::Line(const char* format, ...) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!file_ || full_) return;
  SYSTEMTIME now{};
  GetLocalTime(&now);
  std::fprintf(file_, "%02d:%02d:%02d.%03d ", now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
  va_list args;
  va_start(args, format);
  std::vfprintf(file_, format, args);
  va_end(args);
  std::fputc('\n', file_);
  if (std::ftell(file_) > kLimit) {
    std::fputs("(log full)\n", file_);
    full_ = true;
  }
  std::fflush(file_);
}

}  // namespace kenzan
