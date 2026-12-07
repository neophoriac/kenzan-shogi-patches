#include <windows.h>

#include <cstdio>
#include <string>

#include "../src/settings.h"
#include "check.h"

using namespace kenzan;

namespace {

std::wstring TempIni(const char* text) {
  wchar_t folder[MAX_PATH];
  GetTempPathW(MAX_PATH, folder);
  const std::wstring path = std::wstring(folder) + L"kenzan-shogi-engine-test.ini";
  FILE* file = nullptr;
  _wfopen_s(&file, path.c_str(), L"w");
  std::fputs(text, file);
  std::fclose(file);
  return path;
}

}  // namespace

TEST("settings: defaults without a file, a relative engine path from the plugin's folder") {
  const Settings s = LoadSettings(L"Z:\\nowhere\\none.ini", L"C:\\rpcs3");
  CHECK(s.enginePath == L"C:\\rpcs3\\kenzan-shogi-engine\\YaneuraOu-kenzan.exe");
  CHECK_EQ(s.hashMb, uint32_t{256});
  CHECK_EQ(s.fvScale, uint32_t{24});
  CHECK_EQ(s.thinkMs, uint32_t{3000});
  CHECK(s.EngineThreads() >= 1);
  CHECK(s.log);
}

TEST("settings: values from the file, clamped, and bad numbers ignored") {
  const std::wstring path = TempIni(
      "[Engine]\nPath=D:\\engines\\other.exe\nThreads=200\nHashMB=-5\nFvScale=16\n"
      "ThinkMs=50\n[Log]\nEnabled=0\n");
  const Settings s = LoadSettings(path, L"C:\\rpcs3");
  CHECK(s.enginePath == L"D:\\engines\\other.exe");
  CHECK_EQ(s.threads, uint32_t{64});
  CHECK_EQ(s.hashMb, uint32_t{256});
  CHECK_EQ(s.fvScale, uint32_t{16});
  CHECK_EQ(s.thinkMs, uint32_t{100});
  CHECK(!s.log);
  DeleteFileW(path.c_str());
}
