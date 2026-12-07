// A USI engine in its own process, started on the first search and ended by
// Close (or when this object goes).
//
// The process runs hidden at below-normal priority, in a Job object that ends
// it when this process closes, even after a crash. Its working folder is the
// engine's own, so YaneuraOu finds its "eval" folder. A reader thread collects
// the engine's lines; everything else runs on the caller's thread in Poll,
// which never blocks, so the plugin's heartbeat keeps going while the engine
// loads or searches. If the engine dies or stops answering, the searches in
// flight fail and the next Search starts a new process.
#pragma once

#include <windows.h>

#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "engine.h"

namespace kenzan {

class Log;

class UsiEngine : public Engine {
 public:
  struct Options {
    std::wstring path;
    uint32_t threads = 1;
    uint32_t hashMb = 256;
    // Extra "setoption" lines (name, value) sent after the standard ones.
    std::vector<std::pair<std::string, std::string>> extra;
    uint64_t handshakeMs = 60000;  // usi, then isready (which loads the evaluation)
    uint64_t stopGraceMs = 3000;   // past the think time, then "stop"
    uint64_t killGraceMs = 8000;   // past the think time, then the process ends
  };

  UsiEngine(Options options, Log* log);
  ~UsiEngine() override;
  UsiEngine(const UsiEngine&) = delete;
  UsiEngine& operator=(const UsiEngine&) = delete;

  uint32_t Search(const std::string& position, uint32_t movetimeMs) override;
  void Stop() override;
  std::vector<Event> Poll() override;
  // Sends "quit", waits up to a second, then ends the process.
  void Close() override;

  bool Running() const { return process_ != nullptr; }
  DWORD ProcessId() const { return process_ ? GetProcessId(process_) : 0; }

 private:
  enum class Phase { kNone, kUsi, kReady, kIdle, kSearching };
  struct Job {
    uint32_t id = 0;
    std::string position;
    uint32_t movetimeMs = 0;
    uint64_t startedMs = 0;
    bool stopSent = false;
  };

  bool Launch(std::string* why);
  void Shutdown(bool polite);
  void Send(const std::string& line);
  void ReadLoop();
  void Fail(std::vector<Event>* events, const std::string& why);
  void StartQueued();

  Options options_;
  Log* log_;
  HANDLE job_ = nullptr;
  HANDLE process_ = nullptr;
  HANDLE input_ = nullptr;   // our end of the engine's stdin
  HANDLE output_ = nullptr;  // our end of the engine's stdout and stderr
  std::thread reader_;
  std::mutex mutex_;
  std::deque<std::string> lines_;
  bool ended_ = false;       // the reader saw the pipe close

  Phase phase_ = Phase::kNone;
  uint64_t deadlineMs_ = 0;
  uint32_t nextId_ = 0;
  std::optional<Job> queued_;
  std::optional<Job> running_;
  std::vector<Event> pending_;  // events raised outside Poll
};

}  // namespace kenzan
