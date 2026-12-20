#include "game.h"

#include <boost/json.hpp>

#include <filesystem>

#include "network.h"
#include "scripting.h"

namespace json = boost::json;

namespace {
constexpr int kTickMs = 100;
constexpr int kViewX = 8;  // alcance de visão enviado ao cliente
constexpr int kViewY = 6;
constexpr int kChatRange = 9;

const char* directionName(Direction d) {
  switch (d) {
    case Direction::North: return "n";
    case Direction::East: return "e";
    case Direction::South: return "s";
    case Direction::West: return "w";
  }
  return "s";
}
}  // namespace

Game::Game(boost::asio::io_context& io, Database& db, Map& map, Scripting& lua)
    : io_(io), timer_(io), db_(db), map_(map), lua_(lua) {}

int64_t Game::experienceForLevel(int level) {
  int64_t l = level - 1;
  return 100 * l * l;
}

int Game::random(int min, int max) {
  if (max <= min) return min;
  return std::uniform_int_distribution<int>(min, max)(rng_);
}

// ---------------------------------------------------------------------------
// Carregamento de dados
// ---------------------------------------------------------------------------

bool Game::loadData(const std::string& dataDir) {
  lua_State* L = lua_.state();
  expRate_ = lua_.getNumber("experienceRate", 1.0);
  saveIntervalMs_ = lua_.getInt("saveIntervalMinutes", 5) * 60 * 1000;

  lua_getglobal(L, "vocations");
  if (!lua_istable(L, -1)) {
    LOG("config.lua precisa definir a tabela 'vocations'");
    lua_pop(L, 1);
    return false;
  }
  for (lua_Integer i = 1; i <= static_cast<lua_Integer>(lua_rawlen(L, -1)); ++i) {
    lua_rawgeti(L, -1, i);
    Vocation v;
    v.name = luaFieldString(L, -1, "name", "Sem nome");
    v.color = luaFieldString(L, -1, "color", "#cccccc");
    v.baseHealth = static_cast<int>(luaFieldInt(L, -1, "baseHealth", v.baseHealth));
    v.healthPerLevel = static_cast<int>(luaFieldInt(L, -1, "healthPerLevel", v.healthPerLevel));
    v.baseMana = static_cast<int>(luaFieldInt(L, -1, "baseMana", v.baseMana));
    v.manaPerLevel = static_cast<int>(luaFieldInt(L, -1, "manaPerLevel", v.manaPerLevel));
    v.healthRegen = static_cast<int>(luaFieldInt(L, -1, "healthRegen", v.healthRegen));
    v.manaRegen = static_cast<int>(luaFieldInt(L, -1, "manaRegen", v.manaRegen));
    v.minDamage = static_cast<int>(luaFieldInt(L, -1, "minDamage", v.minDamage));
    v.maxDamage = static_cast<int>(luaFieldInt(L, -1, "maxDamage", v.maxDamage));
    v.attackRange = static_cast<int>(luaFieldInt(L, -1, "attackRange", v.attackRange));
    v.attackDelay = static_cast<int>(luaFieldInt(L, -1, "attackDelay", v.attackDelay));
    vocations_.push_back(v);
    lua_pop(L, 1);
  }
  lua_pop(L, 1);
  if (vocations_.empty()) {
    LOG("Nenhuma vocação definida");
    return false;
  }

  if (!lua_.runFile(dataDir + "/monsters.lua")) return false;

  lua_getglobal(L, "monsters");
  if (lua_istable(L, -1)) {
    for (lua_Integer i = 1; i <= static_cast<lua_Integer>(lua_rawlen(L, -1)); ++i) {
      lua_rawgeti(L, -1, i);
      MonsterType t;
      t.name = luaFieldString(L, -1, "name", "");
      t.color = luaFieldString(L, -1, "color", "#aa4444");
      t.shape = luaFieldString(L, -1, "shape", "blob");
      t.health = static_cast<int>(luaFieldInt(L, -1, "health", t.health));
      t.minDamage = static_cast<int>(luaFieldInt(L, -1, "minDamage", t.minDamage));
      t.maxDamage = static_cast<int>(luaFieldInt(L, -1, "maxDamage", t.maxDamage));
      t.experience = luaFieldInt(L, -1, "experience", t.experience);
      t.moveDelay = static_cast<int>(luaFieldInt(L, -1, "moveDelay", t.moveDelay));
      t.attackDelay = static_cast<int>(luaFieldInt(L, -1, "attackDelay", t.attackDelay));
      t.sight = static_cast<int>(luaFieldInt(L, -1, "sight", t.sight));
      t.aggressive = luaFieldBool(L, -1, "aggressive", t.aggressive);
      if (!t.name.empty()) monsterTypes_[t.name] = t;
      lua_pop(L, 1);
    }
  }
  lua_pop(L, 1);

  lua_getglobal(L, "spawns");
  if (lua_istable(L, -1)) {
    for (lua_Integer i = 1; i <= static_cast<lua_Integer>(lua_rawlen(L, -1)); ++i) {
      lua_rawgeti(L, -1, i);
      Spawn s;
      s.monster = luaFieldString(L, -1, "monster", "");
      s.center = {static_cast<int>(luaFieldInt(L, -1, "x", 0)), static_cast<int>(luaFieldInt(L, -1, "y", 0))};
      s.radius = static_cast<int>(luaFieldInt(L, -1, "radius", 3));
      s.count = static_cast<int>(luaFieldInt(L, -1, "count", 1));
      s.respawnMs = static_cast<int>(luaFieldInt(L, -1, "respawn", 30)) * 1000;
      if (!monsterTypes_.count(s.monster)) {
        LOG("Spawn ignorado: monstro desconhecido '" << s.monster << "'");
      } else {
        spawns_.push_back(s);
      }
      lua_pop(L, 1);
    }
  }
  lua_pop(L, 1);

  if (!lua_.runFile(dataDir + "/lib/core.lua")) return false;
  std::vector<std::filesystem::path> scripts;
  for (auto& entry : std::filesystem::directory_iterator(dataDir + "/scripts"))
    if (entry.path().extension() == ".lua") scripts.push_back(entry.path());
  std::sort(scripts.begin(), scripts.end());
  for (auto& path : scripts)
    if (!lua_.runFile(path.string())) return false;

  int spawned = 0;
  for (size_t i = 0; i < spawns_.size(); ++i)
    for (int n = 0; n < spawns_[i].count; ++n)
      if (spawnMonster(i)) ++spawned;
      else spawns_[i].pending.push_back(nowMs() + spawns_[i].respawnMs);

  LOG(vocations_.size() << " vocações, " << monsterTypes_.size() << " tipos de monstro, " << spawned
                        << " monstros no mapa, " << scripts.size() << " scripts.");
  return true;
}

