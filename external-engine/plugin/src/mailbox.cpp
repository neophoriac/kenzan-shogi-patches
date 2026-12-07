#include "mailbox.h"

#include <atomic>
#include <cstdlib>

namespace kenzan {
namespace {

// Each Write is its own system call, so the compiler can't reorder them, and
// x86 keeps stores in order. The fence documents the intended order.
void Fence() { std::atomic_thread_fence(std::memory_order_seq_cst); }

}  // namespace

bool Mailbox::Present() const {
  uint32_t magic = 0, version = 0;
  return guest_->Read32(kAddress + kMagicAt, &magic) && magic == kMagic &&
         guest_->Read32(kAddress + kVersionAt, &version) && version == kVersion;
}

bool Mailbox::Put(uint32_t offset, uint32_t value) { return guest_->Write32(kAddress + offset, value); }

bool Mailbox::Beat() {
  uint32_t current = 0;
  if (guest_->Read32(kAddress + kHeartbeatAt, &current)) heartbeat_ = current;
  // Never 0, so a zero-filled block never reads as a live plugin.
  if (++heartbeat_ == 0) heartbeat_ = 1;
  return Put(kHeartbeatAt, heartbeat_);
}

bool Mailbox::ReadRequest(Request* request) const {
  uint32_t words[(kCountAt - kRequestAt) / 4 + 1];
  if (!guest_->Read(kAddress + kRequestAt, words, sizeof words)) return false;
  auto word = [&](uint32_t offset) { return _byteswap_ulong(words[(offset - kRequestAt) / 4]); };
  request->serial = word(kRequestAt);
  request->command = word(kCommandAt);
  request->board = word(kBoardAt);
  request->history = word(kHistoryAt);
  request->count = word(kCountAt);
  // A serial that changed while we read means the words may be mixed.
  uint32_t again = 0;
  return guest_->Read32(kAddress + kRequestAt, &again) && again == request->serial;
}

bool Mailbox::Begin(uint32_t serial, uint32_t budgetMs) {
  const Record empty{};
  bool ok = Put(kStateAt, kSearching) && Put(kDepthAt, 0) && Put(kElapsedAt, 0) && Put(kBudgetAt, budgetMs) &&
            guest_->Write(kAddress + kRecordAt, empty.data(), empty.size());
  Fence();
  return ok && Put(kReplyAt, serial);
}

bool Mailbox::Progress(uint32_t depth, uint32_t elapsedMs) {
  return Put(kDepthAt, depth) && Put(kElapsedAt, elapsedMs);
}

bool Mailbox::Answer(State state, const Record& record, uint32_t depth, uint32_t elapsedMs) {
  bool ok = guest_->Write(kAddress + kRecordAt, record.data(), record.size()) && Put(kDepthAt, depth) &&
            Put(kElapsedAt, elapsedMs);
  Fence();
  return ok && Put(kStateAt, state);
}

bool Mailbox::Refuse(uint32_t serial) {
  bool ok = Put(kStateAt, kError);
  Fence();
  return ok && Put(kReplyAt, serial);
}

}  // namespace kenzan
