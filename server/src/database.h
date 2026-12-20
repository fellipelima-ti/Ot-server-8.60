#pragma once

#include <sqlite3.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class Database {
 public:
  struct Account {
    int64_t id = 0;
    std::string name;
    std::string passwordHash;
    std::string salt;
  };

  struct PlayerRow {
    int64_t id = 0;
    int64_t accountId = 0;
    std::string name;
    int vocation = 0;
    int level = 1;
    int64_t experience = 0;
    int health = 0;
    int mana = 0;
    int x = 0;
    int y = 0;
  };

  struct ItemRow {
    int slot = 0;  // 0..19 mochila, 100+ equipamento
    std::string item;
    int count = 1;
  };

  Database() = default;
  ~Database();
  Database(const Database&) = delete;
  Database& operator=(const Database&) = delete;

  bool open(const std::string& path);

  std::optional<Account> findAccount(const std::string& name);
  std::optional<int64_t> createAccount(const std::string& name, const std::string& hash, const std::string& salt);

  std::vector<PlayerRow> playersByAccount(int64_t accountId);
  std::optional<PlayerRow> playerByName(const std::string& name);
  bool createPlayer(PlayerRow& row);
  bool savePlayer(const PlayerRow& row);
  std::vector<ItemRow> loadItems(int64_t playerId);
  bool saveItems(int64_t playerId, const std::vector<ItemRow>& items);

 private:
  bool exec(const char* sql);
  sqlite3* db_ = nullptr;
};
