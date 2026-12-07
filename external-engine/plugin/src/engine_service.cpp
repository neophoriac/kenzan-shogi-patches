#include "engine_service.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <vector>

#include "plugin_log.h"

namespace kenzan {
namespace {

std::string Address(uint32_t address) {
  char text[11];
  std::snprintf(text, sizeof text, "0x%08x", address);
  return text;
}

std::string Hex(const Record& record) {
  char text[17];
  for (size_t i = 0; i < record.size(); i++) std::snprintf(text + 2 * i, 3, "%02x", record[i]);
  return text;
}

}  // namespace

EngineService::EngineService(const GuestMemory* guest, Engine* engine, const Settings* settings, Log* log)
    : guest_(guest), mailbox_(guest), engine_(engine), settings_(settings), log_(log) {}

void EngineService::Tick(uint64_t now) {
  const auto events = engine_->Poll();
  if (!mailbox_.Present()) {
    if (attached_) {
      log_->Line("mailbox gone; detached, ending the engine");
      engine_->Close();
      current_.reset();
      attached_ = false;
    }
    return;
  }
  if (!attached_) {
    Mailbox::Request request;
    if (!mailbox_.ReadRequest(&request)) return;
    attached_ = true;
    handled_ = request.serial;  // a request from before we attached is not ours to answer
    nextBeat_ = now;
    log_->Line("mailbox found at 0x%08x (version %u); attached", Mailbox::kAddress, Mailbox::kVersion);
  }
  if (now >= nextBeat_) {
    mailbox_.Beat();
    nextBeat_ = now + kBeatMs;
  }
  for (const auto& event : events) Handle(event, now);
  Mailbox::Request request;
  if (mailbox_.ReadRequest(&request) && request.serial != handled_) {
    handled_ = request.serial;
    Take(request, now);
  }
  if (current_ && now >= nextProgress_) {
    mailbox_.Progress(current_->depth, static_cast<uint32_t>(now - current_->startedMs));
    nextProgress_ = now + kProgressMs;
  }
}

std::optional<EngineService::Position> EngineService::ReadPosition(const Mailbox::Request& request,
                                                                   std::string* why) const {
  // The patch asks during Kiryu's turn, when the board is still. Two equal
  // reads in a row make sure no move was half written.
  std::array<uint8_t, kBoardBytes> first{}, second{};
  bool steady = false;
  for (int attempt = 0; attempt < 3 && !steady; attempt++) {
    if (!guest_->Read(request.board, first.data(), first.size()) ||
        !guest_->Read(request.board, second.data(), second.size())) {
      *why = "can't read the board at " + Address(request.board);
      return std::nullopt;
    }
    steady = first == second;
  }
  if (!steady) {
    *why = "the board kept changing";
    return std::nullopt;
  }
  auto board = ParseBoard(first.data(), first.size());
  if (!board) {
    *why = "the board holds codes it can't read";
    return std::nullopt;
  }
  if (board->capturesLeaveGame) {
    *why = "captured pieces leave this match (Challenge 4); the engine can't play it";
    return std::nullopt;
  }
  Position position{*board, {}, false};
  const uint32_t count = std::min(request.count, kMaxPlies);
  std::vector<Record> records(count);
  std::string note;
  if (count && !request.history) {
    note = "no move list yet";
  } else if (count && !guest_->Read(request.history, records.data(), records.size() * sizeof(Record))) {
    note = "can't read the move list";
  } else if (request.count > kMaxPlies) {
    note = "more moves than the list keeps";
  } else if (auto history = RebuildHistory(*board, kBlack, records)) {
    position.command = PositionCommand(*history);
    position.fullHistory = true;
  } else {
    note = "the move list doesn't lead to this board";
  }
  if (!position.fullHistory) {
    position.command = PositionCommand(*board, kBlack, board->ply + 1);
    log_->Line("request %u: %s; sending the current position alone", request.serial, note.c_str());
  }
  return position;
}

void EngineService::Take(const Mailbox::Request& request, uint64_t now) {
  if (current_) engine_->Stop();
  current_.reset();
  if (request.command == Mailbox::kStop) {
    log_->Line("request %u: stop", request.serial);
    return;
  }
  if (request.command != Mailbox::kSearch) {
    log_->Line("request %u: unknown command %u", request.serial, request.command);
    mailbox_.Refuse(request.serial);
    return;
  }
  std::string why;
  auto position = ReadPosition(request, &why);
  if (!position) {
    log_->Line("request %u: %s", request.serial, why.c_str());
    mailbox_.Refuse(request.serial);
    return;
  }
  const uint32_t think = settings_->thinkMs;
  current_ = Current{request.serial, 0, position->board, now, 0};
  mailbox_.Begin(request.serial, think);
  nextProgress_ = now + kProgressMs;
  log_->Line("request %u: %u ms, %s", request.serial, think, position->command.c_str());
  current_->search = engine_->Search(position->command, think);
}

void EngineService::Handle(const Engine::Event& event, uint64_t now) {
  if (!current_ || event.search != current_->search) return;
  switch (event.kind) {
    case Engine::Event::kInfo:
      current_->depth = std::max(current_->depth, event.depth);
      break;
    case Engine::Event::kBestMove: {
      if (event.text == "resign" || event.text == "win") {
        log_->Line("request %u: bestmove %s; no move to suggest", current_->serial, event.text.c_str());
        Finish(Mailbox::kNoMove, Record{}, now);
        break;
      }
      const auto record = UsiToRecord(current_->board, kBlack, event.text);
      if (!record) {
        log_->Line("request %u: bestmove %s doesn't fit the board", current_->serial, event.text.c_str());
        Finish(Mailbox::kError, Record{}, now);
        break;
      }
      log_->Line("request %u: bestmove %s, record %s, depth %u, %llu ms", current_->serial, event.text.c_str(),
                 Hex(*record).c_str(), current_->depth, now - current_->startedMs);
      Finish(Mailbox::kReady, *record, now);
      break;
    }
    case Engine::Event::kFailed:
      log_->Line("request %u: engine failed: %s", current_->serial, event.text.c_str());
      Finish(Mailbox::kError, Record{}, now);
      break;
  }
}

void EngineService::Finish(Mailbox::State state, const Record& record, uint64_t now) {
  mailbox_.Answer(state, record, current_->depth, static_cast<uint32_t>(now - current_->startedMs));
  current_.reset();
}

}  // namespace kenzan
