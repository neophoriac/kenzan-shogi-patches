#include "settings.h"

#include <windows.h>

#include <algorithm>

namespace kenzan {
namespace {

uint32_t Clamp(uint32_t value, uint32_t low, uint32_t high) { return std::min(std::max(value, low), high); }

uint32_t ReadInt(const std::wstring& path, const wchar_t* section, const wchar_t* key, uint32_t fallback) {
  // GetPrivateProfileInt returns negative values as huge unsigned ones; treat
  // anything that isn't a plain number as the default.
  wchar_t text[32] = {};
  GetPrivateProfileStringW(section, key, L"", text, 32, path.c_str());
  if (!text[0]) return fallback;
  wchar_t* end = nullptr;
  const unsigned long value = wcstoul(text, &end, 10);
  if (end == text || *end || text[0] == L'-') return fallback;
  return static_cast<uint32_t>(std::min<unsigned long>(value, 0xffffffffu));
}

bool IsAbsolute(const std::wstring& path) {
  return (path.size() > 1 && path[1] == L':') || (path.size() > 1 && path[0] == L'\\' && path[1] == L'\\');
}

}  // namespace

uint32_t Settings::EngineThreads() const {
  if (threads) return threads;
  SYSTEM_INFO info{};
  GetSystemInfo(&info);
  return std::max<uint32_t>(1, info.dwNumberOfProcessors / 4);
}

Settings LoadSettings(const std::wstring& path, const std::wstring& folder) {
  Settings s;
  wchar_t engine[MAX_PATH] = {};
  GetPrivateProfileStringW(L"Engine", L"Path", s.enginePath.c_str(), engine, MAX_PATH, path.c_str());
  s.enginePath = engine[0] ? engine : s.enginePath;
  if (!IsAbsolute(s.enginePath)) s.enginePath = folder + L"\\" + s.enginePath;
  s.threads = Clamp(ReadInt(path, L"Engine", L"Threads", s.threads), 0, 64);
  s.hashMb = Clamp(ReadInt(path, L"Engine", L"HashMB", s.hashMb), 16, 4096);
  s.fvScale = Clamp(ReadInt(path, L"Engine", L"FvScale", s.fvScale), 1, 128);
  s.thinkMs = Clamp(ReadInt(path, L"Engine", L"ThinkMs", s.thinkMs), 100, 60000);
  s.log = ReadInt(path, L"Log", L"Enabled", 1) != 0;
  return s;
}

}  // namespace kenzan
