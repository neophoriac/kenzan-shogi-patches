// Answers the patch's mailbox with the engine's moves.
//
// One owner for the plugin's side of the protocol: it beats the heartbeat,
// takes up each new request, reads the board and the match's moves from guest
// memory, asks the engine and writes the answer. Tick runs one pass; the
// plugin's worker thread calls it about every 10 ms. It writes nothing to
// guest memory unless the mailbox's magic and version are there in that pass.
// When the mailbox goes away (the game stopped), it detaches and closes the
// engine, so YaneuraOu doesn't hold its memory until RPCS3 closes; that pass
// waits up to a second for the engine to quit. The next request starts it
// again. Every other pass never blocks.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "engine.h"
#include "guest_memory.h"
#include "kenzan_board.h"
#include "mailbox.h"
#include "settings.h"

namespace kenzan {

class Log;

class EngineService {
 public:
  static constexpr uint64_t kBeatMs = 100;
  static constexpr uint64_t kProgressMs = 100;
  static constexpr uint32_t kMaxPlies = 512;  // the take-back list's length

  EngineService(const GuestMemory* guest, Engine* engine, const Settings* settings, Log* log);

  void Tick(uint64_t nowMs);
  bool attached() const { return attached_; }

  // The USI position for a request, from guest memory. Public for the tests.
  struct Position {
    Board board;
    std::string command;
    bool fullHistory = false;
  };
  std::optional<Position> ReadPosition(const Mailbox::Request& request, std::string* why) const;

 private:
  struct Current {
    uint32_t serial;
    uint32_t search;
    Board board;
    uint64_t startedMs;
    uint32_t depth;
  };

  void Take(const Mailbox::Request& request, uint64_t now);
  void Handle(const Engine::Event& event, uint64_t now);
  void Finish(Mailbox::State state, const Record& record, uint64_t now);

  const GuestMemory* guest_;
  Mailbox mailbox_;
  Engine* engine_;
  const Settings* settings_;
  Log* log_;
  bool attached_ = false;
  uint32_t handled_ = 0;
  uint64_t nextBeat_ = 0;
  uint64_t nextProgress_ = 0;
  std::optional<Current> current_;
};

}  // namespace kenzan
