// UsiEngine against the stand-in engine (out\fake-usi-engine.exe) and, when it
// is built, the real YaneuraOu (..\engine\out\YaneuraOu-kenzan.exe).
#include <windows.h>

#include <string>
#include <vector>

#include "../src/kenzan_board.h"
#include "../src/plugin_log.h"
#include "../src/usi_engine.h"
#include "check.h"

using namespace kenzan;

namespace {

std::wstring Beside(const wchar_t* name) {
  wchar_t path[MAX_PATH];
  GetModuleFileNameW(nullptr, path, MAX_PATH);
  std::wstring folder(path);
  return folder.substr(0, folder.find_last_of(L'\\') + 1) + name;
}

UsiEngine::Options Fake() {
  UsiEngine::Options options;
  options.path = Beside(L"fake-usi-engine.exe");
  options.stopGraceMs = 100;
  options.killGraceMs = 400;
  options.handshakeMs = 2000;
  return options;
}

// Polls until `search` ends (kBestMove or kFailed) or `ms` pass; collects every event.
std::vector<Engine::Event> Until(Engine& engine, uint32_t search, uint64_t ms, Engine::Event* end) {
  std::vector<Engine::Event> seen;
  const uint64_t until = GetTickCount64() + ms;
  while (GetTickCount64() < until) {
    for (const auto& event : engine.Poll()) {
      seen.push_back(event);
      if (event.search == search && event.kind != Engine::Event::kInfo) {
        *end = event;
        return seen;
      }
    }
    Sleep(5);
  }
  end->kind = Engine::Event::kInfo;  // timed out
  return seen;
}

bool Exited(DWORD pid) {
  HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, pid);
  if (!process) return true;
  const bool done = WaitForSingleObject(process, 2000) == WAIT_OBJECT_0;
  CloseHandle(process);
  return done;
}

}  // namespace

TEST("usi engine: starts on the first search, reports depth, then the best move") {
  Log log;
  UsiEngine engine(Fake(), &log);
  CHECK(!engine.Running());
  const uint32_t id = engine.Search("position startpos", 150);
  CHECK(engine.Running());
  Engine::Event end{};
  const auto seen = Until(engine, id, 3000, &end);
  CHECK_EQ(int{end.kind}, int{Engine::Event::kBestMove});
  CHECK_STR(end.text, "7g7f");
  uint32_t deepest = 0;
  for (const auto& event : seen)
    if (event.kind == Engine::Event::kInfo) deepest = event.depth;
  CHECK_EQ(deepest, uint32_t{2});
  // A second search reuses the process.
  const DWORD pid = engine.ProcessId();
  const uint32_t again = engine.Search("position startpos moves 7g7f", 50);
  Until(engine, again, 3000, &end);
  CHECK_EQ(int{end.kind}, int{Engine::Event::kBestMove});
  CHECK_EQ(engine.ProcessId(), pid);
}

TEST("usi engine: Stop ends a search early, and a new search replaces the running one") {
  Log log;
  UsiEngine engine(Fake(), &log);
  const uint32_t slow = engine.Search("position slow", 60000);
  Engine::Event end{};
  Until(engine, slow, 300, &end);  // handshake and start; no answer yet
  CHECK_EQ(int{end.kind}, int{Engine::Event::kInfo});
  engine.Stop();
  Until(engine, slow, 2000, &end);
  CHECK_EQ(int{end.kind}, int{Engine::Event::kBestMove});
  CHECK_STR(end.text, "2g2f");

  const uint32_t first = engine.Search("position slow", 60000);
  Until(engine, first, 200, &end);
  const uint32_t second = engine.Search("position startpos", 50);
  const auto seen = Until(engine, second, 3000, &end);
  CHECK_EQ(int{end.kind}, int{Engine::Event::kBestMove});
  CHECK_STR(end.text, "7g7f");
  bool firstAnswered = false;
  for (const auto& event : seen) firstAnswered |= event.search == first && event.kind == Engine::Event::kBestMove;
  CHECK(firstAnswered);
}