// ---------------------------------------------------------------------------
// Ciclo do jogo
// ---------------------------------------------------------------------------

void Game::start() {
  lastSave_ = nowMs();
  scheduleTick();
}

void Game::scheduleTick() {
  timer_.expires_after(std::chrono::milliseconds(kTickMs));
  timer_.async_wait([this](const boost::system::error_code& ec) {
    if (ec) return;
    tick();
    scheduleTick();
  });
}

void Game::tick() {
  int64_t now = nowMs();
  processPlayers(now);
  processMonsters(now);
  processSpawns(now);
  cleanupDead();
  sendStates();
  effects_.clear();

  if (now - lastSave_ >= saveIntervalMs_) {
    for (auto& [id, p] : players_) savePlayer(*p);
    lastSave_ = now;
    LOG("Jogadores salvos (" << players_.size() << " online).");
  }
}

void Game::shutdown() {
  timer_.cancel();
  for (auto& [id, p] : players_) {
    savePlayer(*p);
    if (auto conn = p->connection.lock()) conn->disconnect();
  }
  LOG("Servidor encerrado, " << players_.size() << " jogadores salvos.");
}

void Game::processPlayers(int64_t now) {
  for (auto& [id, pp] : players_) {
    Player& p = *pp;
    const Vocation& voc = vocations_[p.vocation];

    if (now - p.lastRegen >= regenIntervalMs_) {
      p.lastRegen = now;
      p.health = std::min(p.maxHealth, p.health + voc.healthRegen + p.level / 4);
      p.mana = std::min(p.maxMana, p.mana + voc.manaRegen + p.level / 3);
    }

    if (!p.target) continue;
    Monster* m = getMonster(p.target);
    if (!m || !m->alive() || distance(p.pos, m->pos) > kViewX + 2) {
      p.target = 0;
      continue;
    }
    if (distance(p.pos, m->pos) <= voc.attackRange && now - p.lastAttack >= voc.attackDelay) {
      p.lastAttack = now;
      int dmg = random(voc.minDamage, voc.maxDamage) + p.level / 2;
      if (voc.attackRange > 1) addEffect(m->pos, "arrow");
      damage(&p, *m, dmg, "hit");
    }
  }
}

