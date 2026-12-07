#include "kenzan_board.h"

#include <cctype>

namespace kenzan {
namespace {

constexpr char kLetters[] = " PLNSGBRKPLNSGBR";
constexpr int kMaxInHand[8] = {0, 18, 4, 4, 4, 4, 2, 2};

uint32_t BigEndian32(const uint8_t* bytes) {
  return uint32_t{bytes[0]} << 24 | uint32_t{bytes[1]} << 16 | uint32_t{bytes[2]} << 8 | bytes[3];
}

void PutBigEndian32(uint8_t* bytes, uint32_t value) {
  bytes[0] = static_cast<uint8_t>(value >> 24);
  bytes[1] = static_cast<uint8_t>(value >> 16);
  bytes[2] = static_cast<uint8_t>(value >> 8);
  bytes[3] = static_cast<uint8_t>(value);
}

int SideIndex(uint8_t side) { return side == kWhite ? 1 : 0; }

bool ValidPiece(uint8_t piece) {
  if (piece == 0) return true;
  const uint8_t side = piece & ~kTypeMask;
  const uint8_t type = piece & kTypeMask;
  return (side == kBlack || side == kWhite) && type >= 1 && type != 13;  // gold has no promoted form
}

bool CanPromote(uint8_t type) { return type >= 1 && type <= 7 && type != 5; }

// The unpromoted type a captured piece becomes in hand (0 for a king).
uint8_t HandType(uint8_t piece) {
  const uint8_t type = piece & kTypeMask;
  return type == kKing ? 0 : (type & 7);
}

uint8_t& Square(Board* board, uint8_t square) { return board->squares[square >> 4][square & 15]; }
uint8_t Square(const Board& board, uint8_t square) { return board.squares[square >> 4][square & 15]; }

std::optional<uint8_t> ParseSquare(std::string_view text) {
  if (text.size() != 2 || text[0] < '1' || text[0] > '9' || text[1] < 'a' || text[1] > 'i') return std::nullopt;
  return static_cast<uint8_t>((text[0] - '0') << 4 | (text[1] - 'a' + 1));
}

void AppendSquare(std::string* out, uint8_t square) {
  out->push_back(static_cast<char>('0' + (square >> 4)));
  out->push_back(static_cast<char>('a' + (square & 15) - 1));
}

uint8_t TypeOfLetter(char letter) {
  const char upper = static_cast<char>(std::toupper(static_cast<unsigned char>(letter)));
  for (uint8_t type = 1; type <= 8; type++) {
    if (kLetters[type] == upper) return type;
  }
  return 0;
}

}  // namespace

bool ValidSquare(uint8_t square) {
  const int file = square >> 4, rank = square & 15;
  return file >= 1 && file <= 9 && rank >= 1 && rank <= 9;
}

uint8_t SideOf(uint8_t piece) { return piece & kSideMask; }

std::optional<Board> ParseBoard(const uint8_t* bytes, size_t size) {
  if (size < kBoardBytes) return std::nullopt;
  Board board;
  for (int file = 1; file <= 9; file++) {
    for (int rank = 1; rank <= 9; rank++) {
      const uint8_t piece = bytes[kBoardSquares + file * 16 + rank];
      if (!ValidPiece(piece)) return std::nullopt;
      board.squares[file][rank] = piece;
    }
  }
  for (const uint8_t side : {kBlack, kWhite}) {
    for (int type = 1; type <= 7; type++) {
      const uint8_t count = bytes[kBoardHands + side + type];
      if (count > kMaxInHand[type]) return std::nullopt;
      board.hands[SideIndex(side)][type] = count;
    }
  }
  board.ply = BigEndian32(bytes + kBoardPly);
  board.key = BigEndian32(bytes + kBoardKey);
  board.capturesLeaveGame = BigEndian32(bytes + kBoardCaptureRule) != 0;
  return board;
}

std::vector<uint8_t> EncodeBoard(const Board& board) {
  std::vector<uint8_t> bytes(kBoardBytes);
  for (int file = 1; file <= 9; file++) {
    for (int rank = 1; rank <= 9; rank++) bytes[kBoardSquares + file * 16 + rank] = board.squares[file][rank];
  }
  for (const uint8_t side : {kBlack, kWhite}) {
    for (int type = 1; type <= 7; type++) bytes[kBoardHands + side + type] = board.hands[SideIndex(side)][type];
  }
  PutBigEndian32(bytes.data() + kBoardPly, board.ply);
  PutBigEndian32(bytes.data() + kBoardKey, board.key);
  PutBigEndian32(bytes.data() + kBoardCaptureRule, board.capturesLeaveGame ? 1 : 0);
  return bytes;
}

std::string ToSfen(const Board& board, uint8_t sideToMove, uint32_t moveNumber) {
  std::string text;
  for (int rank = 1; rank <= 9; rank++) {
    if (rank > 1) text.push_back('/');
    int empty = 0;
    for (int file = 9; file >= 1; file--) {
      const uint8_t piece = board.squares[file][rank];
      if (!piece) {
        empty++;
        continue;
      }
      if (empty) text += std::to_string(empty);
      empty = 0;
      const uint8_t type = piece & kTypeMask;
      if (type > kKing) text.push_back('+');
      const char letter = kLetters[type];
      text.push_back(SideOf(piece) == kWhite ? static_cast<char>(std::tolower(letter)) : letter);
    }
    if (empty) text += std::to_string(empty);
  }
  text += sideToMove == kWhite ? " w " : " b ";
  bool any = false;
  for (const uint8_t side : {kBlack, kWhite}) {
    for (int type = 7; type >= 1; type--) {
      const int count = board.hands[SideIndex(side)][type];
      if (!count) continue;
      any = true;
      if (count > 1) text += std::to_string(count);
      const char letter = kLetters[type];
      text.push_back(side == kWhite ? static_cast<char>(std::tolower(letter)) : letter);
    }
  }
  if (!any) text.push_back('-');
  text += ' ' + std::to_string(moveNumber);
  return text;
}

std::optional<Board> FromSfen(std::string_view sfen, uint8_t* sideToMove) {
  Board board;
  size_t at = 0;
  int rank = 1, file = 9;
  bool promoted = false;
  for (; at < sfen.size() && sfen[at] != ' '; at++) {
    const char c = sfen[at];
    if (c == '/') {
      if (file != 0) return std::nullopt;
      rank++;
      file = 9;
    } else if (c >= '1' && c <= '9') {
      file -= c - '0';
      if (file < 0) return std::nullopt;
    } else if (c == '+') {
      promoted = true;
    } else {
      const uint8_t type = TypeOfLetter(c);
      if (!type || file < 1 || rank > 9 || (promoted && !CanPromote(type))) return std::nullopt;
      const uint8_t side = std::isupper(static_cast<unsigned char>(c)) ? kBlack : kWhite;
      board.squares[file][rank] = side | (promoted ? type + kPromoted : type);
      promoted = false;
      file--;
    }
  }
  if (rank != 9 || file != 0 || at + 2 >= sfen.size()) return std::nullopt;
  const char turn = sfen[at + 1];
  if (turn != 'b' && turn != 'w') return std::nullopt;
  if (sideToMove) *sideToMove = turn == 'w' ? kWhite : kBlack;
  at += 3;
  int count = 0;
  for (; at < sfen.size() && sfen[at] != ' '; at++) {
    const char c = sfen[at];
    if (c == '-') continue;
    if (c >= '0' && c <= '9') {
      count = count * 10 + (c - '0');
      continue;
    }
    const uint8_t type = TypeOfLetter(c);
    if (!type || type == kKing) return std::nullopt;
    const uint8_t side = std::isupper(static_cast<unsigned char>(c)) ? kBlack : kWhite;
    board.hands[SideIndex(side)][type] = static_cast<uint8_t>(count ? count : 1);
    count = 0;
  }
  if (at < sfen.size()) board.ply = static_cast<uint32_t>(std::stoul(std::string(sfen.substr(at + 1)))) - 1;
  return board;
}

std::optional<std::string> RecordToUsi(const Record& record) {
  const uint8_t from = record[0], to = record[1], piece = record[2];
  if (!ValidSquare(to) || !ValidPiece(piece) || !piece) return std::nullopt;
  std::string text;
  if (from == 0) {
    const uint8_t type = piece & kTypeMask;
    if (type < 1 || type > 7 || record[4]) return std::nullopt;
    text.push_back(kLetters[type]);
    text.push_back('*');
  } else {
    if (!ValidSquare(from)) return std::nullopt;
    AppendSquare(&text, from);
  }
  AppendSquare(&text, to);
  if (record[4]) text.push_back('+');
  return text;
}

std::optional<Record> UsiToRecord(const Board& board, uint8_t side, std::string_view usi) {
  Record record{};
  if (usi.size() == 4 && usi[1] == '*') {
    const uint8_t type = TypeOfLetter(usi[0]);
    const auto to = ParseSquare(usi.substr(2));
    if (!type || type == kKing || !to || Square(board, *to)) return std::nullopt;
    if (!board.hands[SideIndex(side)][type]) return std::nullopt;
    record[1] = *to;
    record[2] = side | type;
    return record;
  }
  if (usi.size() != 4 && !(usi.size() == 5 && usi[4] == '+')) return std::nullopt;
  const auto from = ParseSquare(usi.substr(0, 2));
  const auto to = ParseSquare(usi.substr(2, 2));
  if (!from || !to || *from == *to) return std::nullopt;
  const uint8_t piece = Square(board, *from);
  const uint8_t captured = Square(board, *to);
  if (!piece || SideOf(piece) != side || (captured && SideOf(captured) == side)) return std::nullopt;
  const bool promote = usi.size() == 5;
  if (promote && !CanPromote(piece & kTypeMask)) return std::nullopt;
  record[0] = *from;
  record[1] = *to;
  record[2] = piece;
  record[3] = captured;
  record[4] = promote ? 1 : 0;
  return record;
}

bool ApplyRecord(Board* board, const Record& record) {
  const uint8_t from = record[0], to = record[1], piece = record[2], captured = record[3];
  const uint8_t mover = SideOf(piece);
  if (!ValidSquare(to) || !ValidPiece(piece) || !piece || !ValidPiece(captured)) return false;
  auto& hand = board->hands[SideIndex(mover)];
  if (from == 0) {
    const uint8_t type = piece & kTypeMask;
    if (type < 1 || type > 7 || captured || record[4] || Square(*board, to) || !hand[type]) return false;
    hand[type]--;
    Square(board, to) = piece;
    return true;
  }
  if (!ValidSquare(from) || Square(*board, from) != piece || Square(*board, to) != captured) return false;
  if (captured && (SideOf(captured) == mover || !HandType(captured))) return false;
  if (record[4] && !CanPromote(piece & kTypeMask)) return false;
  if (captured && !board->capturesLeaveGame) hand[HandType(captured)]++;
  Square(board, from) = 0;
  Square(board, to) = record[4] ? piece + kPromoted : piece;
  return true;
}

bool UndoRecord(Board* board, const Record& record) {
  const uint8_t from = record[0], to = record[1], piece = record[2], captured = record[3];
  const uint8_t mover = SideOf(piece);
  if (!ValidSquare(to) || !ValidPiece(piece) || !piece || !ValidPiece(captured)) return false;
  auto& hand = board->hands[SideIndex(mover)];
  if (from == 0) {
    const uint8_t type = piece & kTypeMask;
    if (type < 1 || type > 7 || Square(*board, to) != piece || hand[type] >= kMaxInHand[type]) return false;
    hand[type]++;
    Square(board, to) = 0;
    return true;
  }
  const uint8_t placed = record[4] ? piece + kPromoted : piece;
  if (!ValidSquare(from) || Square(*board, to) != placed || Square(*board, from)) return false;
  if (captured) {
    if (SideOf(captured) == mover || !HandType(captured)) return false;
    if (!board->capturesLeaveGame) {
      if (!hand[HandType(captured)]) return false;
      hand[HandType(captured)]--;
    }
  }
  Square(board, from) = piece;
  Square(board, to) = captured;
  return true;
}

std::optional<History> RebuildHistory(const Board& current, uint8_t sideToMove, const std::vector<Record>& records) {
  History history;
  history.start = current;
  for (auto record = records.rbegin(); record != records.rend(); ++record) {
    if (!UndoRecord(&history.start, *record)) return std::nullopt;
  }
  history.startSide = records.empty() ? sideToMove : SideOf(records.front()[2]);
  Board replay = history.start;
  uint8_t side = history.startSide;
  for (const Record& record : records) {
    if (SideOf(record[2]) != side) return std::nullopt;  // USI needs alternating moves
    const auto usi = RecordToUsi(record);
    if (!usi || !ApplyRecord(&replay, record)) return std::nullopt;
    history.moves.push_back(*usi);
    side = side == kBlack ? kWhite : kBlack;
  }
  if (!(replay == current) || side != sideToMove) return std::nullopt;
  history.start.ply = 0;
  return history;
}

std::string PositionCommand(const History& history) {
  std::string command = "position sfen " + ToSfen(history.start, history.startSide, 1);
  if (!history.moves.empty()) {
    command += " moves";
    for (const std::string& move : history.moves) command += ' ' + move;
  }
  return command;
}

std::string PositionCommand(const Board& board, uint8_t sideToMove, uint32_t moveNumber) {
  return "position sfen " + ToSfen(board, sideToMove, moveNumber);
}

}  // namespace kenzan
