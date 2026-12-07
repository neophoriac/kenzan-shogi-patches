// A stand-in for RPCS3's guest memory: an 8 GiB reservation whose mirror half
// (where GuestMemory reads and writes) gets pages committed on request.
#pragma once

#include <windows.h>

#include <cstdint>
#include <cstdlib>

#include "../src/guest_memory.h"

class FakeGuest {
 public:
  static constexpr uint64_t kBase = 0x80'0000'0000ull;

  FakeGuest() {
    reservation_ = VirtualAlloc(reinterpret_cast<void*>(kBase), 2 * kenzan::GuestMemory::kGuestSize, MEM_RESERVE,
                                PAGE_NOACCESS);
  }
  ~FakeGuest() {
    if (reservation_) VirtualFree(reservation_, 0, MEM_RELEASE);
  }
  FakeGuest(const FakeGuest&) = delete;
  FakeGuest& operator=(const FakeGuest&) = delete;

  bool ok() const { return reservation_ != nullptr; }
  const kenzan::GuestMemory& memory() const { return memory_; }

  bool Map(uint32_t address, uint32_t size) {
    return VirtualAlloc(At(address), size, MEM_COMMIT, PAGE_READWRITE) != nullptr;
  }
  void Unmap(uint32_t address, uint32_t size) { VirtualFree(At(address), size, MEM_DECOMMIT); }
  uint8_t* At(uint32_t address) const {
    return reinterpret_cast<uint8_t*>(kBase + kenzan::GuestMemory::kGuestSize + address);
  }
  uint32_t Get32(uint32_t address) const {
    uint32_t raw;
    std::memcpy(&raw, At(address), 4);
    return _byteswap_ulong(raw);
  }
  void Put32(uint32_t address, uint32_t value) const {
    const uint32_t raw = _byteswap_ulong(value);
    std::memcpy(At(address), &raw, 4);
  }

 private:
  void* reservation_ = nullptr;
  kenzan::GuestMemory memory_{kBase};
};