void Game::processMonsters(int64_t now) {
  for (auto& [id, mp] : monsters_) {
    Monster& m = *mp;
    if (!m.alive()) continue;
    const MonsterType& t = *m.type;

    // Escolha de alvo
    Player* target = m.target ? getPlayer(m.target) : nullptr;
    if (target && distance(m.pos, target->pos) > t.sight + 3) target = nullptr;
    if (!target && t.aggressive) {
      int best = t.sight + 1;
      for (auto& [pid, p] : players_) {
        int d = distance(m.pos, p->pos);
        if (d < best) {
          best = d;
          target = p.get();
        }
      }
    }
    m.target = target ? target->id : 0;

    if (target) {
      if (distance(m.pos, target->pos) <= 1) {
        if (now - m.lastAttack >= t.attackDelay && t.maxDamage > 0) {
          m.lastAttack = now;
          damage(&m, *target, random(t.minDamage, t.maxDamage), "hit");
        }
      } else if (now - m.lastMove >= m.moveDelay) {
        moveMonsterTowards(m, target->pos, now);
      }
      continue;
    }

    // Vagar perto do spawn
    if (now >= m.nextWander) {
      m.nextWander = now + random(1500, 4000);
      Direction d = static_cast<Direction>(random(0, 3));
      Position np = step(m.pos, d);
      const Spawn& s = spawns_[m.spawnIndex];
      if (distance(np, s.center) <= s.radius + 2) moveCreature(m, d, now);
    }
  }
}

void Game::moveMonsterTowards(Monster& m, Position target, int64_t now) {
  auto manhattan = [](Position a, Position b) { return std::abs(a.x - b.x) + std::abs(a.y - b.y); };
  int current = manhattan(m.pos, target);
  Direction best = Direction::South;
  int bestDist = current;
  bool found = false;
  // Testa as 4 direções e escolhe a que mais aproxima do alvo.
  int start = random(0, 3);
  for (int i = 0; i < 4; ++i) {
    Direction d = static_cast<Direction>((start + i) % 4);
    Position np = step(m.pos, d);
    if (!canStepOn(np)) continue;
    int dist = manhattan(np, target);
    if (dist < bestDist) {
      bestDist = dist;
      best = d;
      found = true;
    }
  }
  if (found) moveCreature(m, best, now);
}

void Game::processSpawns(int64_t now) {
  for (size_t i = 0; i < spawns_.size(); ++i) {
    auto& pending = spawns_[i].pending;
    for (auto it = pending.begin(); it != pending.end();) {
      if (*it <= now) {
        if (spawnMonster(i)) {
          it = pending.erase(it);
          continue;
        }
        *it = now + 5000;  // sem espaço livre: tenta de novo depois
      }
      ++it;
    }
  }
}