TEST("usi engine: a crash, a hang or a missing program fails the search, and the next one recovers") {
  Log log;
  UsiEngine engine(Fake(), &log);
  Engine::Event end{};
  const uint32_t crash = engine.Search("position crash", 100);
  Until(engine, crash, 3000, &end);
  CHECK_EQ(int{end.kind}, int{Engine::Event::kFailed});
  CHECK(!engine.Running());
  const uint32_t hang = engine.Search("position hang", 100);
  const DWORD pid = engine.ProcessId();
  Until(engine, hang, 3000, &end);
  CHECK_EQ(int{end.kind}, int{Engine::Event::kFailed});
  CHECK(Exited(pid));
  const uint32_t fine = engine.Search("position startpos", 50);
  Until(engine, fine, 3000, &end);
  CHECK_EQ(int{end.kind}, int{Engine::Event::kBestMove});

  UsiEngine::Options missing = Fake();
  missing.path = Beside(L"no-such-engine.exe");
  UsiEngine absent(missing, &log);
  const uint32_t lost = absent.Search("position startpos", 50);
  Until(absent, lost, 500, &end);
  CHECK_EQ(int{end.kind}, int{Engine::Event::kFailed});
}

TEST("usi engine: an engine that never gets ready is ended") {
  Log log;
  UsiEngine::Options options = Fake();
  options.handshakeMs = 200;
  options.extra = {{"ReadyDelay", "2000"}};
  UsiEngine engine(options, &log);
  const uint32_t id = engine.Search("position startpos", 50);
  const DWORD pid = engine.ProcessId();
  Engine::Event end{};
  Until(engine, id, 3000, &end);
  CHECK_EQ(int{end.kind}, int{Engine::Event::kFailed});
  CHECK(Exited(pid));
}

TEST("usi engine: closing the engine ends its process") {
  Log log;
  DWORD pid = 0;
  {
    UsiEngine engine(Fake(), &log);
    const uint32_t id = engine.Search("position slow", 60000);
    Engine::Event end{};
    Until(engine, id, 200, &end);
    pid = engine.ProcessId();
    CHECK(pid != 0);
  }
  CHECK(Exited(pid));
}

TEST("usi engine: Close ends a searching engine without events, and the next search starts a new one") {
  Log log;
  UsiEngine engine(Fake(), &log);
  const uint32_t id = engine.Search("position slow", 60000);
  Engine::Event end{};
  Until(engine, id, 200, &end);
  const DWORD pid = engine.ProcessId();
  CHECK(pid != 0);
  engine.Close();
  CHECK(!engine.Running());
  CHECK(Exited(pid));
  CHECK(engine.Poll().empty());
  engine.Close();  // nothing runs: no effect
  const uint32_t again = engine.Search("position startpos", 50);
  CHECK(engine.Running());
  CHECK(engine.ProcessId() != pid);
  Until(engine, again, 3000, &end);
  CHECK_EQ(int{end.kind}, int{Engine::Event::kBestMove});
}

TEST("usi engine: the real YaneuraOu answers a legal move (skipped when not built)") {
  const std::wstring exe = Beside(L"..\\..\\engine\\out\\YaneuraOu-kenzan.exe");
  if (GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) {
    std::printf("  (no engine at ..\\engine\\out; skipped)\n");
    return;
  }
  Log log;
  UsiEngine::Options options;
  options.path = exe;
  options.threads = 2;
  options.hashMb = 64;
  options.extra = {{"FV_SCALE", "24"}, {"BookFile", "no_book"}, {"EnteringKingRule", "NoEnteringKing"}};
  UsiEngine engine(options, &log);
  const char* sfen = "lnsgkgsnl/1r5b1/pppppp1pp/6p2/9/2P6/PP1PPPPPP/1B5R1/LNSGKGSNL b - 3";
  const uint32_t id = engine.Search(std::string("position sfen ") + sfen, 500);
  Engine::Event end{};
  const auto seen = Until(engine, id, 60000, &end);
  CHECK_EQ(int{end.kind}, int{Engine::Event::kBestMove});
  uint32_t deepest = 0;
  for (const auto& event : seen)
    if (event.kind == Engine::Event::kInfo) deepest = event.depth;
  std::printf("  YaneuraOu: bestmove %s at depth %u\n", end.text.c_str(), deepest);
  CHECK(deepest >= 5);
  CHECK(UsiToRecord(*FromSfen(sfen), kBlack, end.text).has_value());
}
