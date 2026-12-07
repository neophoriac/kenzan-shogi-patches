// Finds RPCS3's guest memory from inside the RPCS3 process and reads and writes it.
//
// RPCS3 (rpcs3/Emu/Memory/vm.cpp) reserves 8 GiB at the first free 4 GiB-aligned
// address from 0x3'0000'0000. The first 4 GiB is the guest view (g_base_addr). The
// next 4 GiB (g_sudo_addr) mirrors the same pages and is always writable where they
// are mapped. Ultimate ASI Loader starts plugins before RPCS3 makes that
// reservation, so callers retry Find() until it succeeds.
//
// Every access goes through ReadProcessMemory / WriteProcessMemory on this process.
// They fail cleanly when a page is unmapped, even if RPCS3 unmaps it between our
// check and the copy (a game stopping). A plain pointer access would fault, and
// RPCS3's exception handler, not ours, would see the fault in its guest memory.
// Guest words are big-endian; Read32 and Write32 convert.
#pragma once

#include <cstddef>
#include <cstdint>

namespace kenzan {

class GuestMemory {
 public:
  static constexpr uint64_t kFirstBase = 0x3'0000'0000ull;
  static constexpr uint64_t kGuestSize = 0x1'0000'0000ull;

  // The first 4 GiB-aligned address from kFirstBase where a reservation starts
  // exactly and covers the next 8 GiB, or 0. A block that merely spans an aligned
  // address belongs to someone else and is skipped.
  static uint64_t FindBase(uint64_t first = kFirstBase);

  GuestMemory() = default;
  explicit GuestMemory(uint64_t base) : base_(base) {}

  bool valid() const { return base_ != 0; }
  uint64_t base() const { return base_; }
  uint64_t mirror() const { return base_ + kGuestSize; }

  // Copies guest bytes through the mirror. False if any byte is unmapped.
  bool Read(uint32_t address, void* out, size_t size) const;
  // Copies bytes into guest memory through the mirror, only where the mirror page
  // is already writable, so it never changes a page's protection.
  bool Write(uint32_t address, const void* data, size_t size) const;
  // Reads through the normal guest view (for checks that both views agree).
  bool ReadView(uint32_t address, void* out, size_t size) const;

  bool Read32(uint32_t address, uint32_t* value) const;
  bool Write32(uint32_t address, uint32_t value) const;
  bool ReadView32(uint32_t address, uint32_t* value) const;

 private:
  uint64_t base_ = 0;
};

}  // namespace kenzan