bool Game::spawnMonster(size_t spawnIndex) {
  const Spawn& s = spawns_[spawnIndex];
  Position pos;
  if (!findFreeTile(s.center, s.radius, pos, true)) return false;
  // Não nasce na frente de jogadores.
  for (auto& [id, p] : players_)
    if (std::abs(p->pos.x - pos.x) <= kViewX && std::abs(p->pos.y - pos.y) <= kViewY) return false;

  const MonsterType& t = monsterTypes_.at(s.monster);
  auto m = std::make_unique<Monster>();
  m->id = nextMonsterId_++;
  m->name = t.name;
  m->type = &t;
  m->pos = pos;
  m->health = m->maxHealth = t.health;
  m->moveDelay = t.moveDelay;
  m->spawnIndex = spawnIndex;
  m->nextWander = nowMs() + random(0, 3000);
  monsters_.emplace(m->id, std::move(m));
  return true;
}

void Game::cleanupDead() {
  for (auto it = monsters_.begin(); it != monsters_.end();) {
    if (!it->second->alive()) it = monsters_.erase(it);
    else ++it;
  }
}

// ---------------------------------------------------------------------------
// Envio de estado para os clientes
// ---------------------------------------------------------------------------

void Game::sendToPlayer(Player& p, const std::string& message) {
  if (auto conn = p.connection.lock()) conn->send(message);
}

void Game::sendStates() {
  for (auto& [id, p] : players_) sendState(*p);
}

void Game::sendState(Player& p) {
  json::object you;
  you["id"] = p.id;
  you["x"] = p.pos.x;
  you["y"] = p.pos.y;
  you["hp"] = p.health;
  you["maxHp"] = p.maxHealth;
  you["mana"] = p.mana;
  you["maxMana"] = p.maxMana;
  you["level"] = p.level;
  you["exp"] = p.experience;
  you["expLevel"] = experienceForLevel(p.level);
  you["expNext"] = experienceForLevel(p.level + 1);
  you["target"] = p.target;

  json::array creatures;
  auto addCreature = [&](const Creature& c, bool player, const std::string& color, const std::string& shape) {
    if (!c.alive()) return;
    if (std::abs(c.pos.x - p.pos.x) > kViewX || std::abs(c.pos.y - p.pos.y) > kViewY) return;
    json::object o;
    o["id"] = c.id;
    o["name"] = c.name;
    o["x"] = c.pos.x;
    o["y"] = c.pos.y;
    o["dir"] = directionName(c.dir);
    o["hp"] = c.maxHealth > 0 ? (c.health * 100) / c.maxHealth : 0;
    o["player"] = player;
    o["color"] = color;
    o["shape"] = shape;
    o["speed"] = c.moveDelay;
    creatures.push_back(std::move(o));
  };
  for (auto& [id, other] : players_) addCreature(*other, true, vocations_[other->vocation].color, "human");
  for (auto& [id, m] : monsters_) addCreature(*m, false, m->type->color, m->type->shape);

  json::array effects;
  for (const Effect& e : effects_) {
    if (std::abs(e.pos.x - p.pos.x) > kViewX || std::abs(e.pos.y - p.pos.y) > kViewY) continue;
    effects.push_back(json::object{{"x", e.pos.x}, {"y", e.pos.y}, {"kind", e.kind}, {"text", e.text}});
  }

  json::object msg{{"t", "state"}, {"you", std::move(you)}, {"creatures", std::move(creatures)},
                   {"effects", std::move(effects)}};
  sendToPlayer(p, json::serialize(msg));
}

void Game::sendMessage(Player& p, const std::string& text, const std::string& kind) {
  sendToPlayer(p, json::serialize(json::object{{"t", "msg"}, {"kind", kind}, {"text", text}}));
}

void Game::broadcast(const std::string& text) {
  for (auto& [id, p] : players_) sendMessage(*p, text, "broadcast");
}

