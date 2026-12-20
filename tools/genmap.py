#!/usr/bin/env python3
"""Gera data/world.txt: o mapa original de Aurelith.

Uso: python3 tools/genmap.py [saida]

Legenda dos pisos:
  .  grama      ,  areia/terra   _  piso de madeira   +  estrada   D  porta
  S  templo     =  ponte         ~  água   #  muro   T  árvore   R  rocha   ^  montanha
"""
import math
import random
import sys

W, H = 128, 128
random.seed(1860)
grid = [["." for _ in range(W)] for _ in range(H)]


def inside(x, y):
    return 0 <= x < W and 0 <= y < H


def setc(x, y, c):
    if inside(x, y):
        grid[y][x] = c


def blob(cx, cy, r, fn):
    """Aplica fn(x, y, d) em um círculo irregular."""
    for y in range(cy - r - 3, cy + r + 4):
        for x in range(cx - r - 3, cx + r + 4):
            if not inside(x, y):
                continue
            ang = math.atan2(y - cy, x - cx)
            wobble = 1 + 0.18 * math.sin(ang * 3 + cx) + 0.12 * math.cos(ang * 5 + cy)
            d = math.hypot(x - cx, y - cy) / (r * wobble)
            fn(x, y, d)


TOWN = (48, 50, 80, 78)  # x0, y0, x1, y1 (muralha)


def near_town(x, y, margin=3):
    x0, y0, x1, y1 = TOWN
    return x0 - margin <= x <= x1 + margin and y0 - margin <= y <= y1 + margin


# --- Natureza -------------------------------------------------------------
# Florestas
for cx, cy, r in [(22, 55, 14), (60, 106, 12), (45, 20, 10), (100, 100, 8)]:
    def forest(x, y, d):
        if d < 1 and not near_town(x, y) and random.random() < 0.5 * (1.2 - d):
            setc(x, y, "T")
    blob(cx, cy, r, forest)

# Árvores esparsas e pedras
for y in range(H):
    for x in range(W):
        if grid[y][x] == "." and not near_town(x, y):
            roll = random.random()
            if roll < 0.035:
                grid[y][x] = "T"
            elif roll < 0.045:
                grid[y][x] = "R"

# Montanhas a nordeste, com um vale de terra no meio
def mountain(x, y, d):
    if d < 1.0:
        if d < 0.55:
            setc(x, y, "," if random.random() > 0.12 else "R")
        elif random.random() < 0.85:
            setc(x, y, "^")
blob(102, 22, 17, mountain)

# Acampamento goblin a leste: clareira de terra
def camp(x, y, d):
    if d < 1:
        setc(x, y, "," if random.random() > 0.05 else "R")
blob(102, 76, 8, camp)

# Lagos com margem de areia
for cx, cy, r in [(25, 90, 7), (92, 96, 5), (30, 25, 5), (112, 50, 4), (80, 30, 4)]:
    def lake(x, y, d):
        if d < 1:
            setc(x, y, "~")
        elif d < 1.35 and grid[y][x] != "~":
            setc(x, y, ",")
    blob(cx, cy, r, lake)

# Borda do mundo: oceano
for y in range(H):
    for x in range(W):
        if x < 2 or y < 2 or x >= W - 2 or y >= H - 2:
            grid[y][x] = "~"
        elif x < 4 or y < 4 or x >= W - 4 or y >= H - 4:
            if grid[y][x] != "~":
                grid[y][x] = ","

# --- Cidade ---------------------------------------------------------------
x0, y0, x1, y1 = TOWN
for y in range(y0 - 2, y1 + 3):
    for x in range(x0 - 2, x1 + 3):
        grid[y][x] = "."
for x in range(x0, x1 + 1):
    grid[y0][x] = "#"
    grid[y1][x] = "#"
for y in range(y0, y1 + 1):
    grid[y][x0] = "#"
    grid[y][x1] = "#"


def building(bx0, by0, bx1, by1, door, temple=None):
    for y in range(by0, by1 + 1):
        for x in range(bx0, bx1 + 1):
            edge = x in (bx0, bx1) or y in (by0, by1)
            grid[y][x] = "#" if edge else "_"
    setc(*door, "D")
    if temple:
        setc(*temple, "S")


def road(points):
    for (ax, ay), (bx, by) in zip(points, points[1:]):
        steps = max(abs(bx - ax), abs(by - ay))
        for i in range(steps + 1):
            x = ax + (bx - ax) * i // max(steps, 1)
            y = ay + (by - ay) * i // max(steps, 1)
            c = grid[y][x]
            if c == "~":
                grid[y][x] = "="
            elif c not in "#DS_=":
                grid[y][x] = "+"


# Ruas internas
road([(x0 + 1, 64), (x1 - 1, 64)])
road([(64, 61), (64, y1 - 1)])
road([(74, y0 + 1), (74, 64)])
# Portões e estradas para fora
for gx, gy in [(x0, 64), (x1, 64), (64, y1), (74, y0)]:
    grid[gy][gx] = "+"
road([(x0, 64), (6, 64)])
road([(x1, 64), (121, 64)])
road([(64, y1), (64, 121)])
road([(74, y0), (74, 30), (90, 30), (98, 22)])
road([(x0, 64), (30, 64), (30, 90)])

# Templo (ponto de renascimento)
building(58, 52, 70, 60, door=(64, 60), temple=(64, 56))
# Casas
building(51, 53, 56, 59, door=(54, 59))
building(51, 68, 57, 74, door=(54, 68))
building(70, 68, 77, 75, door=(73, 68))
building(58, 68, 62, 72, door=(60, 68))
building(76, 53, 79, 58, door=(76, 56))
# Praça
for y in range(62, 67):
    for x in range(56, 60):
        if grid[y][x] == ".":
            grid[y][x] = "+"

out = sys.argv[1] if len(sys.argv) > 1 else "data/world.txt"
with open(out, "w") as f:
    f.write("\n".join("".join(row) for row in grid) + "\n")
print(f"Mapa {W}x{H} gravado em {out}")
