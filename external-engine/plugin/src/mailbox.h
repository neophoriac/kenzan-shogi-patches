// The mailbox the Kenzan Shogi patch and this plugin share in guest memory.
//
// It sits in the patch's board block, which part 1 of the patch reserves at a
// fixed guest address, so the plugin finds it without knowing where RPCS3
// loaded the Shogi module. Every word has one writer. Words are big-endian.
//
//   0x00 MAGIC     patch   'KZSE'
//   0x04 VERSION   patch   kVersion
//   0x08 HEARTBEAT plugin  counts up about every 100 ms while the plugin is attached
//   0x0c REQUEST   patch   a serial, raised for every new command
//   0x10 COMMAND   patch   kSearch or kStop
//   0x14 BOARD     patch   the board's guest address (controller + 0x1d4)
//   0x18 HISTORY   patch   the take-back list's guest address, or 0
//   0x1c COUNT     patch   moves on the board (controller + 0x28)
//   0x20           unused, 0 (version 1's difficulty)
//   0x24 REPLY     plugin  the REQUEST the words below answer
//   0x28 STATE     plugin  kSearching, kReady, kNoMove or kError
//   0x2c DEPTH     plugin  the engine's deepest finished iteration
//   0x30 RECORD    plugin  8 bytes: the suggested move as a Kenzan move record
//   0x38 ELAPSED   plugin  milliseconds searched
//   0x3c BUDGET    plugin  milliseconds the search may take
//
// Ordering: the patch writes a command's words, then REQUEST. The plugin
// writes STATE and the words it describes before REPLY when it takes up a
// request, and RECORD and DEPTH before STATE when it answers, so a reader that
// checks REPLY, then STATE, then RECORD never mixes two answers.
#pragma once

#include <cstdint>

#include "guest_memory.h"
#include "kenzan_board.h"

namespace kenzan {

class Mailbox {
 public:
  static constexpr uint32_t kAddress = 0x0f0c0040;
  static constexpr uint32_t kMagic = 0x4b5a5345;  // 'KZSE'
  static constexpr uint32_t kVersion = 2;
  static constexpr uint32_t kSize = 0x40;

  enum Offset : uint32_t {
    kMagicAt = 0x00, kVersionAt = 0x04, kHeartbeatAt = 0x08, kRequestAt = 0x0c, kCommandAt = 0x10,
    kBoardAt = 0x14, kHistoryAt = 0x18, kCountAt = 0x1c, kReplyAt = 0x24,
    kStateAt = 0x28, kDepthAt = 0x2c, kRecordAt = 0x30, kElapsedAt = 0x38, kBudgetAt = 0x3c,
  };
  enum Command : uint32_t { kSearch = 1, kStop = 2 };
  enum State : uint32_t { kIdle = 0, kSearching = 1, kReady = 2, kNoMove = 3, kError = 4 };

  struct Request {
    uint32_t serial = 0;
    uint32_t command = 0;
    uint32_t board = 0;
    uint32_t history = 0;
    uint32_t count = 0;
  };

  explicit Mailbox(const GuestMemory* guest) : guest_(guest) {}

  // True when the patch has written the magic and this protocol's version.
  // Nothing else here may be called unless this was true in the same pass.
  bool Present() const;
  bool Beat();
  // The patch's current command words. False if guest memory can't be read.
  bool ReadRequest(Request* request) const;
  // Takes up a request: clears the answer words, then publishes REPLY.
  bool Begin(uint32_t serial, uint32_t budgetMs);
  bool Progress(uint32_t depth, uint32_t elapsedMs);
  // Finishes the request REPLY already names.
  bool Answer(State state, const Record& record, uint32_t depth, uint32_t elapsedMs);
  // Answers a request that never began (for example, one the plugin can't read).
  bool Refuse(uint32_t serial);

 private:
  bool Put(uint32_t offset, uint32_t value);
  const GuestMemory* guest_;
  uint32_t heartbeat_ = 0;
};

}  // namespace kenzan
