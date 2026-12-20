#include "map.h"

#include <fstream>
#include <string_view>
#include <vector>

namespace {
constexpr std::string_view kWalkable = ".,_+DS=";
constexpr std::string_view kBlocking = "~#TR^";
}  // namespace

bool Map::isKnownTile(char c) {
  return kWalkable.find(c) != std::string_view::npos || kBlocking.find(c) != std::string_view::npos;
}

bool Map::isWalkable(Position p) const {
  return inBounds(p) && kWalkable.find(tileAt(p)) != std::string_view::npos;
}

bool Map::load(const std::string& path, std::string& error) {
  std::ifstream in(path);
  if (!in) {
    error = "não foi possível abrir " + path;
    return false;
  }
  std::vector<std::string> lines;
  std::string line;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    lines.push_back(line);
  }
  while (!lines.empty() && lines.back().empty()) lines.pop_back();
  if (lines.empty()) {
    error = "mapa vazio";
    return false;
  }

  height_ = static_cast<int>(lines.size());
  width_ = 0;
  for (auto& l : lines) width_ = std::max(width_, static_cast<int>(l.size()));
  tiles_.assign(static_cast<size_t>(width_) * height_, '~');

  bool foundTemple = false;
  for (int y = 0; y < height_; ++y) {
    for (int x = 0; x < static_cast<int>(lines[y].size()); ++x) {
      char c = lines[y][x];
      if (!isKnownTile(c)) {
        error = "caractere desconhecido '" + std::string(1, c) + "' em " + std::to_string(x) + "," +
                std::to_string(y);
        return false;
      }
      tiles_[y * width_ + x] = c;
      if (c == 'S' && !foundTemple) {
        temple_ = {x, y};
        foundTemple = true;
      }
    }
  }
  if (!foundTemple) {
    error = "o mapa precisa de um piso de templo 'S'";
    return false;
  }
  return true;
}
