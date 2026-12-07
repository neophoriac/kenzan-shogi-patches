// EngineService against a fake guest and a stand-in engine. The test plays the
// patch's part: it writes the mailbox's magic and requests as the driver will.
#include <cstring>
#include <string>
#include <vector>

#include "../src/engine_service.h"
#include "../src/plugin_log.h"
#include "check.h"
#include "fake_guest.h"

using namespace kenzan;

namespace {

constexpr uint32_t kBlock = 0x0f0c0000;
constexpr uint32_t kMail = Mailbox::kAddress;
constexpr uint32_t kBoardAt = 0x40000000;    // where the test puts the board
constexpr uint32_t kHistoryAt = 0x40010000;  // and the take-back list
const char* kStart = "lnsgkgsnl/1r5b1/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL b - 1";

class FakeEngine : public Engine {
 public:
  struct Call {
    std::string position;
    uint32_t ms;
    uint32_t id;
  };
  std::vector<Call> searches;
  int stops = 0;
  int closes = 0;
  std::vector<Event> next;

  uint32_t Search(const std::string& position, uint32_t ms) override {
    searches.push_back({position, ms, static_cast<uint32_t>(searches.size() + 1)});
    return searches.back().id;
  }
  void Stop() override { stops++; }
  void Close() override { closes++; }
  std::vector<Event> Poll() override {
    std::vector<Event> out;
    out.swap(next);
    return out;
  }
};

struct Rig {
  FakeGuest guest;
  FakeEngine engine;
  Settings settings;
  Log log;
  EngineService service{&guest.memory(), &engine, &settings, &log};
  uint64_t now = 1000;

  Rig() {
    guest.Map(kBlock, 0x10000);
    guest.Map(kBoardAt, 0x1000);
    guest.Map(kHistoryAt, 0x1000);
  }
  void Magic(uint32_t version = Mailbox::kVersion) {
    guest.Put32(kMail + Mailbox::kMagicAt, Mailbox::kMagic);
    guest.Put32(kMail + Mailbox::kVersionAt, version);
  }
  void Tick(int times = 1, uint64_t step = 10) {
    for (int i = 0; i < times; i++) {
      service.Tick(now);
      now += step;
    }
  }
  uint32_t Mail(uint32_t offset) const { return guest.Get32(kMail + offset); }
  // The driver's request: the words, then the serial.
  uint32_t Ask(uint32_t command, uint32_t count = 0, uint32_t history = kHistoryAt) {
    guest.Put32(kMail + Mailbox::kCommandAt, command);
    guest.Put32(kMail + Mailbox::kBoardAt, kBoardAt);
    guest.Put32(kMail + Mailbox::kHistoryAt, history);
    guest.Put32(kMail + Mailbox::kCountAt, count);
    const uint32_t serial = Mail(Mailbox::kRequestAt) + 1;
    guest.Put32(kMail + Mailbox::kRequestAt, serial);
    return serial;
  }
  void PutBoard(const Board& board) {
    const auto bytes = EncodeBoard(board);
    std::memcpy(guest.At(kBoardAt), bytes.data(), bytes.size());
  }
  // Plays USI moves from the start, keeps the records as the take-back list does.
  Board Play(const std::vector<const char*>& moves, uint8_t first = kBlack) {
    Board board = *FromSfen(kStart);
    uint8_t side = first;
    for (size_t i = 0; i < moves.size(); i++) {
      const auto record = UsiToRecord(board, side, moves[i]);
      CHECK(record && ApplyRecord(&board, *record));
      if (record) std::memcpy(guest.At(kHistoryAt + 8 * static_cast<uint32_t>(i)), record->data(), 8);
      side = side == kBlack ? kWhite : kBlack;
    }
    board.ply = static_cast<uint32_t>(moves.size());
    PutBoard(board);
    return board;
  }
  bool BlockIsZero() const {
    for (uint32_t i = 0; i < 0x100; i++)
      if (guest.At(kBlock)[i] != 0 && !(i >= 0x40 && i < 0x48)) return false;  // the magic is the test's own
    return true;
  }
};

}  // namespace

TEST("service: stays silent until the patch's magic and version appear") {
  Rig rig;
  CHECK(rig.guest.ok());
  rig.Tick(50);
  CHECK(rig.BlockIsZero());
  rig.Magic(1);  // another protocol version (1 had a difficulty)
  rig.Tick(50);
  CHECK(rig.BlockIsZero());
  CHECK(!rig.service.attached());
  rig.guest.Unmap(kBlock, 0x10000);  // no board block at all
  rig.Tick(5);
  CHECK(!rig.service.attached());
}

