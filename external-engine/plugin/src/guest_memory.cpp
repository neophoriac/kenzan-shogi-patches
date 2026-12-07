#include "guest_memory.h"

#include <windows.h>

#include <cstdlib>

namespace kenzan {
namespace {

constexpr uint64_t kSearchEnd = 0x8000'0000'0000ull;

bool Query(uint64_t address, MEMORY_BASIC_INFORMATION* info) {
  return VirtualQuery(reinterpret_cast<void*>(address), info, sizeof *info) == sizeof *info;
}

bool Copy(uint64_t from, void* to, size_t size) {
  SIZE_T done = 0;
  return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(from), to, size, &done) &&
         done == size;
}

// True when every page of [address, address + size) is committed and read-write.
// WriteProcessMemory would otherwise make a read-only page writable for the copy.
bool AlreadyWritable(uint64_t address, size_t size) {
  for (uint64_t at = address; at < address + size;) {
    MEMORY_BASIC_INFORMATION info{};
    if (!Query(at, &info) || info.State != MEM_COMMIT) return false;
    if (!(info.Protect & (PAGE_READWRITE | PAGE_EXECUTE_READWRITE)) || (info.Protect & PAGE_GUARD)) return false;
    at = reinterpret_cast<uint64_t>(info.BaseAddress) + info.RegionSize;
  }
  return true;
}

bool InGuest(uint32_t address, size_t size) {
  return size <= GuestMemory::kGuestSize && address <= GuestMemory::kGuestSize - size;
}

}  // namespace

uint64_t GuestMemory::FindBase(uint64_t first) {
  for (uint64_t address = first; address < kSearchEnd; address += kGuestSize) {
    MEMORY_BASIC_INFORMATION info{};
    if (!Query(address, &info)) return 0;
    if (info.State == MEM_FREE || reinterpret_cast<uint64_t>(info.AllocationBase) != address) continue;
    bool covered = true;
    for (uint64_t at = address; at < address + 2 * kGuestSize && covered;) {
      MEMORY_BASIC_INFORMATION part{};
      covered = Query(at, &part) && part.State != MEM_FREE;
      at = reinterpret_cast<uint64_t>(part.BaseAddress) + part.RegionSize;
    }
    if (covered) return address;
  }
  return 0;
}

bool GuestMemory::Read(uint32_t address, void* out, size_t size) const {
  return valid() && InGuest(address, size) && Copy(mirror() + address, out, size);
}

bool GuestMemory::ReadView(uint32_t address, void* out, size_t size) const {
  return valid() && InGuest(address, size) && Copy(base_ + address, out, size);
}

bool GuestMemory::Write(uint32_t address, const void* data, size_t size) const {
  if (!valid() || !InGuest(address, size) || !AlreadyWritable(mirror() + address, size)) return false;
  SIZE_T done = 0;
  return WriteProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(mirror() + address), data, size, &done) &&
         done == size;
}

bool GuestMemory::Read32(uint32_t address, uint32_t* value) const {
  uint32_t raw = 0;
  if (!Read(address, &raw, sizeof raw)) return false;
  *value = _byteswap_ulong(raw);
  return true;
}

bool GuestMemory::ReadView32(uint32_t address, uint32_t* value) const {
  uint32_t raw = 0;
  if (!ReadView(address, &raw, sizeof raw)) return false;
  *value = _byteswap_ulong(raw);
  return true;
}

bool GuestMemory::Write32(uint32_t address, uint32_t value) const {
  const uint32_t raw = _byteswap_ulong(value);
  return Write(address, &raw, sizeof raw);
}

}  // namespace kenzan
