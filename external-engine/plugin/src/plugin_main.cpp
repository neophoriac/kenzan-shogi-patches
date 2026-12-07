// kenzan-shogi-engine.asi: Ultimate ASI Loader loads it into RPCS3.
//
// DllMain only starts the worker. The worker reads the settings, opens the log,
// waits for RPCS3's guest memory, then runs the engine service until RPCS3
// closes. It writes to guest memory only after the Kenzan Shogi patch's
// mailbox appears, so in any other game it only reads one word now and then.
#include <windows.h>

#include <atomic>
#include <exception>
#include <memory>

#include "engine_service.h"
#include "guest_memory.h"
#include "plugin_log.h"
#include "settings.h"
#include "usi_engine.h"

namespace {

constexpr char kVersion[] = "1.2.0";
constexpr DWORD kTickMs = 10;
constexpr DWORD kFindMs = 250;
constexpr DWORD kIdleMs = 100;

HMODULE g_module = nullptr;
std::atomic<bool> g_stop{false};

std::wstring ModuleFolder() {
  wchar_t path[MAX_PATH] = {};
  const DWORD length = GetModuleFileNameW(g_module, path, MAX_PATH);
  std::wstring folder(path, length);
  const size_t slash = folder.find_last_of(L"\\/");
  return slash == std::wstring::npos ? L"." : folder.substr(0, slash);
}

void Run() {
  using namespace kenzan;
  const std::wstring folder = ModuleFolder();
  const Settings settings = LoadSettings(folder + L"\\kenzan-shogi-engine.ini", folder);
  Log log;
  if (settings.log) log.Open(folder + L"\\kenzan-shogi-engine.log");
  log.Line("kenzan-shogi-engine %s, pid %lu; engine %ls, %u threads, %u MB hash, %u ms a move", kVersion,
           GetCurrentProcessId(), settings.enginePath.c_str(), settings.EngineThreads(), settings.hashMb,
           settings.thinkMs);

  uint64_t base = 0;
  while (!g_stop && !(base = GuestMemory::FindBase())) Sleep(kFindMs);
  if (g_stop) return;
  log.Line("guest memory at 0x%llx", base);
  const GuestMemory guest(base);

  UsiEngine::Options options;
  options.path = settings.enginePath;
  options.threads = settings.EngineThreads();
  options.hashMb = settings.hashMb;
  options.extra = {{"FV_SCALE", std::to_string(settings.fvScale)},
                   {"BookFile", "no_book"},
                   {"EnteringKingRule", "NoEnteringKing"},
                   {"USI_Ponder", "false"},
                   // Depth reaches the card every 100 ms instead of every 300.
                   {"PvInterval", "100"}};
  UsiEngine engine(options, &log);
  EngineService service(&guest, &engine, &settings, &log);
  while (!g_stop) {
    try {
      service.Tick(GetTickCount64());
    } catch (const std::exception& error) {
      log.Line("unexpected: %s", error.what());
    }
    Sleep(service.attached() ? kTickMs : kIdleMs);
  }
}

DWORD WINAPI Worker(void*) {
  try {
    Run();
  } catch (...) {
    // Never let an exception reach RPCS3.
  }
  return 0;
}

}  // namespace

BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, void* reserved) {
  if (reason == DLL_PROCESS_ATTACH) {
    g_module = module;
    DisableThreadLibraryCalls(module);
    // Pinned: the worker's code must stay mapped until RPCS3 exits, so a
    // stray FreeLibrary can't pull it out from under the thread.
    HMODULE pinned = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
                       reinterpret_cast<LPCWSTR>(&DllMain), &pinned);
    if (HANDLE thread = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr)) CloseHandle(thread);
  } else if (reason == DLL_PROCESS_DETACH && !reserved) {
    g_stop = true;
  }
  return TRUE;
}