TEST("service: beats about every 100 ms and leaves earlier requests alone") {
  Rig rig;
  rig.Magic();
  rig.Ask(Mailbox::kSearch);  // from before the plugin attached
  rig.Tick(100);              // one second
  CHECK(rig.service.attached());
  const uint32_t beats = rig.Mail(Mailbox::kHeartbeatAt);
  CHECK(beats >= 10 && beats <= 11);
  CHECK(rig.engine.searches.empty());
  CHECK_EQ(rig.Mail(Mailbox::kReplyAt), uint32_t{0});
}

TEST("service: answers a search with the engine's move as a Kenzan record") {
  Rig rig;
  rig.Magic();
  rig.Tick();
  rig.Play({"7g7f", "3c3d"});
  const uint32_t serial = rig.Ask(Mailbox::kSearch, 2);
  rig.Tick();
  CHECK_EQ(rig.engine.searches.size(), size_t{1});
  if (rig.engine.searches.empty()) return;
  CHECK_STR(rig.engine.searches[0].position, std::string("position sfen ") + kStart + " moves 7g7f 3c3d");
  CHECK_EQ(rig.engine.searches[0].ms, uint32_t{3000});
  CHECK_EQ(rig.Mail(Mailbox::kReplyAt), serial);
  CHECK_EQ(rig.Mail(Mailbox::kStateAt), uint32_t{Mailbox::kSearching});
  CHECK_EQ(rig.Mail(Mailbox::kBudgetAt), uint32_t{3000});
  rig.engine.next.push_back({Engine::Event::kInfo, 1, 7, {}});
  rig.Tick(12);
  CHECK_EQ(rig.Mail(Mailbox::kDepthAt), uint32_t{7});
  CHECK(rig.Mail(Mailbox::kElapsedAt) >= 100);
  rig.engine.next.push_back({Engine::Event::kBestMove, 1, 0, "8h2b+"});
  rig.Tick();
  CHECK_EQ(rig.Mail(Mailbox::kStateAt), uint32_t{Mailbox::kReady});
  const uint8_t expected[8] = {0x88, 0x22, 0x16, 0x26, 0x01, 0, 0, 0};  // bishop takes bishop, promotes
  CHECK(std::memcmp(rig.guest.At(kMail + Mailbox::kRecordAt), expected, 8) == 0);
  CHECK_EQ(rig.Mail(Mailbox::kDepthAt), uint32_t{7});
}

TEST("service: a stop or a newer request drops the old search's answer") {
  Rig rig;
  rig.Magic();
  rig.Tick();
  rig.Play({});
  const uint32_t first = rig.Ask(Mailbox::kSearch);
  rig.Tick();
  rig.Ask(Mailbox::kStop);
  rig.Tick();
  CHECK_EQ(rig.engine.stops, 1);
  rig.engine.next.push_back({Engine::Event::kBestMove, 1, 0, "7g7f"});
  rig.Tick();
  CHECK_EQ(rig.Mail(Mailbox::kReplyAt), first);
  CHECK_EQ(rig.Mail(Mailbox::kStateAt), uint32_t{Mailbox::kSearching});  // never answered
  const uint32_t third = rig.Ask(Mailbox::kSearch);
  rig.Tick();
  rig.settings.thinkMs = 700;  // the ini's ThinkMs
  const uint32_t fourth = rig.Ask(Mailbox::kSearch);
  rig.Tick();
  CHECK_EQ(rig.engine.searches.size(), size_t{3});
  CHECK_EQ(rig.engine.searches.back().ms, uint32_t{700});
  CHECK_EQ(rig.Mail(Mailbox::kBudgetAt), uint32_t{700});
  CHECK(third != fourth);
  rig.engine.next.push_back({Engine::Event::kBestMove, 2, 0, "2g2f"});  // the dropped search
  rig.Tick();
  CHECK_EQ(rig.Mail(Mailbox::kReplyAt), fourth);
  CHECK_EQ(rig.Mail(Mailbox::kStateAt), uint32_t{Mailbox::kSearching});
  rig.engine.next.push_back({Engine::Event::kBestMove, 3, 0, "7g7f"});
  rig.Tick();
  CHECK_EQ(rig.Mail(Mailbox::kStateAt), uint32_t{Mailbox::kReady});
  CHECK_EQ(rig.guest.At(kMail + Mailbox::kRecordAt)[1], uint8_t{0x76});
}