void Game::addEffect(Position pos, const std::string& kind, const std::string& text) {
  effects_.push_back({pos, kind, text});
}

// ---------------------------------------------------------------------------
// Entrada e saída de jogadores
// ---------------------------------------------------------------------------

Database::PlayerRow Game::newCharacter(int64_t accountId, const std::string& name, int vocation) const {
  const Vocation& v = vocations_.at(vocation);
  Database::PlayerRow row;
  row.accountId = accountId;
  row.name = name;
  row.vocation = vocation;
  row.level = 1;
  row.experience = 0;
  row.health = v.baseHealth;
  row.mana = v.baseMana;
  row.x = map_.templePosition().x;
  row.y = map_.templePosition().y;
  return row;
}

bool Game::isOnline(const std::string& name) const {
  for (auto& [id, p] : players_) {
    if (p->name.size() != name.size()) continue;
    bool same = std::equal(name.begin(), name.end(), p->name.begin(),
                           [](char a, char b) { return std::tolower(a) == std::tolower(b); });
    if (same) return true;
  }
  return false;
}

Player* Game::enterGame(const std::shared_ptr<Connection>& conn, const Database::PlayerRow& row,
                        std::string& error) {
  if (row.vocation < 0 || row.vocation >= static_cast<int>(vocations_.size())) {
    error = "Vocação inválida.";
    return nullptr;
  }
  auto p = std::make_unique<Player>();
  p->id = nextPlayerId_++;
  p->dbId = row.id;
  p->accountId = row.accountId;
  p->name = row.name;
  p->vocation = row.vocation;
  p->level = std::max(1, row.level);
  p->experience = row.experience;
  p->moveDelay = 220;
  p->lastRegen = nowMs();
  p->connection = conn;
  updateStats(*p);
  p->health = row.health > 0 ? std::min(row.health, p->maxHealth) : p->maxHealth;
  p->mana = std::clamp(row.mana, 0, p->maxMana);

  Position wanted{row.x, row.y};
  if (!map_.isWalkable(wanted)) wanted = map_.templePosition();
  Position pos;
  if (!findFreeTile(wanted, 6, pos, false) && !findFreeTile(map_.templePosition(), 10, pos, false)) {
    error = "Não há espaço livre para entrar no mundo.";
    return nullptr;
  }
  p->pos = pos;

  Player* raw = p.get();
  players_.emplace(raw->id, std::move(p));

  conn->send(json::serialize(json::object{
      {"t", "map"}, {"w", map_.width()}, {"h", map_.height()}, {"tiles", map_.tiles()}}));
  conn->send(json::serialize(json::object{{"t", "enter"},
                                          {"id", raw->id},
                                          {"name", raw->name},
                                          {"vocation", vocations_[raw->vocation].name},
                                          {"moveDelay", raw->moveDelay}}));
  addEffect(raw->pos, "teleport");
  LOG(raw->name << " entrou no jogo.");
  lua_.onLogin(raw->id);
  return raw;
}

void Game::leaveGame(CreatureId id) {
  auto it = players_.find(id);
  if (it == players_.end()) return;
  Player& p = *it->second;
  lua_.onLogout(id);
  savePlayer(p);
  addEffect(p.pos, "poff");
  LOG(p.name << " saiu do jogo.");
  for (auto& [mid, m] : monsters_)
    if (m->target == id) m->target = 0;
  players_.erase(it);
}

void Game::savePlayer(Player& p) {
  Database::PlayerRow row;
  row.id = p.dbId;
  row.level = p.level;
  row.experience = p.experience;
  row.health = p.health;
  row.mana = p.mana;
  row.x = p.pos.x;
  row.y = p.pos.y;
  db_.savePlayer(row);
}

// ---------------------------------------------------------------------------
// Ações dos jogadores
// ---------------------------------------------------------------------------

