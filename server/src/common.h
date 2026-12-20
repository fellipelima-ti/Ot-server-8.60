#pragma once

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>

using CreatureId = uint32_t;

inline int64_t nowMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

struct Position {
  int x = 0;
  int y = 0;
  bool operator==(const Position&) const = default;
};

// Distância em "quadrados" (diagonal conta como 1).
inline int distance(Position a, Position b) {
  return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y));
}

enum class Direction { North = 0, East = 1, South = 2, West = 3 };

inline Position step(Position p, Direction d) {
  switch (d) {
    case Direction::North: return {p.x, p.y - 1};
    case Direction::East: return {p.x + 1, p.y};
    case Direction::South: return {p.x, p.y + 1};
    case Direction::West: return {p.x - 1, p.y};
  }
  return p;
}

#define LOG(msg) (std::cout << "[aurelith] " << msg << std::endl)
