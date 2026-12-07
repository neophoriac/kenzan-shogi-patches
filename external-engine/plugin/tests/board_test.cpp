#include "../src/kenzan_board.h"
#include "check.h"

using namespace kenzan;

namespace {

const char* kStart = "lnsgkgsnl/1r5b1/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL b - 1";

Record Bytes(uint64_t value) {
  Record record{};
  for (int i = 0; i < 8; i++) record[i] = static_cast<uint8_t>(value >> (56 - 8 * i));
  return record;
}

Board Start() { return *FromSfen(kStart); }

}  // namespace

TEST("board: SFEN round trips, including promoted pieces and hands") {
  for (const char* sfen : {kStart, "ln1g3nl/1r3kg2/p2pppsp1/2ps2p1p/1p7/2PP1PP2/PPS1P1N1P/2G2S1R1/LN2KG2L b Bb 33",
                           "8l/1+R3+P2k/4+B4/9/9/9/9/9/K8 w 2G3Pr2b2s4n3l12p 120", "4k4/9/9/9/9/9/9/9/4K4 b - 1"}) {
    uint8_t side = 0;
    const auto board = FromSfen(sfen, &side);
    CHECK(board.has_value());
    if (board) CHECK_STR(ToSfen(*board, side, board->ply + 1), sfen);
  }
}

TEST("board: the game's byte layout round trips and keeps the bookkeeping words") {
  Board board = *FromSfen("8l/1+R3+P2k/4+B4/9/9/9/9/9/K8 w 2G3Pr2b2s4n3l12p 120");
  board.key = 0x12345678;
  board.capturesLeaveGame = true;
  const auto bytes = EncodeBoard(board);
  CHECK_EQ(bytes.size(), size_t{kBoardBytes});
  // Spot checks against the layout: 1a holds the CPU's lance, 8b Kiryu's dragon.
  CHECK_EQ(bytes[kBoardSquares + 1 * 16 + 1], uint8_t{0x22});
  CHECK_EQ(bytes[kBoardSquares + 8 * 16 + 2], uint8_t{0x1f});
  CHECK_EQ(bytes[kBoardHands + kBlack + 5], uint8_t{2});
  CHECK_EQ(bytes[kBoardHands + kWhite + 1], uint8_t{12});
  const auto parsed = ParseBoard(bytes.data(), bytes.size());
  CHECK(parsed.has_value());
  if (parsed) {
    CHECK(*parsed == board);
    CHECK_EQ(parsed->ply, uint32_t{119});
    CHECK_EQ(parsed->key, uint32_t{0x12345678});
    CHECK(parsed->capturesLeaveGame);
  }
}

TEST("board: snapshots with piece codes Kenzan never uses are refused") {
  auto bytes = EncodeBoard(Start());
  bytes[kBoardSquares + 5 * 16 + 5] = 0x2d;  // a promoted gold
  CHECK(!ParseBoard(bytes.data(), bytes.size()).has_value());
  bytes[kBoardSquares + 5 * 16 + 5] = 0x41;  // no side
  CHECK(!ParseBoard(bytes.data(), bytes.size()).has_value());
  bytes[kBoardSquares + 5 * 16 + 5] = 0;
  bytes[kBoardHands + kBlack + 1] = 19;  // more pawns than exist
  CHECK(!ParseBoard(bytes.data(), bytes.size()).has_value());
  CHECK(!ParseBoard(bytes.data(), kBoardBytes - 1).has_value());
}

TEST("records: the game's own records from the arrow test read as USI") {
  // Kiryu's ring after two drops, and two CPU records (game-test/arrow-live-state.json).
  CHECK_STR(RecordToUsi(Bytes(0x0046160000000000)).value_or("?"), "B*4f");
  CHECK_STR(RecordToUsi(Bytes(0x0034110000000000)).value_or("?"), "P*3d");
  CHECK_STR(RecordToUsi(Bytes(0x13142100000001c5)).value_or("?"), "1c1d");
  CHECK_STR(RecordToUsi(Bytes(0x333421110000010f)).value_or("?"), "3c3d");
  CHECK_STR(RecordToUsi(Bytes(0x8822160001000000)).value_or("?"), "8h2b+");
  CHECK(!RecordToUsi(Bytes(0x0000000000000000)).has_value());
  CHECK(!RecordToUsi(Bytes(0x00a1160000000000)).has_value());  // file 10
  CHECK(!RecordToUsi(Bytes(0x0046180000000000)).has_value());  // dropping a king
}