void Game::playerMove(CreatureId id, Direction dir) {
  Player* p = getPlayer(id);
  if (!p) return;
  int64_t now = nowMs();
  // Pequena tolerância para variação de latência.
  if (now - p->lastMove < p->moveDelay - 40) return;
  if (moveCreature(*p, dir, now)) lua_.onMove(p->id, p->pos);
}

bool Game::moveCreature(Creature& c, Direction dir, int64_t now) {
  c.dir = dir;
  Position np = step(c.pos, dir);
  if (!canStepOn(np)) return false;
  c.pos = np;
  c.lastMove = now;
  return true;
}

void Game::playerSay(CreatureId id, std::string text) {
  Player* p = getPlayer(id);
  if (!p) return;
  auto notSpace = [](unsigned char ch) { return !std::isspace(ch); };
  text.erase(text.begin(), std::find_if(text.begin(), text.end(), notSpace));
  text.erase(std::find_if(text.rbegin(), text.rend(), notSpace).base(), text.end());
  for (char& ch : text)
    if (static_cast<unsigned char>(ch) < 32) ch = ' ';
  if (text.empty()) return;
  if (text.size() > 255) text.resize(255);

  if (lua_.onSay(p->id, text)) return;

  std::string msg = json::serialize(json::object{
      {"t", "msg"}, {"kind", "say"}, {"from", p->name}, {"fromId", p->id}, {"text", text}});
  for (auto& [oid, other] : players_)
    if (distance(other->pos, p->pos) <= kChatRange) sendToPlayer(*other, msg);
}

void Game::playerSetTarget(CreatureId id, CreatureId target) {
  Player* p = getPlayer(id);
  if (!p) return;
  if (target == 0) {
    p->target = 0;
    return;
  }
  Monster* m = getMonster(target);
  if (!m || !m->alive() || distance(p->pos, m->pos) > kViewX) {
    p->target = 0;
    return;
  }
  p->target = target;
}

// ---------------------------------------------------------------------------
// Combate
// ---------------------------------------------------------------------------

bool Game::canAttack(const Creature& attacker, const Creature& target) const {
  if (!attacker.alive() || !target.alive() || &attacker == &target) return false;
  // Sem PvP por enquanto: jogadores só atacam monstros e vice-versa.
  return attacker.isPlayer() != target.isPlayer();
}

void Game::damage(Creature* attacker, Creature& target, int amount, const std::string& effect) {
  if (!target.alive()) return;
  amount = std::max(0, amount);
  target.health -= amount;
  addEffect(target.pos, effect, amount > 0 ? std::to_string(amount) : "0");

  if (attacker && !target.isPlayer() && attacker->isPlayer()) target.target = attacker->id;
  if (target.health <= 0) {
    target.health = 0;
    onDeath(target, attacker);
  }
}

void Game::heal(Creature& c, int amount) {
  if (!c.alive() || amount <= 0) return;
  c.health = std::min(c.maxHealth, c.health + amount);
  addEffect(c.pos, "heal", std::to_string(amount));
}

void Game::onDeath(Creature& dead, Creature* killer) {
  if (!dead.isPlayer()) {
    auto& m = static_cast<Monster&>(dead);
    addEffect(m.pos, "death");
    spawns_[m.spawnIndex].pending.push_back(nowMs() + spawns_[m.spawnIndex].respawnMs);
    if (killer && killer->isPlayer()) {
      auto& p = static_cast<Player&>(*killer);
      int64_t exp = static_cast<int64_t>(m.type->experience * expRate_);
      sendMessage(p, "Você derrotou " + m.name + ". (+" + std::to_string(exp) + " exp)", "event");
      addExperience(p, exp);
      lua_.onKill(p.id, m.name);
    }
    return;
  }

  auto& p = static_cast<Player&>(dead);
  lua_.onDeath(p.id);
  int64_t lost = p.experience / 10;
  p.experience -= lost;
  while (p.level > 1 && p.experience < experienceForLevel(p.level)) --p.level;
  updateStats(p);
  p.health = p.maxHealth;
  p.mana = p.maxMana;
  p.target = 0;
  addEffect(p.pos, "death");
  Position pos;
  if (findFreeTile(map_.templePosition(), 10, pos, false)) p.pos = pos;
  for (auto& [mid, m] : monsters_)
    if (m->target == p.id) m->target = 0;
  addEffect(p.pos, "teleport");
  sendMessage(p, "Você morreu e perdeu " + std::to_string(lost) + " de experiência.", "warning");
}

