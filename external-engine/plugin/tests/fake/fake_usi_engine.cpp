// A stand-in USI engine for UsiEngine's tests. Positions pick its behaviour:
//   position crash   exits at once
//   position hang    never answers go, nor stop
//   position slow    answers only when stopped, with bestmove 2g2f
//   anything else    info depth 1 and 2, then bestmove 7g7f after the think time
// "setoption name ReadyDelay value N" delays readyok by N ms.
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>

int main() {
  std::setvbuf(stdout, nullptr, _IONBF, 0);
  std::mutex mutex;
  std::condition_variable ready;
  std::deque<std::string> lines;
  bool closed = false;
  std::thread reader([&] {
    std::string line;
    while (std::getline(std::cin, line)) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      std::lock_guard<std::mutex> lock(mutex);
      lines.push_back(line);
      ready.notify_one();
    }
    std::lock_guard<std::mutex> lock(mutex);
    closed = true;
    ready.notify_one();
  });
  reader.detach();

  std::string position;
  int readyDelay = 0;
  bool searching = false;
  auto deadline = std::chrono::steady_clock::now();
  auto say = [](const char* text) { std::printf("%s\n", text); };
  for (;;) {
    std::string line;
    {
      std::unique_lock<std::mutex> lock(mutex);
      if (searching) {
        ready.wait_until(lock, deadline, [&] { return !lines.empty() || closed; });
      } else {
        ready.wait(lock, [&] { return !lines.empty() || closed; });
      }
      if (!lines.empty()) {
        line = lines.front();
        lines.pop_front();
      } else if (closed) {
        return 0;
      }
    }
    if (line.empty()) {
      if (searching && position != "position slow" && position != "position hang" &&
          std::chrono::steady_clock::now() >= deadline) {
        say("info depth 2 seldepth 3 score cp 10 nodes 20 pv 7g7f");
        say("bestmove 7g7f ponder 3c3d");
        searching = false;
      }
      continue;
    }
    if (line == "usi") {
      say("id name fake");
      say("option name Threads type spin default 1 min 1 max 8");
      say("usiok");
    } else if (line.rfind("setoption name ReadyDelay value ", 0) == 0) {
      readyDelay = std::stoi(line.substr(32));
    } else if (line == "isready") {
      std::this_thread::sleep_for(std::chrono::milliseconds(readyDelay));
      say("readyok");
    } else if (line.rfind("position", 0) == 0) {
      position = line;
      if (position == "position crash") return 3;
    } else if (line.rfind("go movetime ", 0) == 0) {
      const int ms = std::stoi(line.substr(12));
      say("info string fake engine searching");
      say("info depth 1 seldepth 1 score cp 5 nodes 2 pv 7g7f");
      searching = true;
      deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
    } else if (line == "stop") {
      if (searching && position != "position hang") {
        say(position == "position slow" ? "bestmove 2g2f" : "bestmove 7g7f");
        searching = false;
      }
    } else if (line == "quit") {
      return 0;
    }
  }
}
