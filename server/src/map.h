#pragma once

#include <string>

#include "common.h"

// Mapa 2D carregado de um arquivo texto: cada caractere é um tipo de piso.
//   .  grama        ,  areia        _  piso de madeira   +  estrada
//   D  porta        S  templo (ponto de renascimento)     =  ponte
//   ~  água         #  muro de pedra    T  árvore    R  rocha    ^  montanha
class Map {
 public:
  bool load(const std::string& path, std::string& error);

  int width() const { return width_; }
  int height() const { return height_; }
  bool inBounds(Position p) const { return p.x >= 0 && p.y >= 0 && p.x < width_ && p.y < height_; }
  char tileAt(Position p) const { return inBounds(p) ? tiles_[p.y * width_ + p.x] : '~'; }
  bool isWalkable(Position p) const;
  Position templePosition() const { return temple_; }
  const std::string& tiles() const { return tiles_; }

  static bool isKnownTile(char c);

 private:
  int width_ = 0;
  int height_ = 0;
  std::string tiles_;
  Position temple_;
};
