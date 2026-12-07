#include "usi_engine.h"

#include <sstream>
#include <vector>

#include "plugin_log.h"

namespace kenzan {
namespace {

uint64_t Now() { return GetTickCount64(); }

std::string Narrow(const std::wstring& text) {
  if (text.empty()) return {};
  const int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
  std::string out(size > 0 ? size - 1 : 0, '\0');
  if (size > 1) WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, out.data(), size, nullptr, nullptr);
  return out;
}

bool StartsWith(const std::string& line, const char* prefix) { return line.rfind(prefix, 0) == 0; }

// "info depth 12 seldepth 18 ..." gives 12; info strings and lines without a depth give 0.
uint32_t InfoDepth(const std::string& line) {
  std::istringstream words(line);
  std::string word;
  words >> word;  // info
  while (words >> word) {
    if (word == "string") return 0;
    if (word == "depth") {
      uint32_t depth = 0;
      return words >> depth ? depth : 0;
    }
  }
  return 0;
}

std::string SecondWord(const std::string& line) {
  std::istringstream words(line);
  std::string word;
  words >> word >> word;
  return word;
}

}  // namespace

UsiEngine::UsiEngine(Options options, Log* log) : options_(std::move(options)), log_(log) {}

UsiEngine::~UsiEngine() {
  Shutdown(true);
  if (job_) CloseHandle(job_);
}

bool UsiEngine::Launch(std::string* why) {
  SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
  HANDLE childIn = nullptr, ourIn = nullptr, ourOut = nullptr, childOut = nullptr;
  if (!CreatePipe(&childIn, &ourIn, &inherit, 0)) {
    *why = "no pipe, error " + std::to_string(GetLastError());
    return false;
  }
  if (!CreatePipe(&ourOut, &childOut, &inherit, 0)) {
    *why = "no pipe, error " + std::to_string(GetLastError());
    CloseHandle(childIn);
    CloseHandle(ourIn);
    return false;
  }
  SetHandleInformation(ourIn, HANDLE_FLAG_INHERIT, 0);
  SetHandleInformation(ourOut, HANDLE_FLAG_INHERIT, 0);

  // The engine inherits its two pipe ends and nothing else of RPCS3's.
  SIZE_T size = 0;
  InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
  std::vector<char> buffer(size);
  auto* attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(buffer.data());
  HANDLE inherited[] = {childIn, childOut};
  const bool listed = InitializeProcThreadAttributeList(attributes, 1, 0, &size) &&
                      UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherited,
                                                sizeof inherited, nullptr, nullptr);
  STARTUPINFOEXW startup{};
  startup.StartupInfo.cb = sizeof startup;
  startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
  startup.StartupInfo.hStdInput = childIn;
  startup.StartupInfo.hStdOutput = childOut;
  startup.StartupInfo.hStdError = childOut;
  startup.lpAttributeList = listed ? attributes : nullptr;

  const std::wstring& path = options_.path;
  const size_t slash = path.find_last_of(L"\\/");
  const std::wstring folder = slash == std::wstring::npos ? L"." : path.substr(0, slash);
  std::wstring command = L"\"" + path + L"\"";
  PROCESS_INFORMATION process{};
  const DWORD flags = CREATE_SUSPENDED | CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS |
                      (listed ? EXTENDED_STARTUPINFO_PRESENT : 0);
  const BOOL started = CreateProcessW(path.c_str(), command.data(), nullptr, nullptr, TRUE, flags, nullptr,
                                      folder.c_str(), &startup.StartupInfo, &process);
  const DWORD error = GetLastError();
  if (listed) DeleteProcThreadAttributeList(attributes);
  CloseHandle(childIn);
  CloseHandle(childOut);
  if (!started) {
    *why = "can't start " + Narrow(path) + ", error " + std::to_string(error);
    CloseHandle(ourIn);
    CloseHandle(ourOut);
    return false;
  }

  if (!job_) {
    job_ = CreateJobObjectW(nullptr, nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (job_) SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &limits, sizeof limits);
  }
  if (!job_ || !AssignProcessToJobObject(job_, process.hProcess))
    log_->Line("engine: not in a job (error %lu); it ends with the plugin but not after a crash", GetLastError());
  ResumeThread(process.hThread);
  CloseHandle(process.hThread);

  process_ = process.hProcess;
  input_ = ourIn;
  output_ = ourOut;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    lines_.clear();
    ended_ = false;
  }
  reader_ = std::thread(&UsiEngine::ReadLoop, this);
  log_->Line("engine: started %s (pid %lu)", Narrow(path).c_str(), process.dwProcessId);
  return true;
}

void UsiEngine::Shutdown(bool polite) {
  if (!process_) return;
  if (polite) {
    Send("quit");
    WaitForSingleObject(process_, 1000);
  }
  if (WaitForSingleObject(process_, 0) == WAIT_TIMEOUT) {
    TerminateProcess(process_, 1);
    WaitForSingleObject(process_, 2000);
  }
  CloseHandle(input_);
  // The pipe closes with the process; cancel the read in case something else holds it open.
  CancelSynchronousIo(reader_.native_handle());
  reader_.join();
  CloseHandle(output_);
  CloseHandle(process_);
  process_ = input_ = output_ = nullptr;
  phase_ = Phase::kNone;
}

