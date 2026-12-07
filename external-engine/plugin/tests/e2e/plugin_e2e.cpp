// End-to-end check of the built plugin outside RPCS3: this program reserves guest
// memory where RPCS3 would, loads out\kenzan-shogi-engine.asi from a temporary
// folder with its own ini, and plays the patch's side of the mailbox against the
// real engine. Usage: plugin-e2e.exe <plugin.asi> <engine.exe>
#include <windows.h>
#include <tlhelp32.h>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../src/kenzan_board.h"
#include "../../src/mailbox.h"

using namespace kenzan;

namespace {

constexpr uint64_t kBase = 0x3'0000'0000ull;
constexpr uint64_t kMirror = kBase + 0x1'0000'0000ull;
constexpr uint32_t kBlock = 0x0f0c0000, kMail = Mailbox::kAddress;
constexpr uint32_t kBoardAt = 0x40000000, kHistoryAt = 0x40010000;
int failures = 0;

uint8_t* At(uint32_t address) { return reinterpret_cast<uint8_t*>(kMirror + address); }
uint32_t Get(uint32_t offset) {
  uint32_t raw;
  std::memcpy(&raw, At(kMail + offset), 4);
  return _byteswap_ulong(raw);
}
void Put(uint32_t offset, uint32_t value) {
  const uint32_t raw = _byteswap_ulong(value);
  std::memcpy(At(kMail + offset), &raw, 4);
}
void Expect(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) failures++;
}
template <typename F>
bool WaitFor(F done, DWORD ms) {
  const ULONGLONG until = GetTickCount64() + ms;
  while (GetTickCount64() < until) {
    if (done()) return true;
    Sleep(5);
  }
  return done();
}
uint32_t Ask(uint32_t command, uint32_t count) {
  Put(Mailbox::kCommandAt, command);
  Put(Mailbox::kBoardAt, kBoardAt);
  Put(Mailbox::kHistoryAt, kHistoryAt);
  Put(Mailbox::kCountAt, count);
  MemoryBarrier();
  const uint32_t serial = Get(Mailbox::kRequestAt) + 1;
  Put(Mailbox::kRequestAt, serial);
  return serial;
}
bool Answered(uint32_t serial) {
  return Get(Mailbox::kReplyAt) == serial && Get(Mailbox::kStateAt) >= Mailbox::kReady;
}
// Whether the engine runs: the plugin starts it, so it is this process's only child.
bool EngineRunning() {
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return false;
  PROCESSENTRY32W entry{};
  entry.dwSize = sizeof entry;
  bool found = false;
  for (BOOL more = Process32FirstW(snapshot, &entry); more && !found; more = Process32NextW(snapshot, &entry))
    found = entry.th32ParentProcessID == GetCurrentProcessId();
  CloseHandle(snapshot);
  return found;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  // Guest memory as RPCS3 lays it out: an 8 GiB reservation, mirror pages committed.
  if (!VirtualAlloc(reinterpret_cast<void*>(kBase), 0x2'0000'0000ull, MEM_RESERVE, PAGE_NOACCESS)) {
    std::printf("can't reserve 0x300000000 in this process\n");
    return 2;
  }
  for (uint32_t address : {kBlock, kBoardAt, kHistoryAt})
    VirtualAlloc(At(address), 0x10000, MEM_COMMIT, PAGE_READWRITE);

  // The plugin in its own folder with an ini, as a player would install it.
  wchar_t temp[MAX_PATH];
  GetTempPathW(MAX_PATH, temp);
  const std::wstring folder = std::wstring(temp) + L"kenzan-shogi-engine-e2e";
  CreateDirectoryW(folder.c_str(), nullptr);
  wchar_t source[MAX_PATH], engine[MAX_PATH];
  MultiByteToWideChar(CP_ACP, 0, argv[1], -1, source, MAX_PATH);
  MultiByteToWideChar(CP_ACP, 0, argv[2], -1, engine, MAX_PATH);
  const std::wstring plugin = folder + L"\\kenzan-shogi-engine.asi";
  CopyFileW(source, plugin.c_str(), FALSE);
  const std::wstring ini = folder + L"\\kenzan-shogi-engine.ini";
  WritePrivateProfileStringW(L"Engine", L"Path", engine, ini.c_str());
  WritePrivateProfileStringW(L"Engine", L"Threads", L"2", ini.c_str());
  WritePrivateProfileStringW(L"Engine", L"ThinkMs", L"1000", ini.c_str());

  if (!LoadLibraryW(plugin.c_str())) {
    std::printf("LoadLibrary failed: %lu\n", GetLastError());
    return 2;
  }
  Sleep(800);
  bool silent = true;
  for (uint32_t i = 0; i < 0x100; i++) silent &= At(kBlock)[i] == 0;
  Expect(silent, "the plugin writes nothing before the magic appears");

  Put(Mailbox::kMagicAt, Mailbox::kMagic);
  Put(Mailbox::kVersionAt, Mailbox::kVersion);
  Expect(WaitFor([] { return Get(Mailbox::kHeartbeatAt) != 0; }, 2000), "a heartbeat once the magic appears");
  const uint32_t beat = Get(Mailbox::kHeartbeatAt);
  Sleep(1000);
  const uint32_t beats = Get(Mailbox::kHeartbeatAt) - beat;
  std::printf("     %u beats in one second\n", beats);
  Expect(beats >= 8 && beats <= 12, "about ten beats a second");

  // The board after 7g7f 3c3d with Kiryu to move, and the take-back list.
  Board board = *FromSfen("lnsgkgsnl/1r5b1/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL b - 1");
  uint8_t side = kBlack;
  int ply = 0;
  for (const char* usi : {"7g7f", "3c3d"}) {
    const auto record = *UsiToRecord(board, side, usi);
    ApplyRecord(&board, record);
    std::memcpy(At(kHistoryAt + 8 * ply++), record.data(), 8);
    side = side == kBlack ? kWhite : kBlack;
  }
  board.ply = 2;
  const auto bytes = EncodeBoard(board);
  std::memcpy(At(kBoardAt), bytes.data(), bytes.size());

  ULONGLONG start = GetTickCount64();
  uint32_t serial = Ask(Mailbox::kSearch, 2);
  Expect(WaitFor([&] { return Get(Mailbox::kReplyAt) == serial; }, 500), "the request is taken up at once");
  Expect(WaitFor([&] { return Answered(serial); }, 90000), "the first answer arrives (engine start included)");
  Record record;
  std::memcpy(record.data(), At(kMail + Mailbox::kRecordAt), 8);
  const auto usi = RecordToUsi(record);
  std::printf("     state %u, move %s, depth %u, %u ms of %u, %llu ms in all\n", Get(Mailbox::kStateAt),
              usi.value_or("?").c_str(), Get(Mailbox::kDepthAt), Get(Mailbox::kElapsedAt), Get(Mailbox::kBudgetAt),
              GetTickCount64() - start);
  Expect(Get(Mailbox::kStateAt) == Mailbox::kReady && usi && UsiToRecord(board, kBlack, *usi) == record,
         "a ready answer whose record fits the board");

  // Stopped once it reports a depth: no answer for it, even after its think time.
  serial = Ask(Mailbox::kSearch, 2);
  start = GetTickCount64();
  Expect(WaitFor([&] {
           return Get(Mailbox::kReplyAt) == serial && Get(Mailbox::kStateAt) == Mailbox::kSearching &&
                  Get(Mailbox::kDepthAt) > 0;
         }, 1500),
         "progress is reported while searching");
  std::printf("     depth %u after %llu ms\n", Get(Mailbox::kDepthAt), GetTickCount64() - start);
  Ask(Mailbox::kStop, 0);
  Sleep(2000);
  Expect(Get(Mailbox::kReplyAt) == serial && Get(Mailbox::kStateAt) == Mailbox::kSearching,
         "a stopped search is never answered");
  start = GetTickCount64();
  serial = Ask(Mailbox::kSearch, 2);
  Expect(WaitFor([&] { return Answered(serial); }, 3000), "the next request is answered after the think time");
  std::printf("     answered in %llu ms\n", GetTickCount64() - start);

  // The game stops: the block goes away, so the plugin detaches and ends the engine.
  Expect(EngineRunning(), "the engine runs while the game does");
  start = GetTickCount64();
  VirtualFree(At(kBlock), 0x10000, MEM_DECOMMIT);
  Expect(WaitFor([] { return !EngineRunning(); }, 5000),
         "when the game stops, the engine process ends");
  std::printf("     ended %llu ms after the block went\n", GetTickCount64() - start);
  VirtualAlloc(At(kBlock), 0x10000, MEM_COMMIT, PAGE_READWRITE);
  Sleep(500);
  silent = true;
  for (uint32_t i = 0; i < 0x100; i++) silent &= At(kBlock)[i] == 0;
  Expect(silent, "after the block comes back empty, the plugin writes nothing");

  // A new game: the plugin attaches again, and its first request starts the engine again.
  Put(Mailbox::kMagicAt, Mailbox::kMagic);
  Put(Mailbox::kVersionAt, Mailbox::kVersion);
  Expect(WaitFor([] { return Get(Mailbox::kHeartbeatAt) != 0; }, 2000), "a heartbeat after the new game's magic");
  start = GetTickCount64();
  serial = Ask(Mailbox::kSearch, 2);
  Expect(WaitFor([&] { return Answered(serial); }, 90000) && Get(Mailbox::kStateAt) == Mailbox::kReady,
         "the new game's first request starts the engine again and is answered");
  std::printf("     answered in %llu ms\n", GetTickCount64() - start);

  std::printf("--- plugin log ---\n");
  FILE* log = _wfsopen((folder + L"\\kenzan-shogi-engine.log").c_str(), L"r", _SH_DENYNO);
  if (log) {
    char line[4096];
    while (std::fgets(line, sizeof line, log)) std::fputs(line, stdout);
    std::fclose(log);
  }
  std::printf("%d failed\n", failures);
  std::fflush(stdout);
  TerminateProcess(GetCurrentProcess(), failures ? 1 : 0);  // as RPCS3 closing: the job ends the engine
}