TEST("records: USI moves become the records the game would write") {
  const Board board = Start();
  const auto pawn = UsiToRecord(board, kBlack, "7g7f");
  CHECK(pawn && *pawn == Bytes(0x7776110000000000));
  CHECK(!UsiToRecord(board, kWhite, "7g7f"));  // not the CPU's piece
  CHECK(!UsiToRecord(board, kBlack, "P*5e"));  // nothing in hand
  CHECK(!UsiToRecord(board, kBlack, "5i5h+"));  // kings don't promote
  CHECK(!UsiToRecord(board, kBlack, "7g7f7"));
  Board withHand = *FromSfen("4k4/9/9/9/9/9/9/9/4K4 b P 1");
  const auto drop = UsiToRecord(withHand, kBlack, "P*5e");
  CHECK(drop && *drop == Bytes(0x0055110000000000));
}

TEST("records: play and take back a game with a capture, a promotion and a drop") {
  Board board = Start();
  const char* moves[] = {"7g7f", "3c3d", "8h2b+", "3a2b", "B*4e", "8b5b"};
  std::vector<Record> records;
  uint8_t side = kBlack;
  for (const char* move : moves) {
    const auto record = UsiToRecord(board, side, move);
    CHECK(record.has_value());
    if (!record) return;
    CHECK(ApplyRecord(&board, *record));
    records.push_back(*record);
    side = side == kBlack ? kWhite : kBlack;
  }
  // 8b5b is a plain rook move that the game records without a capture or promotion.
  CHECK_STR(ToSfen(board, side, 7), "lnsgkg1nl/4r2s1/pppppp1pp/6p2/5B3/2P6/PP1PPPPPP/7R1/LNSGKGSNL b b 7");
  const auto history = RebuildHistory(board, side, records);
  CHECK(history.has_value());
  if (!history) return;
  CHECK(history->start == Start());
  CHECK_EQ(history->startSide, kBlack);
  CHECK_STR(PositionCommand(*history),
            std::string("position sfen ") + kStart + " moves 7g7f 3c3d 8h2b+ 3a2b B*4e 8b5b");
}

TEST("records: a match the CPU starts rebuilds with White to move first") {
  Board board = Start();
  const auto first = UsiToRecord(board, kWhite, "3c3d");
  CHECK(first && ApplyRecord(&board, *first));
  const auto history = RebuildHistory(board, kBlack, {*first});
  CHECK(history.has_value());
  if (history) {
    CHECK_EQ(history->startSide, kWhite);
    CHECK_STR(PositionCommand(*history),
              "position sfen lnsgkgsnl/1r5b1/ppppppppp/9/9/9/PPPPPPPPP/1B5R1/LNSGKGSNL w - 1 moves 3c3d");
  }
}

TEST("records: an inconsistent move list is refused, not guessed") {
  Board board = Start();
  const auto pawn = UsiToRecord(board, kBlack, "7g7f");
  CHECK(pawn && ApplyRecord(&board, *pawn));
  Record wrong = *pawn;
  wrong[1] = 0x75;  // claims the pawn went to 7e
  CHECK(!RebuildHistory(board, kWhite, {wrong}).has_value());
  CHECK(!RebuildHistory(board, kBlack, {*pawn}).has_value());  // wrong side to move afterwards
  CHECK(!RebuildHistory(board, kWhite, {*pawn, *pawn}).has_value());
  CHECK(RebuildHistory(board, kWhite, {*pawn}).has_value());
}

TEST("records: when captures leave the game, nothing reaches a hand") {
  Board board = *FromSfen("4k4/9/9/4p4/4P4/9/9/9/4K4 b - 1");
  board.capturesLeaveGame = true;
  const auto capture = UsiToRecord(board, kBlack, "5e5d");
  CHECK(capture && ApplyRecord(&board, *capture));
  CHECK_EQ(board.hands[0][1], uint8_t{0});
  CHECK(UndoRecord(&board, *capture));
  CHECK_STR(ToSfen(board, kBlack, 1), "4k4/9/9/4p4/4P4/9/9/9/4K4 b - 1");
}
