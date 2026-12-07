// Kenzan's Shogi board and move records, as the game keeps them in guest memory,
// and their conversion to and from USI. Pure data handling: no memory access.
//
// Layout (Lesserpyon's; the project's headless runner, sfen() and usi()):
//   square  board + 0x10 + file * 16 + rank   (file and rank 1..9)
//   hand    board + 0x640 + side + type       (type 1..7)
//   ply     board + 0x66c (u32, big-endian), position key board + 0x674
//   rule    board + 0x680: nonzero when captured pieces leave the game (Challenge 4)
// A piece is side | type: side 0x10 is Kiryu, who plays Black (uppercase in SFEN),
// 0x20 is the CPU; type 1..8 is " PLNSGBRK", 9..15 the promoted P L N S B R.
//
// A move record is 8 bytes: from square (0 for a drop), to square
// (file << 4 | rank), the moving piece before the move, the captured piece, the
// promotion flag, then bytes the game's search uses for itself.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace kenzan {

constexpr uint8_t kBlack = 0x10;  // Kiryu
constexpr uint8_t kWhite = 0x20;  // the CPU
constexpr uint8_t kSideMask = 0x30;
constexpr uint8_t kTypeMask = 0x0f;
constexpr uint8_t kPromoted = 0x08;  // type + 8 is the promoted type
constexpr uint8_t kKing = 8;

constexpr uint32_t kBoardSquares = 0x10;
constexpr uint32_t kBoardHands = 0x640;
constexpr uint32_t kBoardPly = 0x66c;
constexpr uint32_t kBoardKey = 0x674;
constexpr uint32_t kBoardCaptureRule = 0x680;
constexpr uint32_t kBoardBytes = 0x684;  // one snapshot covers all of the above

using Record = std::array<uint8_t, 8>;

struct Board {
  std::array<std::array<uint8_t, 10>, 10> squares{};  // [file][rank], 1..9 used
  std::array<std::array<uint8_t, 8>, 2> hands{};      // [0 Black, 1 White][type 1..7]
  uint32_t ply = 0;
  uint32_t key = 0;
  bool capturesLeaveGame = false;

  bool operator==(const Board& other) const {
    return squares == other.squares && hands == other.hands;  // ply and key are bookkeeping
  }
};

// Reads a snapshot of kBoardBytes guest bytes. Fails on piece codes Kenzan never uses.
std::optional<Board> ParseBoard(const uint8_t* bytes, size_t size);

// The board in the game's byte layout (for tests and fakes).
std::vector<uint8_t> EncodeBoard(const Board& board);

// SFEN of the board with the given side to move and move number.
std::string ToSfen(const Board& board, uint8_t sideToMove, uint32_t moveNumber);
// The reverse, for tests. Returns nothing for malformed input.
std::optional<Board> FromSfen(std::string_view sfen, uint8_t* sideToMove = nullptr);

bool ValidSquare(uint8_t square);
uint8_t SideOf(uint8_t piece);

// "7g7f", "8h2b+", "P*5e".
std::optional<std::string> RecordToUsi(const Record& record);
// The game's record for a USI move on this board, played by `side`.
std::optional<Record> UsiToRecord(const Board& board, uint8_t side, std::string_view usi);

// Plays or takes back a record, checking it against the board. Captures go to
// the mover's hand unless the board's rule sends them out of the game.
bool ApplyRecord(Board* board, const Record& record);
bool UndoRecord(Board* board, const Record& record);

struct History {
  Board start;
  uint8_t startSide = kBlack;
  std::vector<std::string> moves;  // USI, from the start
};

// Rebuilds the match from the current board and its move records (oldest
// first): undoes them all, then replays them to check the result matches. The
// side to move at the start is the first record's mover, or `sideToMove` when
// there are no records.
std::optional<History> RebuildHistory(const Board& current, uint8_t sideToMove,
                                      const std::vector<Record>& records);

// "position sfen <start> moves ..." for the history, or for the board alone.
std::string PositionCommand(const History& history);
std::string PositionCommand(const Board& board, uint8_t sideToMove, uint32_t moveNumber);

}  // namespace kenzan
