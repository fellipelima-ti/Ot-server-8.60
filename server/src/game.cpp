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
constexpr int kNpcRange = 4;  // distância para conversar e negociar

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
    lua_getfield(L, -1, "startItems");
    if (lua_istable(L, -1)) {
      for (lua_Integer j = 1; j <= static_cast<lua_Integer>(lua_rawlen(L, -1)); ++j) {
        lua_rawgeti(L, -1, j);
        if (lua_istable(L, -1)) {
          lua_rawgeti(L, -1, 1);
          lua_rawgeti(L, -2, 2);
          std::string id = lua_isstring(L, -2) ? lua_tostring(L, -2) : "";
          int count = lua_isnumber(L, -1) ? static_cast<int>(lua_tointeger(L, -1)) : 1;
          lua_pop(L, 2);
          if (!id.empty()) v.startItems.emplace_back(id, count);
        }
        lua_pop(L, 1);
      }
    }
    lua_pop(L, 1);
    vocations_.push_back(v);
    lua_pop(L, 1);
  }
  lua_pop(L, 1);
  if (vocations_.empty()) {
    LOG("Nenhuma vocação definida");
    return false;
  }

  if (!lua_.runFile(dataDir + "/items.lua")) return false;
  lua_getglobal(L, "items");
  if (lua_istable(L, -1)) {
    for (lua_Integer i = 1; i <= static_cast<lua_Integer>(lua_rawlen(L, -1)); ++i) {
      lua_rawgeti(L, -1, i);
      ItemType t;
      t.id = luaFieldString(L, -1, "id", "");
      t.name = luaFieldString(L, -1, "name", t.id);
      t.icon = luaFieldString(L, -1, "icon", "misc");
      t.color = luaFieldString(L, -1, "color", "#cccccc");
      t.description = luaFieldString(L, -1, "description", "");
      std::string slot = luaFieldString(L, -1, "slot", "");
      t.slot = slot.empty() ? Slot::None : slotFromName(slot);
      if (!slot.empty() && t.slot == Slot::None) LOG("Item " << t.id << ": espaço desconhecido '" << slot << "'");
      t.stackable = luaFieldBool(L, -1, "stackable", false);
      t.twoHanded = luaFieldBool(L, -1, "twoHanded", false);
      t.attack = static_cast<int>(luaFieldInt(L, -1, "attack", 0));
      t.defense = static_cast<int>(luaFieldInt(L, -1, "defense", 0));
      t.magic = static_cast<int>(luaFieldInt(L, -1, "magic", 0));
      t.range = static_cast<int>(luaFieldInt(L, -1, "range", 0));
      t.level = static_cast<int>(luaFieldInt(L, -1, "level", 0));
      t.heal = static_cast<int>(luaFieldInt(L, -1, "heal", 0));
      t.mana = static_cast<int>(luaFieldInt(L, -1, "mana", 0));
      t.value = luaFieldInt(L, -1, "value", 0);
      t.maxStack = std::max(1, static_cast<int>(luaFieldInt(L, -1, "maxStack", Inventory::kMaxStack)));
      if (t.slot != Slot::None) t.stackable = false;
      lua_getfield(L, -1, "vocations");
      if (lua_istable(L, -1)) {
        for (lua_Integer j = 1; j <= static_cast<lua_Integer>(lua_rawlen(L, -1)); ++j) {
          lua_rawgeti(L, -1, j);
          std::string name = lua_isstring(L, -1) ? lua_tostring(L, -1) : "";
          lua_pop(L, 1);
          bool found = false;
          for (size_t v = 0; v < vocations_.size(); ++v)
            if (vocations_[v].name == name) {
              t.vocations.insert(static_cast<int>(v));
              found = true;
            }
          if (!found) LOG("Item " << t.id << ": vocação desconhecida '" << name << "'");
        }
      }
      lua_pop(L, 1);
      if (t.id.empty()) LOG("Item sem id ignorado");
      else if (!items_.emplace(t.id, t).second) LOG("Item duplicado: " << t.id);
      lua_pop(L, 1);
    }
  }
  lua_pop(L, 1);

  for (auto& v : vocations_)
    for (auto& [id, count] : v.startItems)
      if (!items_.count(id)) LOG("Item inicial desconhecido: " << id);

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
      lua_getfield(L, -1, "loot");
      if (lua_istable(L, -1)) {
        for (lua_Integer j = 1; j <= static_cast<lua_Integer>(lua_rawlen(L, -1)); ++j) {
          lua_rawgeti(L, -1, j);
          LootEntry e;
          std::string id = luaFieldString(L, -1, "item", "");
          e.type = itemType(id);
          e.chance = luaFieldNumber(L, -1, "chance", 100);
          e.min = static_cast<int>(luaFieldInt(L, -1, "min", 1));
          e.max = static_cast<int>(luaFieldInt(L, -1, "max", e.min));
          if (e.type) t.loot.push_back(e);
          else LOG("Loot de " << t.name << ": item desconhecido '" << id << "'");
          lua_pop(L, 1);
        }
      }
      lua_pop(L, 1);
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

  std::string currency = lua_.getString("currencyItem", "moeda_ouro");
  currency_ = itemType(currency);
  if (!currency_) LOG("Aviso: item de moeda '" << currency << "' não existe; lojas desativadas.");

  if (!lua_.runFile(dataDir + "/npcs.lua") || !loadNpcs()) return false;

  // Bibliotecas (data/lib) e depois scripts (data/scripts), em ordem alfabética.
  std::vector<std::filesystem::path> libs;
  for (auto& entry : std::filesystem::directory_iterator(dataDir + "/lib"))
    if (entry.path().extension() == ".lua") libs.push_back(entry.path());
  std::sort(libs.begin(), libs.end());
  for (auto& path : libs)
    if (!lua_.runFile(path.string())) return false;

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

  LOG(vocations_.size() << " vocações, " << items_.size() << " itens, " << npcs_.size() << " NPCs, "
                        << monsterTypes_.size() << " tipos de monstro, " << spawned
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
  processNpcs(now);
  processGround(now);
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

    if (p.inventoryDirty) sendInventory(p);
    if (p.shopNpc) {
      Npc* npc = getNpc(p.shopNpc);
      if (!npc || distance(npc->pos, p.pos) > kNpcRange) closeShop(p);
    }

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
    int range = p.inventory.weaponRange() > 0 ? p.inventory.weaponRange() : voc.attackRange;
    if (distance(p.pos, m->pos) <= range && now - p.lastAttack >= voc.attackDelay) {
      p.lastAttack = now;
      int weapon = p.inventory.totalAttack();
      int dmg = random(voc.minDamage, voc.maxDamage) + p.level / 2 + random(weapon / 2, weapon);
      if (range > 1) addEffect(m->pos, "arrow");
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
          int def = target->inventory.totalDefense();
          damage(&m, *target, random(t.minDamage, t.maxDamage) - random(def / 2, def), "hit");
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
    o["npc"] = c.isNpc();
    o["color"] = color;
    o["shape"] = shape;
    o["speed"] = c.moveDelay;
    creatures.push_back(std::move(o));
  };
  for (auto& [id, other] : players_) addCreature(*other, true, vocations_[other->vocation].color, "human");
  for (auto& [id, m] : monsters_) addCreature(*m, false, m->type->color, m->type->shape);
  for (auto& [id, n] : npcs_) addCreature(*n, false, n->color, n->shape);

  json::array effects;
  for (const Effect& e : effects_) {
    if (std::abs(e.pos.x - p.pos.x) > kViewX || std::abs(e.pos.y - p.pos.y) > kViewY) continue;
    effects.push_back(json::object{{"x", e.pos.x}, {"y", e.pos.y}, {"kind", e.kind}, {"text", e.text}});
  }

  int64_t now = nowMs();
  json::array ground, nearby;
  for (const auto& [key, pile] : ground_) {
    if (pile.items.empty()) continue;
    if (std::abs(pile.pos.x - p.pos.x) > kViewX || std::abs(pile.pos.y - p.pos.y) > kViewY) continue;
    const ItemStack& top = pile.items.back();
    ground.push_back(json::object{{"x", pile.pos.x}, {"y", pile.pos.y}, {"id", top.type->id},
                                  {"n", static_cast<int>(pile.items.size())}});
    if (distance(pile.pos, p.pos) <= 1) {
      json::array list;
      for (const auto& s : pile.items) list.push_back(json::object{{"id", s.type->id}, {"count", s.count}});
      bool locked = pile.ownerDbId && pile.ownerDbId != p.dbId && now < pile.ownerUntil;
      nearby.push_back(json::object{{"x", pile.pos.x}, {"y", pile.pos.y}, {"items", std::move(list)},
                                    {"locked", locked}});
    }
  }

  json::object msg{{"t", "state"}, {"you", std::move(you)}, {"creatures", std::move(creatures)},
                   {"effects", std::move(effects)}, {"ground", std::move(ground)},
                   {"nearby", std::move(nearby)}};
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
  for (const auto& it : db_.loadItems(row.id)) {
    const ItemType* type = itemType(it.item);
    if (!type) {
      LOG("Item desconhecido '" << it.item << "' de " << row.name << " ignorado.");
      continue;
    }
    ItemStack stack{type, std::max(1, it.count)};
    if (it.slot >= 0 && it.slot < Inventory::kBackpackSlots) p->inventory.backpack[it.slot] = stack;
    else if (it.slot >= 100 && it.slot < 100 + kEquipmentSlots) p->inventory.equipment[it.slot - 100] = stack;
  }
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
  sendItemCatalog(*conn);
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

  std::vector<Database::ItemRow> items;
  for (int i = 0; i < Inventory::kBackpackSlots; ++i) {
    const auto& s = p.inventory.backpack[i];
    if (!s.empty()) items.push_back({i, s.type->id, s.count});
  }
  for (int i = 0; i < kEquipmentSlots; ++i) {
    const auto& s = p.inventory.equipment[i];
    if (!s.empty()) items.push_back({100 + i, s.type->id, s.count});
  }
  db_.saveItems(p.dbId, items);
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

void Game::playerSay(CreatureId id, std::string text, CreatureId onlyNpc) {
  Player* p = getPlayer(id);
  if (!p) return;
  auto notSpace = [](unsigned char ch) { return !std::isspace(ch); };
  text.erase(text.begin(), std::find_if(text.begin(), text.end(), notSpace));
  text.erase(std::find_if(text.rbegin(), text.rend(), notSpace).base(), text.end());
  for (char& ch : text)
    if (static_cast<unsigned char>(ch) < 32) ch = ' ';
  if (text.empty()) return;
  if (text.size() > 255) text.resize(255);

  if (!onlyNpc && lua_.onSay(p->id, text)) return;

  std::string msg = json::serialize(json::object{
      {"t", "msg"}, {"kind", "say"}, {"from", p->name}, {"fromId", p->id}, {"text", text}});
  for (auto& [oid, other] : players_)
    if (distance(other->pos, p->pos) <= kChatRange) sendToPlayer(*other, msg);

  // NPCs ao alcance ouvem, do mais próximo ao mais distante; o primeiro que responder encerra.
  std::vector<Npc*> listeners;
  for (auto& [nid, n] : npcs_)
    if ((!onlyNpc || nid == onlyNpc) && distance(n->pos, p->pos) <= kNpcRange) listeners.push_back(n.get());
  std::sort(listeners.begin(), listeners.end(),
            [&](Npc* a, Npc* b) { return distance(a->pos, p->pos) < distance(b->pos, p->pos); });
  CreatureId speaker = p->id;
  for (Npc* n : listeners) {
    if (lua_.onNpcHear(n->id, speaker, text)) break;
    if (!getPlayer(speaker)) break;
  }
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
  if (attacker.isNpc() || target.isNpc()) return false;
  // Sem PvP por enquanto: jogadores só atacam monstros e vice-versa.
  return attacker.isPlayer() != target.isPlayer();
}

void Game::damage(Creature* attacker, Creature& target, int amount, const std::string& effect) {
  if (!target.alive()) return;
  amount = std::max(0, amount);
  target.health -= amount;
  if (amount == 0) addEffect(target.pos, "block");
  else addEffect(target.pos, effect, std::to_string(amount));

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
    dropLoot(m, killer && killer->isPlayer() ? static_cast<Player*>(killer) : nullptr);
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
  if (Npc* n = getNpc(id)) return n;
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
  for (auto& [id, n] : npcs_)
    if (n->pos == pos) return true;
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

// ---------------------------------------------------------------------------
// Itens, inventário e loot
// ---------------------------------------------------------------------------

namespace {
constexpr int64_t kLootOwnerMs = 15000;    // loot reservado para quem matou
constexpr int64_t kGroundExpireMs = 120000;  // itens somem do chão
constexpr size_t kMaxPileStacks = 20;
constexpr int kUseDelayMs = 1000;

json::value stackJson(const ItemStack& s) {
  if (s.empty()) return nullptr;
  return json::object{{"id", s.type->id}, {"count", s.count}};
}

std::string itemLabel(const ItemType* t, int count) {
  return count > 1 ? std::to_string(count) + "x " + t->name : t->name;
}
}  // namespace

const ItemType* Game::itemType(const std::string& id) const {
  auto it = items_.find(id);
  return it == items_.end() ? nullptr : &it->second;
}

std::vector<Database::ItemRow> Game::startItemRows(int vocation) const {
  Inventory inv;
  for (auto& [id, count] : vocations_.at(vocation).startItems)
    if (const ItemType* t = itemType(id)) {
      // Equipa direto o que for equipável e ainda tiver o espaço livre.
      if (t->equippable() && inv.equipment[static_cast<int>(t->slot)].empty())
        inv.equipment[static_cast<int>(t->slot)] = {t, 1};
      else
        inv.add(t, count);
    }
  std::vector<Database::ItemRow> rows;
  for (int i = 0; i < Inventory::kBackpackSlots; ++i)
    if (!inv.backpack[i].empty()) rows.push_back({i, inv.backpack[i].type->id, inv.backpack[i].count});
  for (int i = 0; i < kEquipmentSlots; ++i)
    if (!inv.equipment[i].empty()) rows.push_back({100 + i, inv.equipment[i].type->id, inv.equipment[i].count});
  return rows;
}

int Game::giveItem(Player& p, const ItemType* type, int count) {
  int added = p.inventory.add(type, count);
  if (added > 0) p.inventoryDirty = true;
  return added;
}

bool Game::takeItem(Player& p, const ItemType* type, int count) {
  if (!p.inventory.remove(type, count)) return false;
  p.inventoryDirty = true;
  return true;
}

void Game::sendItemCatalog(Connection& conn) {
  json::object list;
  for (const auto& [id, t] : items_) {
    json::array vocs;
    for (int v : t.vocations) vocs.push_back(json::string(vocations_[v].name));
    list[id] = json::object{{"name", t.name},           {"icon", t.icon},         {"color", t.color},
                            {"description", t.description}, {"slot", slotName(t.slot)},
                            {"stackable", t.stackable}, {"twoHanded", t.twoHanded}, {"attack", t.attack},
                            {"defense", t.defense},     {"magic", t.magic},       {"range", t.range},
                            {"level", t.level},         {"heal", t.heal},         {"mana", t.mana},
                            {"value", t.value},         {"vocations", std::move(vocs)}};
  }
  conn.send(json::serialize(json::object{{"t", "items"}, {"list", std::move(list)}}));
}

void Game::sendInventory(Player& p) {
  p.inventoryDirty = false;
  json::array backpack;
  for (const auto& s : p.inventory.backpack) backpack.push_back(stackJson(s));
  json::object equipment;
  for (int i = 0; i < kEquipmentSlots; ++i)
    equipment[slotName(static_cast<Slot>(i))] = stackJson(p.inventory.equipment[i]);
  const Vocation& voc = vocations_[p.vocation];
  int range = p.inventory.weaponRange() > 0 ? p.inventory.weaponRange() : voc.attackRange;
  sendToPlayer(p, json::serialize(json::object{{"t", "inventory"},
                                               {"backpack", std::move(backpack)},
                                               {"equipment", std::move(equipment)},
                                               {"attack", p.inventory.totalAttack()},
                                               {"defense", p.inventory.totalDefense()},
                                               {"magic", p.inventory.totalMagic()},
                                               {"range", range}}));
}

void Game::addToGround(Position pos, const ItemType* type, int count, int64_t ownerDbId) {
  if (!type || count <= 0) return;
  int64_t now = nowMs();
  GroundPile& pile = ground_[groundKey(pos)];
  if (pile.items.empty()) {
    pile.pos = pos;
    pile.ownerDbId = ownerDbId;
    pile.ownerUntil = ownerDbId ? now + kLootOwnerMs : 0;
  }
  pile.expires = now + kGroundExpireMs;
  if (type->stackable) {
    for (auto& s : pile.items) {
      if (count == 0) break;
      if (s.type == type && s.count < type->maxStack) {
        int n = std::min(count, type->maxStack - s.count);
        s.count += n;
        count -= n;
      }
    }
  }
  while (count > 0 && pile.items.size() < kMaxPileStacks) {
    int n = type->stackable ? std::min(count, type->maxStack) : 1;
    pile.items.push_back({type, n});
    count -= n;
  }
}

void Game::processGround(int64_t now) {
  for (auto it = ground_.begin(); it != ground_.end();) {
    if (it->second.items.empty() || now >= it->second.expires) it = ground_.erase(it);
    else ++it;
  }
}

void Game::dropLoot(Monster& m, Player* killer) {
  std::vector<std::string> names;
  for (const LootEntry& e : m.type->loot) {
    if (std::uniform_real_distribution<double>(0, 100)(rng_) >= e.chance) continue;
    int count = random(e.min, e.max);
    if (count <= 0) continue;
    addToGround(m.pos, e.type, count, killer ? killer->dbId : 0);
    names.push_back(itemLabel(e.type, count));
  }
  if (!killer) return;
  std::string text = "Loot de " + m.name + ": ";
  if (names.empty()) text += "nada.";
  for (size_t i = 0; i < names.size(); ++i) text += names[i] + (i + 1 < names.size() ? ", " : ".");
  sendMessage(*killer, text, "loot");
}

void Game::playerPickup(CreatureId id, Position pos, int index) {
  Player* p = getPlayer(id);
  if (!p) return;
  auto it = ground_.find(groundKey(pos));
  if (!map_.inBounds(pos) || it == ground_.end() || it->second.items.empty()) return;
  GroundPile& pile = it->second;
  if (distance(p->pos, pos) > 1) {
    sendMessage(*p, "Chegue mais perto para pegar.", "warning");
    return;
  }
  int64_t now = nowMs();
  if (pile.ownerDbId && pile.ownerDbId != p->dbId && now < pile.ownerUntil) {
    sendMessage(*p, "Este loot ainda pertence a outro jogador.", "warning");
    return;
  }

  bool full = false;
  auto take = [&](ItemStack& s) {
    int added = giveItem(*p, s.type, s.count);
    if (added > 0) sendMessage(*p, "Você pegou " + itemLabel(s.type, added) + ".", "loot");
    s.count -= added;
    if (s.count > 0) full = true;
  };
  if (index < 0) {
    for (auto& s : pile.items) take(s);
  } else if (index < static_cast<int>(pile.items.size())) {
    take(pile.items[index]);
  }
  std::erase_if(pile.items, [](const ItemStack& s) { return s.count <= 0; });
  if (full) sendMessage(*p, "Sua mochila está cheia.", "warning");
  if (pile.items.empty()) ground_.erase(it);
}

void Game::playerDrop(CreatureId id, int slot) {
  Player* p = getPlayer(id);
  if (!p || slot < 0 || slot >= Inventory::kBackpackSlots) return;
  ItemStack& s = p->inventory.backpack[slot];
  if (s.empty()) return;
  GroundPile* pile = nullptr;
  if (auto it = ground_.find(groundKey(p->pos)); it != ground_.end()) pile = &it->second;
  if (pile && pile->items.size() >= kMaxPileStacks) {
    sendMessage(*p, "Não há espaço aqui para largar mais itens.", "warning");
    return;
  }
  addToGround(p->pos, s.type, s.count, 0);
  s.clear();
  p->inventoryDirty = true;
}

void Game::playerUnequip(CreatureId id, Slot slot) {
  Player* p = getPlayer(id);
  if (!p || slot == Slot::None || slot == Slot::Count) return;
  ItemStack& s = p->inventory.equipment[static_cast<int>(slot)];
  if (s.empty()) return;
  if (p->inventory.add(s.type, s.count) != s.count) {
    sendMessage(*p, "Sua mochila está cheia.", "warning");
    return;
  }
  s.clear();
  updateStats(*p);
  p->inventoryDirty = true;
}

void Game::playerUseItem(CreatureId id, int slot) {
  Player* p = getPlayer(id);
  if (!p || slot < 0 || slot >= Inventory::kBackpackSlots) return;
  const ItemStack& s = p->inventory.backpack[slot];
  if (s.empty()) return;
  if (lua_.onUseItem(p->id, s.type->id, slot)) {
    p->inventoryDirty = true;
    return;
  }
  if (s.type->equippable()) equip(*p, slot);
  else if (s.type->usable()) useConsumable(*p, slot);
  else sendMessage(*p, "Você não pode usar este item.", "warning");
}

bool Game::equip(Player& p, int slot) {
  Inventory& inv = p.inventory;
  const ItemType* t = inv.backpack[slot].type;
  if (p.level < t->level) {
    sendMessage(p, "Você precisa do nível " + std::to_string(t->level) + " para usar " + t->name + ".", "warning");
    return false;
  }
  if (!t->vocations.empty() && !t->vocations.count(p.vocation)) {
    sendMessage(p, "Sua vocação não pode usar " + t->name + ".", "warning");
    return false;
  }

  // Arma de duas mãos não combina com escudo.
  auto& weapon = inv.equipment[static_cast<int>(Slot::Weapon)];
  auto& shield = inv.equipment[static_cast<int>(Slot::Shield)];
  ItemStack* conflict = nullptr;
  if (t->slot == Slot::Weapon && t->twoHanded && !shield.empty()) conflict = &shield;
  if (t->slot == Slot::Shield && !weapon.empty() && weapon.type->twoHanded) conflict = &weapon;

  auto& target = inv.equipment[static_cast<int>(t->slot)];
  // Equipáveis nunca empilham: o espaço da mochila recebe o item que estava equipado.
  // Se ele ficar vazio, sobra um espaço livre para o item em conflito.
  int freeAfter = inv.freeSlots() + (target.empty() ? 1 : 0);
  if (conflict && freeAfter < 1) {
    sendMessage(p, "Libere espaço na mochila para trocar de equipamento.", "warning");
    return false;
  }
  std::swap(target, inv.backpack[slot]);
  if (conflict) {
    inv.add(conflict->type, conflict->count);
    conflict->clear();
  }
  updateStats(p);
  p.inventoryDirty = true;
  return true;
}

void Game::useConsumable(Player& p, int slot) {
  int64_t now = nowMs();
  if (now - p.lastUse < kUseDelayMs) return;
  ItemStack& s = p.inventory.backpack[slot];
  const ItemType* t = s.type;
  if (t->level > p.level) {
    sendMessage(p, "Você precisa do nível " + std::to_string(t->level) + " para usar " + t->name + ".", "warning");
    return;
  }
  p.lastUse = now;
  if (t->heal > 0) heal(p, t->heal);
  if (t->mana > 0) {
    p.mana = std::min(p.maxMana, p.mana + t->mana);
    addEffect(p.pos, "mana", std::to_string(t->mana));
  }
  if (--s.count <= 0) s.clear();
  p.inventoryDirty = true;
}

// ---------------------------------------------------------------------------
// NPCs e lojas
// ---------------------------------------------------------------------------

bool Game::loadNpcs() {
  lua_State* L = lua_.state();
  lua_getglobal(L, "npcs");
  if (!lua_istable(L, -1)) {
    lua_pop(L, 1);
    return true;
  }
  for (lua_Integer i = 1; i <= static_cast<lua_Integer>(lua_rawlen(L, -1)); ++i) {
    lua_rawgeti(L, -1, i);
    auto n = std::make_unique<Npc>();
    n->id = nextNpcId_++;
    n->name = luaFieldString(L, -1, "name", "");
    n->color = luaFieldString(L, -1, "color", "#d0b080");
    n->shape = luaFieldString(L, -1, "shape", "human");
    n->radius = static_cast<int>(luaFieldInt(L, -1, "radius", 2));
    n->home = {static_cast<int>(luaFieldInt(L, -1, "x", 0)), static_cast<int>(luaFieldInt(L, -1, "y", 0))};
    n->moveDelay = static_cast<int>(luaFieldInt(L, -1, "moveDelay", 500));
    n->health = n->maxHealth = 100;

    lua_getfield(L, -1, "shop");
    if (lua_istable(L, -1)) {
      for (lua_Integer j = 1; j <= static_cast<lua_Integer>(lua_rawlen(L, -1)); ++j) {
        lua_rawgeti(L, -1, j);
        std::string id = luaFieldString(L, -1, "item", "");
        NpcShopEntry e{itemType(id), luaFieldInt(L, -1, "buy", 0), luaFieldInt(L, -1, "sell", 0)};
        if (!e.type) LOG("Loja de " << n->name << ": item desconhecido '" << id << "'");
        else if (e.type == currency_) LOG("Loja de " << n->name << ": a moeda não pode ser negociada");
        else n->shop.push_back(e);
        lua_pop(L, 1);
      }
    }
    lua_pop(L, 1);

    bool unique = true;
    for (auto& [oid, other] : npcs_)
      if (other->name == n->name) unique = false;
    Position pos;
    if (n->name.empty() || !unique) {
      LOG("NPC sem nome ou com nome repetido ignorado: '" << n->name << "'");
    } else if (!findFreeTile(n->home, 3, pos, false)) {
      LOG("NPC " << n->name << " sem lugar livre perto de " << n->home.x << "," << n->home.y);
    } else {
      if (!(pos == n->home)) LOG("NPC " << n->name << " movido para " << pos.x << "," << pos.y);
      n->pos = n->home = pos;
      n->nextWander = nowMs() + random(1000, 6000);
      npcs_.emplace(n->id, std::move(n));
    }
    lua_pop(L, 1);
  }
  lua_pop(L, 1);
  return true;
}

Npc* Game::getNpc(CreatureId id) {
  auto it = npcs_.find(id);
  return it == npcs_.end() ? nullptr : it->second.get();
}

void Game::processNpcs(int64_t now) {
  for (auto& [id, n] : npcs_) {
    if (now >= n->nextThink) {
      n->nextThink = now + 1000;
      lua_.onNpcThink(id);
    }
    if (n->radius <= 0 || now < n->nextWander || now < n->busyUntil) continue;
    n->nextWander = now + random(3000, 8000);
    Direction d = static_cast<Direction>(random(0, 3));
    if (distance(step(n->pos, d), n->home) <= n->radius) moveCreature(*n, d, now);
  }
}

void Game::npcSay(Npc& npc, const std::string& text, Player* listener) {
  if (listener) {
    int dx = listener->pos.x - npc.pos.x, dy = listener->pos.y - npc.pos.y;
    if (dx || dy)
      npc.dir = std::abs(dx) > std::abs(dy) ? (dx > 0 ? Direction::East : Direction::West)
                                            : (dy > 0 ? Direction::South : Direction::North);
    npc.busyUntil = nowMs() + 8000;
  }
  std::string msg = json::serialize(json::object{
      {"t", "msg"}, {"kind", "npc"}, {"from", npc.name}, {"fromId", npc.id}, {"text", text}});
  for (auto& [id, p] : players_)
    if (distance(p->pos, npc.pos) <= kChatRange) sendToPlayer(*p, msg);
}

bool Game::openShop(Npc& npc, Player& p) {
  if (npc.shop.empty() || !currency_ || distance(npc.pos, p.pos) > kNpcRange) return false;
  p.shopNpc = npc.id;
  json::array list;
  for (const auto& e : npc.shop)
    list.push_back(json::object{{"id", e.type->id}, {"buy", e.buy}, {"sell", e.sell}});
  sendToPlayer(p, json::serialize(json::object{{"t", "shop"},
                                               {"npc", npc.id},
                                               {"name", npc.name},
                                               {"currency", currency_->id},
                                               {"items", std::move(list)}}));
  return true;
}

void Game::closeShop(Player& p) {
  if (!p.shopNpc) return;
  p.shopNpc = 0;
  sendToPlayer(p, json::serialize(json::object{{"t", "shop_close"}}));
}

void Game::playerCloseShop(CreatureId id) {
  if (Player* p = getPlayer(id)) closeShop(*p);
}

void Game::playerTalk(CreatureId id, CreatureId npcId) {
  Player* p = getPlayer(id);
  Npc* n = getNpc(npcId);
  if (!p || !n) return;
  if (distance(p->pos, n->pos) > kNpcRange) {
    sendMessage(*p, "Chegue mais perto para falar com " + n->name + ".", "warning");
    return;
  }
  playerSay(id, "oi", npcId);
}

namespace {
const NpcShopEntry* findShopEntry(const Npc& npc, const std::string& item) {
  for (const auto& e : npc.shop)
    if (e.type->id == item) return &e;
  return nullptr;
}
}  // namespace

void Game::playerBuy(CreatureId id, CreatureId npcId, const std::string& item, int count) {
  Player* p = getPlayer(id);
  Npc* n = getNpc(npcId);
  if (!p || !n || p->shopNpc != npcId || distance(p->pos, n->pos) > kNpcRange) return;
  const NpcShopEntry* e = findShopEntry(*n, item);
  if (!e || e->buy <= 0 || count < 1 || count > 100) return;

  int64_t cost = e->buy * count;
  // Trabalha numa cópia: só confirma se tudo der certo.
  Inventory copy = p->inventory;
  if (copy.countOf(currency_) < cost) {
    sendMessage(*p, "Você não tem moedas suficientes.", "warning");
    return;
  }
  copy.remove(currency_, static_cast<int>(cost));
  if (copy.add(e->type, count) != count) {
    sendMessage(*p, "Não há espaço na sua mochila.", "warning");
    return;
  }
  p->inventory = copy;
  p->inventoryDirty = true;
  sendMessage(*p, "Você comprou " + itemLabel(e->type, count) + " por " + std::to_string(cost) + " moedas.",
              "loot");
}

void Game::playerSell(CreatureId id, CreatureId npcId, const std::string& item, int count) {
  Player* p = getPlayer(id);
  Npc* n = getNpc(npcId);
  if (!p || !n || p->shopNpc != npcId || distance(p->pos, n->pos) > kNpcRange) return;
  const NpcShopEntry* e = findShopEntry(*n, item);
  if (!e || e->sell <= 0 || count < 1) return;
  count = std::min({count, p->inventory.countOf(e->type), 10000});
  if (count <= 0) {
    sendMessage(*p, "Você não tem esse item na mochila.", "warning");
    return;
  }
  int64_t gain = e->sell * count;
  Inventory copy = p->inventory;
  copy.remove(e->type, count);
  if (copy.add(currency_, static_cast<int>(gain)) != gain) {
    sendMessage(*p, "Não há espaço na mochila para as moedas.", "warning");
    return;
  }
  p->inventory = copy;
  p->inventoryDirty = true;
  sendMessage(*p, "Você vendeu " + itemLabel(e->type, count) + " por " + std::to_string(gain) + " moedas.",
              "loot");
}
