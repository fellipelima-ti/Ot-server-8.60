#pragma once

#include <boost/asio.hpp>

#include <memory>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

#include "common.h"
#include "database.h"
#include "map.h"

class Connection;
class Scripting;

struct Vocation {
  std::string name;
  std::string color;
  int baseHealth = 150, healthPerLevel = 10;
  int baseMana = 20, manaPerLevel = 5;
  int healthRegen = 2, manaRegen = 2;  // por ciclo de regeneração
  int minDamage = 2, maxDamage = 6;
  int attackRange = 1;
  int attackDelay = 1000;
};

struct MonsterType {
  std::string name;
  std::string color;
  std::string shape;  // dica visual para o cliente
  int health = 20;
  int minDamage = 0, maxDamage = 3;
  int64_t experience = 5;
  int moveDelay = 500;
  int attackDelay = 1500;
  int sight = 5;
  bool aggressive = true;
};

struct Creature {
  CreatureId id = 0;
  std::string name;
  Position pos;
  Direction dir = Direction::South;
  int health = 1, maxHealth = 1;
  int moveDelay = 250;
  int64_t lastMove = 0;
  int64_t lastAttack = 0;
  CreatureId target = 0;

  virtual ~Creature() = default;
  virtual bool isPlayer() const = 0;
  bool alive() const { return health > 0; }
};

struct Player : Creature {
  int64_t dbId = 0;
  int64_t accountId = 0;
  int vocation = 0;
  int level = 1;
  int64_t experience = 0;
  int mana = 0, maxMana = 0;
  int64_t lastRegen = 0;
  std::weak_ptr<Connection> connection;
  bool isPlayer() const override { return true; }
};

struct Monster : Creature {
  const MonsterType* type = nullptr;
  size_t spawnIndex = 0;
  int64_t nextWander = 0;
  bool isPlayer() const override { return false; }
};

struct Spawn {
  std::string monster;
  Position center;
  int radius = 3;
  int count = 1;
  int respawnMs = 30000;
  std::vector<int64_t> pending;  // horários de renascimento agendados
};

struct Effect {
  Position pos;
  std::string kind;
  std::string text;
};

class Game {
 public:
  Game(boost::asio::io_context& io, Database& db, Map& map, Scripting& lua);

  bool loadData(const std::string& dataDir);
  void start();
  void shutdown();

  // Sessões
  Database::PlayerRow newCharacter(int64_t accountId, const std::string& name, int vocation) const;
  Player* enterGame(const std::shared_ptr<Connection>& conn, const Database::PlayerRow& row, std::string& error);
  void leaveGame(CreatureId id);
  bool isOnline(const std::string& name) const;
  void playerMove(CreatureId id, Direction dir);
  void playerSay(CreatureId id, std::string text);
  void playerSetTarget(CreatureId id, CreatureId target);

  // API usada pelos scripts
  Creature* getCreature(CreatureId id);
  Player* getPlayer(CreatureId id);
  Monster* getMonster(CreatureId id);
  const std::vector<Vocation>& vocations() const { return vocations_; }
  std::vector<Player*> onlinePlayers();
  std::vector<CreatureId> creaturesInRange(Position center, int radius);
  Position templePosition() const { return map_.templePosition(); }
  void sendMessage(Player& p, const std::string& text, const std::string& kind = "info");
  void broadcast(const std::string& text);
  bool teleport(Creature& c, Position to);
  bool canAttack(const Creature& attacker, const Creature& target) const;
  void damage(Creature* attacker, Creature& target, int amount, const std::string& effect);
  void heal(Creature& c, int amount);
  void addEffect(Position pos, const std::string& kind, const std::string& text = "");

  static int64_t experienceForLevel(int level);

 private:
  void scheduleTick();
  void tick();
  void processPlayers(int64_t now);
  void processMonsters(int64_t now);
  void processSpawns(int64_t now);
  void sendStates();
  void sendState(Player& p);
  void cleanupDead();

  bool isOccupied(Position p) const;
  bool canStepOn(Position p) const { return map_.isWalkable(p) && !isOccupied(p); }
  bool findFreeTile(Position center, int radius, Position& out, bool randomize);
  bool moveCreature(Creature& c, Direction dir, int64_t now);
  void moveMonsterTowards(Monster& m, Position target, int64_t now);
  bool spawnMonster(size_t spawnIndex);

  void onDeath(Creature& dead, Creature* killer);
  void addExperience(Player& p, int64_t amount);
  void updateStats(Player& p);
  void savePlayer(Player& p);
  void sendToPlayer(Player& p, const std::string& message);
  int random(int min, int max);

  boost::asio::io_context& io_;
  boost::asio::steady_timer timer_;
  Database& db_;
  Map& map_;
  Scripting& lua_;

  std::vector<Vocation> vocations_;
  std::unordered_map<std::string, MonsterType> monsterTypes_;
  std::vector<Spawn> spawns_;
  std::unordered_map<CreatureId, std::unique_ptr<Player>> players_;
  std::unordered_map<CreatureId, std::unique_ptr<Monster>> monsters_;
  std::vector<Effect> effects_;

  CreatureId nextPlayerId_ = 0x10000000;
  CreatureId nextMonsterId_ = 0x40000000;
  double expRate_ = 1.0;
  int64_t saveIntervalMs_ = 5 * 60 * 1000;
  int64_t lastSave_ = 0;
  int regenIntervalMs_ = 3000;
  std::mt19937 rng_{std::random_device{}()};
};