TEST("service: refuses Challenge 4, unreadable boards and unknown commands") {
  Rig rig;
  rig.Magic();
  rig.Tick();
  Board board = *FromSfen(kStart);
  board.capturesLeaveGame = true;
  rig.PutBoard(board);
  uint32_t serial = rig.Ask(Mailbox::kSearch);
  rig.Tick();
  CHECK_EQ(rig.Mail(Mailbox::kReplyAt), serial);
  CHECK_EQ(rig.Mail(Mailbox::kStateAt), uint32_t{Mailbox::kError});
  rig.guest.Unmap(kBoardAt, 0x1000);
  serial = rig.Ask(Mailbox::kSearch);
  rig.Tick();
  CHECK_EQ(rig.Mail(Mailbox::kReplyAt), serial);
  CHECK_EQ(rig.Mail(Mailbox::kStateAt), uint32_t{Mailbox::kError});
  serial = rig.Ask(7);
  rig.Tick();
  CHECK_EQ(rig.Mail(Mailbox::kReplyAt), serial);
  CHECK_EQ(rig.Mail(Mailbox::kStateAt), uint32_t{Mailbox::kError});
  CHECK(rig.engine.searches.empty());
}

TEST("service: engine failures, resignations and strange moves still get an answer") {
  Rig rig;
  rig.Magic();
  rig.Tick();
  rig.Play({});
  const struct {
    Engine::Event::Kind kind;
    const char* text;
    uint32_t state;
  } cases[] = {{Engine::Event::kFailed, "gone", Mailbox::kError},
               {Engine::Event::kBestMove, "resign", Mailbox::kNoMove},
               {Engine::Event::kBestMove, "win", Mailbox::kNoMove},
               {Engine::Event::kBestMove, "5a5b", Mailbox::kError},  // the CPU's king
               {Engine::Event::kBestMove, "7g7f7", Mailbox::kError}};
  for (const auto& c : cases) {
    const uint32_t serial = rig.Ask(Mailbox::kSearch);
    rig.Tick();
    rig.engine.next.push_back({c.kind, rig.engine.searches.back().id, 0, c.text});
    rig.Tick();
    CHECK_EQ(rig.Mail(Mailbox::kReplyAt), serial);
    CHECK_EQ(rig.Mail(Mailbox::kStateAt), c.state);
  }
}

TEST("service: a move list that doesn't lead to the board sends the board alone") {
  Rig rig;
  rig.Magic();
  rig.Tick();
  rig.Play({"7g7f", "3c3d"});
  rig.guest.At(kHistoryAt + 8)[1] = 0x35;  // the second record now claims 3e
  rig.Ask(Mailbox::kSearch, 2);
  rig.Tick();
  rig.Ask(Mailbox::kSearch, 2, 0);  // no list yet
  rig.Tick();
  rig.Ask(Mailbox::kSearch, 600);  // longer than the list
  rig.Tick();
  CHECK_EQ(rig.engine.searches.size(), size_t{3});
  for (const auto& call : rig.engine.searches)
    CHECK_STR(call.position, "position sfen lnsgkgsnl/1r5b1/pppppp1pp/6p2/9/2P6/PP1PPPPPP/1B5R1/LNSGKGSNL b - 3");
}

TEST("service: when the mailbox goes away it detaches and closes the engine") {
  Rig rig;
  rig.Magic();
  rig.Tick();
  rig.Play({});
  rig.Ask(Mailbox::kSearch);
  rig.Tick();
  rig.guest.Unmap(kBlock, 0x10000);
  rig.Tick();
  CHECK(!rig.service.attached());
  CHECK_EQ(rig.engine.closes, 1);
  CHECK_EQ(rig.engine.stops, 0);
  rig.Tick(5);  // detached: no second close
  CHECK_EQ(rig.engine.closes, 1);
  rig.guest.Map(kBlock, 0x10000);  // a new boot: zero-filled
  rig.Tick(5);
  CHECK(!rig.service.attached());
  rig.Magic();
  rig.Ask(Mailbox::kSearch);  // already there when the plugin attaches
  rig.Tick();
  CHECK(rig.service.attached());
  CHECK_EQ(rig.engine.searches.size(), size_t{1});
  CHECK(rig.Mail(Mailbox::kHeartbeatAt) != 0);
  rig.Play({});
  rig.Ask(Mailbox::kSearch);  // the new boot's first request asks the engine again
  rig.Tick();
  CHECK_EQ(rig.engine.searches.size(), size_t{2});
  CHECK_EQ(rig.engine.closes, 1);
}