void Game::addExperience(Player& p, int64_t amount) {
  if (amount <= 0) return;
  p.experience += amount;
  int oldLevel = p.level;
  while (p.experience >= experienceForLevel(p.level + 1)) ++p.level;
  if (p.level != oldLevel) {
    updateStats(p);
    p.health = p.maxHealth;
    p.mana = p.maxMana;
    addEffect(p.pos, "levelup", "Nível " + std::to_string(p.level));
    sendMessage(p, "Você avançou do nível " + std::to_string(oldLevel) + " para o nível " +
                       std::to_string(p.level) + ".", "event");
    lua_.onLevelUp(p.id, p.level);
  }
}

void Game::updateStats(Player& p) {
  const Vocation& v = vocations_[p.vocation];
  p.maxHealth = v.baseHealth + (p.level - 1) * v.healthPerLevel;
  p.maxMana = v.baseMana + (p.level - 1) * v.manaPerLevel;
  p.health = std::min(p.health, p.maxHealth);
  p.mana = std::min(p.mana, p.maxMana);
}

// ---------------------------------------------------------------------------
// Utilidades
// ---------------------------------------------------------------------------

Creature* Game::getCreature(CreatureId id) {
  if (Player* p = getPlayer(id)) return p;
  return getMonster(id);
}

Player* Game::getPlayer(CreatureId id) {
  auto it = players_.find(id);
  return it == players_.end() ? nullptr : it->second.get();
}

Monster* Game::getMonster(CreatureId id) {
  auto it = monsters_.find(id);
  return it == monsters_.end() || !it->second->alive() ? nullptr : it->second.get();
}

std::vector<Player*> Game::onlinePlayers() {
  std::vector<Player*> out;
  for (auto& [id, p] : players_) out.push_back(p.get());
  return out;
}

std::vector<CreatureId> Game::creaturesInRange(Position center, int radius) {
  std::vector<CreatureId> out;
  for (auto& [id, p] : players_)
    if (distance(p->pos, center) <= radius) out.push_back(id);
  for (auto& [id, m] : monsters_)
    if (m->alive() && distance(m->pos, center) <= radius) out.push_back(id);
  return out;
}

bool Game::teleport(Creature& c, Position to) {
  Position pos;
  if (!map_.isWalkable(to) || !findFreeTile(to, 2, pos, false)) return false;
  addEffect(c.pos, "poff");
  c.pos = pos;
  addEffect(c.pos, "teleport");
  return true;
}

bool Game::isOccupied(Position pos) const {
  for (auto& [id, p] : players_)
    if (p->pos == pos) return true;
  for (auto& [id, m] : monsters_)
    if (m->alive() && m->pos == pos) return true;
  return false;
}

bool Game::findFreeTile(Position center, int radius, Position& out, bool randomize) {
  if (randomize) {
    for (int attempt = 0; attempt < 30; ++attempt) {
      Position p{center.x + random(-radius, radius), center.y + random(-radius, radius)};
      if (canStepOn(p)) {
        out = p;
        return true;
      }
    }
  }
  for (int r = 0; r <= radius; ++r)
    for (int dy = -r; dy <= r; ++dy)
      for (int dx = -r; dx <= r; ++dx) {
        if (std::max(std::abs(dx), std::abs(dy)) != r) continue;
        Position p{center.x + dx, center.y + dy};
        if (canStepOn(p)) {
          out = p;
          return true;
        }
      }
  return false;
}
