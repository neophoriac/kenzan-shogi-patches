// The plugin's settings, from kenzan-shogi-engine.ini next to the plugin.
// A missing file or key keeps the default; values out of range are clamped.
#pragma once

#include <cstdint>
#include <string>

namespace kenzan {

struct Settings {
  // The engine, relative to the plugin's folder unless absolute. Its
  // evaluation files go in an "eval" folder beside it.
  std::wstring enginePath = L"kenzan-shogi-engine\\YaneuraOu-kenzan.exe";
  uint32_t threads = 0;   // 0: a quarter of the logical processors, at least 1
  uint32_t hashMb = 256;
  uint32_t fvScale = 24;  // TsuyouraOu 11 Mini's evaluation scale
  uint32_t thinkMs = 3000;  // every suggestion's think time, as the guide's YaneuraOu
  bool log = true;

  uint32_t EngineThreads() const;
};

// Reads the ini file at `path`. `folder` resolves a relative engine path.
Settings LoadSettings(const std::wstring& path, const std::wstring& folder);

}  // namespace kenzan
