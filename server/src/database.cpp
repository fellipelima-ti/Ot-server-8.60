#include "database.h"

#include <stdexcept>

#include "common.h"

namespace {
// Pequeno invólucro RAII sobre sqlite3_stmt.
class Stmt {
 public:
  Stmt(sqlite3* db, const char* sql) : db_(db) {
    if (sqlite3_prepare_v2(db, sql, -1, &stmt_, nullptr) != SQLITE_OK)
      throw std::runtime_error(sqlite3_errmsg(db));
  }
  ~Stmt() { sqlite3_finalize(stmt_); }
  Stmt(const Stmt&) = delete;
  Stmt& operator=(const Stmt&) = delete;

  Stmt& bind(int i, int64_t v) { sqlite3_bind_int64(stmt_, i, v); return *this; }
  Stmt& bind(int i, const std::string& v) {
    sqlite3_bind_text(stmt_, i, v.c_str(), -1, SQLITE_TRANSIENT);
    return *this;
  }
  bool step() {
    int rc = sqlite3_step(stmt_);
    if (rc == SQLITE_ROW) return true;
    if (rc == SQLITE_DONE) return false;
    throw std::runtime_error(sqlite3_errmsg(db_));
  }
  int64_t i64(int col) { return sqlite3_column_int64(stmt_, col); }
  std::string text(int col) {
    auto p = sqlite3_column_text(stmt_, col);
    return p ? reinterpret_cast<const char*>(p) : "";
  }

 private:
  sqlite3* db_;
  sqlite3_stmt* stmt_ = nullptr;
};

constexpr const char* kPlayerColumns =
    "id, account_id, name, vocation, level, experience, health, mana, pos_x, pos_y";

Database::PlayerRow readPlayer(Stmt& s) {
  Database::PlayerRow r;
  r.id = s.i64(0);
  r.accountId = s.i64(1);
  r.name = s.text(2);
  r.vocation = static_cast<int>(s.i64(3));
  r.level = static_cast<int>(s.i64(4));
  r.experience = s.i64(5);
  r.health = static_cast<int>(s.i64(6));
  r.mana = static_cast<int>(s.i64(7));
  r.x = static_cast<int>(s.i64(8));
  r.y = static_cast<int>(s.i64(9));
  return r;
}
}  // namespace

Database::~Database() {
  if (db_) sqlite3_close(db_);
}

bool Database::exec(const char* sql) {
  char* err = nullptr;
  if (sqlite3_exec(db_, sql, nullptr, nullptr, &err) != SQLITE_OK) {
    LOG("Erro SQL: " << (err ? err : "?"));
    sqlite3_free(err);
    return false;
  }
  return true;
}

bool Database::open(const std::string& path) {
  if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
    LOG("Não foi possível abrir o banco " << path << ": " << sqlite3_errmsg(db_));
    return false;
  }
  return exec("PRAGMA journal_mode=WAL;") && exec("PRAGMA foreign_keys=ON;") &&
         exec(
             "CREATE TABLE IF NOT EXISTS accounts ("
             "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
             "  name TEXT NOT NULL UNIQUE COLLATE NOCASE,"
             "  password_hash TEXT NOT NULL,"
             "  salt TEXT NOT NULL,"
             "  created_at INTEGER NOT NULL DEFAULT (strftime('%s','now')));"
             "CREATE TABLE IF NOT EXISTS players ("
             "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
             "  account_id INTEGER NOT NULL REFERENCES accounts(id),"
             "  name TEXT NOT NULL UNIQUE COLLATE NOCASE,"
             "  vocation INTEGER NOT NULL,"
             "  level INTEGER NOT NULL DEFAULT 1,"
             "  experience INTEGER NOT NULL DEFAULT 0,"
             "  health INTEGER NOT NULL,"
             "  mana INTEGER NOT NULL,"
             "  pos_x INTEGER NOT NULL,"
             "  pos_y INTEGER NOT NULL);"
             "CREATE TABLE IF NOT EXISTS player_items ("
             "  player_id INTEGER NOT NULL REFERENCES players(id) ON DELETE CASCADE,"
             "  slot INTEGER NOT NULL,"
             "  item TEXT NOT NULL,"
             "  count INTEGER NOT NULL DEFAULT 1,"
             "  PRIMARY KEY (player_id, slot));");
}

