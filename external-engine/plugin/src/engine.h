// What the engine service needs from a shogi engine. UsiEngine runs a real USI
// engine process; the tests use a stand-in.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace kenzan {

class Engine {
 public:
  struct Event {
    enum Kind { kInfo, kBestMove, kFailed } kind;
    uint32_t search;   // the id Search returned
    uint32_t depth;    // kInfo: the deepest finished iteration so far
    std::string text;  // kBestMove: the move ("resign" and "win" too); kFailed: why
  };

  virtual ~Engine() = default;
  // Queues a search of `position` (a USI position command) for `movetimeMs`
  // and returns its id, never 0. A search already running is stopped first;
  // a queued one that never started is dropped without events.
  virtual uint32_t Search(const std::string& position, uint32_t movetimeMs) = 0;
  // Drops the queued search and stops the running one early. A stopped
  // search still reports its kBestMove.
  virtual void Stop() = 0;
  // Advances the engine without blocking and returns what happened since
  // the last call. Every search that starts ends in kBestMove or kFailed,
  // unless Close drops it first.
  virtual std::vector<Event> Poll() = 0;
  // Ends the engine, if it runs, and drops every search without further
  // events, freeing what the engine holds. The next Search starts it again.
  virtual void Close() = 0;
};

}  // namespace kenzan