void UsiEngine::Send(const std::string& line) {
  if (!input_) return;
  const std::string text = line + "\n";
  DWORD written = 0;
  WriteFile(input_, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
}

void UsiEngine::ReadLoop() {
  std::string partial;
  char buffer[4096];
  DWORD got = 0;
  while (ReadFile(output_, buffer, sizeof buffer, &got, nullptr) && got) {
    partial.append(buffer, got);
    std::lock_guard<std::mutex> lock(mutex_);
    for (size_t end; (end = partial.find('\n')) != std::string::npos; partial.erase(0, end + 1)) {
      std::string line = partial.substr(0, end);
      if (!line.empty() && line.back() == '\r') line.pop_back();
      lines_.push_back(std::move(line));
    }
    if (partial.size() > 0x10000) partial.clear();  // no engine line is this long
  }
  std::lock_guard<std::mutex> lock(mutex_);
  ended_ = true;
}

uint32_t UsiEngine::Search(const std::string& position, uint32_t movetimeMs) {
  uint32_t id = ++nextId_;
  if (id == 0) id = ++nextId_;
  queued_ = Job{id, position, movetimeMs};
  if (phase_ == Phase::kNone) {
    std::string why;
    if (!Launch(&why)) {
      log_->Line("engine: %s", why.c_str());
      pending_.push_back({Event::kFailed, id, 0, why});
      queued_.reset();
      return id;
    }
    Send("usi");
    phase_ = Phase::kUsi;
    deadlineMs_ = Now() + options_.handshakeMs;
  } else if (phase_ == Phase::kSearching && running_ && !running_->stopSent) {
    Send("stop");
    running_->stopSent = true;
  } else if (phase_ == Phase::kIdle) {
    StartQueued();
  }
  return id;
}

void UsiEngine::Stop() {
  queued_.reset();
  if (phase_ == Phase::kSearching && running_ && !running_->stopSent) {
    Send("stop");
    running_->stopSent = true;
  }
}

void UsiEngine::Close() {
  queued_.reset();
  running_.reset();
  pending_.clear();
  if (!process_) return;
  const DWORD pid = GetProcessId(process_);
  Shutdown(true);
  log_->Line("engine: ended (pid %lu)", pid);
}

void UsiEngine::StartQueued() {
  running_ = std::move(queued_);
  queued_.reset();
  running_->startedMs = Now();
  Send(running_->position);
  Send("go movetime " + std::to_string(running_->movetimeMs));
  phase_ = Phase::kSearching;
}

void UsiEngine::Fail(std::vector<Event>* events, const std::string& why) {
  log_->Line("engine: %s", why.c_str());
  Shutdown(false);
  for (auto* job : {&running_, &queued_}) {
    if (*job) events->push_back({Event::kFailed, (*job)->id, 0, why});
    job->reset();
  }
}

std::vector<Engine::Event> UsiEngine::Poll() {
  std::vector<Event> events;
  events.swap(pending_);
  std::deque<std::string> lines;
  bool ended = false;
  {
    std::lock_guard<std::mutex> lock(mutex_);
    lines.swap(lines_);
    ended = ended_;
  }
  for (const std::string& line : lines) {
    if (phase_ == Phase::kUsi && line == "usiok") {
      Send("setoption name Threads value " + std::to_string(options_.threads));
      Send("setoption name USI_Hash value " + std::to_string(options_.hashMb));
      for (const auto& [name, value] : options_.extra) Send("setoption name " + name + " value " + value);
      Send("isready");
      phase_ = Phase::kReady;
    } else if (phase_ == Phase::kReady && line == "readyok") {
      Send("usinewgame");
      phase_ = Phase::kIdle;
      log_->Line("engine: ready after %llu ms", Now() + options_.handshakeMs - deadlineMs_);
    } else if (phase_ == Phase::kSearching && running_) {
      if (StartsWith(line, "info ")) {
        if (const uint32_t depth = InfoDepth(line)) events.push_back({Event::kInfo, running_->id, depth, {}});
      } else if (StartsWith(line, "bestmove")) {
        events.push_back({Event::kBestMove, running_->id, 0, SecondWord(line)});
        running_.reset();
        phase_ = Phase::kIdle;
      }
    } else if (StartsWith(line, "info string Error") || StartsWith(line, "Error")) {
      log_->Line("engine says: %s", line.c_str());
    }
  }
  if (process_ && ended) {
    Fail(&events, "the engine closed");
    return events;
  }
  const uint64_t now = Now();
  if ((phase_ == Phase::kUsi || phase_ == Phase::kReady) && now > deadlineMs_) {
    Fail(&events, "the engine didn't get ready in time");
  } else if (phase_ == Phase::kSearching && running_) {
    const uint64_t over = now - running_->startedMs;
    if (over > running_->movetimeMs + options_.killGraceMs) {
      Fail(&events, "the engine didn't answer");
    } else if (over > running_->movetimeMs + options_.stopGraceMs && !running_->stopSent) {
      Send("stop");
      running_->stopSent = true;
    }
  }
  if (phase_ == Phase::kIdle && queued_) StartQueued();
  return events;
}

}  // namespace kenzan