std::optional<Database::Account> Database::findAccount(const std::string& name) {
  Stmt s(db_, "SELECT id, name, password_hash, salt FROM accounts WHERE name = ?");
  s.bind(1, name);
  if (!s.step()) return std::nullopt;
  return Account{s.i64(0), s.text(1), s.text(2), s.text(3)};
}

std::optional<int64_t> Database::createAccount(const std::string& name, const std::string& hash,
                                               const std::string& salt) {
  try {
    Stmt s(db_, "INSERT INTO accounts (name, password_hash, salt) VALUES (?, ?, ?)");
    s.bind(1, name).bind(2, hash).bind(3, salt);
    s.step();
    return sqlite3_last_insert_rowid(db_);
  } catch (const std::exception& e) {
    LOG("createAccount: " << e.what());
    return std::nullopt;
  }
}

std::vector<Database::PlayerRow> Database::playersByAccount(int64_t accountId) {
  std::vector<PlayerRow> out;
  Stmt s(db_, (std::string("SELECT ") + kPlayerColumns + " FROM players WHERE account_id = ? ORDER BY name").c_str());
  s.bind(1, accountId);
  while (s.step()) out.push_back(readPlayer(s));
  return out;
}

std::optional<Database::PlayerRow> Database::playerByName(const std::string& name) {
  Stmt s(db_, (std::string("SELECT ") + kPlayerColumns + " FROM players WHERE name = ?").c_str());
  s.bind(1, name);
  if (!s.step()) return std::nullopt;
  return readPlayer(s);
}

bool Database::createPlayer(PlayerRow& r) {
  try {
    Stmt s(db_,
           "INSERT INTO players (account_id, name, vocation, level, experience, health, mana, pos_x, pos_y)"
           " VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)");
    s.bind(1, r.accountId).bind(2, r.name).bind(3, int64_t{r.vocation}).bind(4, int64_t{r.level})
        .bind(5, r.experience).bind(6, int64_t{r.health}).bind(7, int64_t{r.mana})
        .bind(8, int64_t{r.x}).bind(9, int64_t{r.y});
    s.step();
    r.id = sqlite3_last_insert_rowid(db_);
    return true;
  } catch (const std::exception& e) {
    LOG("createPlayer: " << e.what());
    return false;
  }
}

bool Database::savePlayer(const PlayerRow& r) {
  try {
    Stmt s(db_,
           "UPDATE players SET level = ?, experience = ?, health = ?, mana = ?, pos_x = ?, pos_y = ?"
           " WHERE id = ?");
    s.bind(1, int64_t{r.level}).bind(2, r.experience).bind(3, int64_t{r.health}).bind(4, int64_t{r.mana})
        .bind(5, int64_t{r.x}).bind(6, int64_t{r.y}).bind(7, r.id);
    s.step();
    return true;
  } catch (const std::exception& e) {
    LOG("savePlayer: " << e.what());
    return false;
  }
}

std::vector<Database::ItemRow> Database::loadItems(int64_t playerId) {
  std::vector<ItemRow> out;
  Stmt s(db_, "SELECT slot, item, count FROM player_items WHERE player_id = ? ORDER BY slot");
  s.bind(1, playerId);
  while (s.step()) out.push_back({static_cast<int>(s.i64(0)), s.text(1), static_cast<int>(s.i64(2))});
  return out;
}

bool Database::saveItems(int64_t playerId, const std::vector<ItemRow>& items) {
  if (!exec("BEGIN")) return false;
  try {
    Stmt del(db_, "DELETE FROM player_items WHERE player_id = ?");
    del.bind(1, playerId);
    del.step();
    for (const auto& it : items) {
      Stmt ins(db_, "INSERT INTO player_items (player_id, slot, item, count) VALUES (?, ?, ?, ?)");
      ins.bind(1, playerId).bind(2, int64_t{it.slot}).bind(3, it.item).bind(4, int64_t{it.count});
      ins.step();
    }
  } catch (const std::exception& e) {
    LOG("saveItems: " << e.what());
    exec("ROLLBACK");
    return false;
  }
  return exec("COMMIT");
}
