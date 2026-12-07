// GuestMemory against fake reservations laid out the way RPCS3 lays out its own.
#include <windows.h>

#include <atomic>
#include <thread>

#include "../src/guest_memory.h"
#include "check.h"

using namespace kenzan;

namespace {

constexpr uint64_t kGiB = 0x4000'0000ull;
constexpr uint32_t kBlock = 0x0f0c0000;  // the patch's board block

void* Reserve(uint64_t address, uint64_t size) {
  return VirtualAlloc(reinterpret_cast<void*>(address), size, MEM_RESERVE, PAGE_NOACCESS);
}

}  // namespace

TEST("guest memory: finds the exact 8 GiB reservation and skips lookalikes") {
  const uint64_t first = 0x40'0000'0000ull;
  // A block straddling the first aligned address, an exact block that is too
  // short, then the real one.
  void* straddle = Reserve(first - 0x10000, 0x20000);
  void* small = Reserve(first + 4 * kGiB, kGiB);
  void* real = Reserve(first + 8 * kGiB, 8 * kGiB);
  CHECK(straddle && small && real);
  if (straddle && small && real) CHECK_EQ(GuestMemory::FindBase(first), first + 8 * kGiB);
  for (void* block : {straddle, small, real})
    if (block) VirtualFree(block, 0, MEM_RELEASE);
  CHECK(GuestMemory::FindBase(first) != first + 8 * kGiB);  // gone once released
}

TEST("guest memory: reads and writes go through the mirror, big-endian, and never widen access") {
  const uint64_t base = 0x50'0000'0000ull;
  void* reservation = Reserve(base, 8 * kGiB);
  CHECK(reservation != nullptr);
  if (!reservation) return;
  const GuestMemory guest(base);
  auto* page = static_cast<uint8_t*>(VirtualAlloc(reinterpret_cast<void*>(guest.mirror() + kBlock), 0x1000,
                                                  MEM_COMMIT, PAGE_READWRITE));
  CHECK(page != nullptr);
  if (page) {
    CHECK(guest.Write32(kBlock + 0x40, 0x4b5a5345));  // 'KZSE'
    CHECK(page[0x40] == 'K' && page[0x41] == 'Z' && page[0x42] == 'S' && page[0x43] == 'E');
    uint32_t value = 0;
    CHECK(guest.Read32(kBlock + 0x40, &value));
    CHECK_EQ(value, uint32_t{0x4b5a5345});
    // Off the end of the committed page, and off the end of the guest space.
    CHECK(!guest.Read(kBlock + 0xffe, &value, 4));
    CHECK(!guest.Read(0xfffffffe, &value, 4));
    CHECK(!guest.Write32(kBlock + 0x1000, 1));
    // A read-only page is not written and stays read-only.
    DWORD old = 0;
    VirtualProtect(page, 0x1000, PAGE_READONLY, &old);
    CHECK(!guest.Write32(kBlock + 0x40, 0));
    MEMORY_BASIC_INFORMATION info{};
    VirtualQuery(page, &info, sizeof info);
    CHECK_EQ(info.Protect, DWORD{PAGE_READONLY});
    CHECK(guest.Read32(kBlock + 0x40, &value) && value == 0x4b5a5345);
    // Decommitted, as when a game stops: reads fail instead of faulting.
    VirtualFree(page, 0x1000, MEM_DECOMMIT);
    CHECK(!guest.Read32(kBlock + 0x40, &value));
  }
  CHECK(!GuestMemory().Read32(kBlock, nullptr));
  VirtualFree(reservation, 0, MEM_RELEASE);
}

TEST("guest memory: the view and the mirror show the same shared page") {
  const uint64_t base = 0x60'0000'0000ull;
  HANDLE section = CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, 0x10000, nullptr);
  CHECK(section != nullptr);
  if (!section) return;
  void* view = MapViewOfFileEx(section, FILE_MAP_READ, 0, 0, 0x10000, reinterpret_cast<void*>(base + kBlock));
  void* mirror = MapViewOfFileEx(section, FILE_MAP_WRITE, 0, 0, 0x10000,
                                 reinterpret_cast<void*>(base + GuestMemory::kGuestSize + kBlock));
  CHECK(view && mirror);
  if (view && mirror) {
    const GuestMemory guest(base);
    CHECK(guest.Write32(kBlock + 0x80, 0x4b5a5042));
    uint32_t seen = 0;
    CHECK(guest.ReadView32(kBlock + 0x80, &seen));
    CHECK_EQ(seen, uint32_t{0x4b5a5042});
  }
  if (view) UnmapViewOfFile(view);
  if (mirror) UnmapViewOfFile(mirror);
  CloseHandle(section);
}

TEST("guest memory: reads survive pages vanishing underneath them") {
  const uint64_t base = 0x70'0000'0000ull;
  void* reservation = Reserve(base, 8 * kGiB);
  CHECK(reservation != nullptr);
  if (!reservation) return;
  const GuestMemory guest(base);
  void* page = reinterpret_cast<void*>(guest.mirror() + kBlock);
  std::atomic<bool> stop{false};
  std::thread flipper([&] {
    while (!stop) {
      if (VirtualAlloc(page, 0x10000, MEM_COMMIT, PAGE_READWRITE)) VirtualFree(page, 0x10000, MEM_DECOMMIT);
    }
  });
  int read = 0, refused = 0;
  uint8_t buffer[0x800];
  const ULONGLONG until = GetTickCount64() + 300;
  while (GetTickCount64() < until) {
    if (guest.Read(kBlock + 0x7c00, buffer, sizeof buffer)) read++; else refused++;
    guest.Write32(kBlock + 0x40, 1);
  }
  stop = true;
  flipper.join();
  CHECK(read + refused > 1000);
  CHECK(refused > 0);
  VirtualFree(reservation, 0, MEM_RELEASE);
}
