#include "scripting.h"

#include "game.h"

namespace {
Game* g_game = nullptr;

CreatureId argCid(lua_State* L, int i) { return static_cast<CreatureId>(luaL_checkinteger(L, i)); }

Player* argPlayer(lua_State* L, int i) { return g_game->getPlayer(argCid(L, i)); }

int l_sendMessage(lua_State* L) {
  if (Player* p = argPlayer(L, 1))
    g_game->sendMessage(*p, luaL_checkstring(L, 2), luaL_optstring(L, 3, "info"));
  return 0;
}

int l_broadcast(lua_State* L) {
  g_game->broadcast(luaL_checkstring(L, 1));
  return 0;
}

int l_getName(lua_State* L) {
  if (Creature* c = g_game->getCreature(argCid(L, 1))) {
    lua_pushstring(L, c->name.c_str());
    return 1;
  }
  return 0;
}

int l_isPlayer(lua_State* L) {
  lua_pushboolean(L, argPlayer(L, 1) != nullptr);
  return 1;
}

int l_getPosition(lua_State* L) {
  if (Creature* c = g_game->getCreature(argCid(L, 1))) {
    lua_pushinteger(L, c->pos.x);
    lua_pushinteger(L, c->pos.y);
    return 2;
  }
  return 0;
}

int l_teleport(lua_State* L) {
  Creature* c = g_game->getCreature(argCid(L, 1));
  bool ok = c && g_game->teleport(*c, {static_cast<int>(luaL_checkinteger(L, 2)),
                                       static_cast<int>(luaL_checkinteger(L, 3))});
  lua_pushboolean(L, ok);
  return 1;
}

int l_getTemplePosition(lua_State* L) {
  Position p = g_game->templePosition();
  lua_pushinteger(L, p.x);
  lua_pushinteger(L, p.y);
  return 2;
}

int l_getLevel(lua_State* L) {
  if (Player* p = argPlayer(L, 1)) {
    lua_pushinteger(L, p->level);
    return 1;
  }
  return 0;
}

int l_getVocation(lua_State* L) {
  if (Player* p = argPlayer(L, 1)) {
    lua_pushstring(L, g_game->vocations()[p->vocation].name.c_str());
    return 1;
  }
  return 0;
}

int l_getHealth(lua_State* L) {
  if (Creature* c = g_game->getCreature(argCid(L, 1))) {
    lua_pushinteger(L, c->health);
    lua_pushinteger(L, c->maxHealth);
    return 2;
  }
  return 0;
}

int l_getMana(lua_State* L) {
  if (Player* p = argPlayer(L, 1)) {
    lua_pushinteger(L, p->mana);
    lua_pushinteger(L, p->maxMana);
    return 2;
  }
  return 0;
}

int l_addHealth(lua_State* L) {
  if (Creature* c = g_game->getCreature(argCid(L, 1)))
    g_game->heal(*c, static_cast<int>(luaL_checkinteger(L, 2)));
  return 0;
}

int l_addMana(lua_State* L) {
  if (Player* p = argPlayer(L, 1)) {
    p->mana = std::clamp(p->mana + static_cast<int>(luaL_checkinteger(L, 2)), 0, p->maxMana);
  }
  return 0;
}

int l_getTarget(lua_State* L) {
  Creature* c = g_game->getCreature(argCid(L, 1));
  if (c && c->target && g_game->getCreature(c->target)) {
    lua_pushinteger(L, c->target);
    return 1;
  }
  return 0;
}

int l_doDamage(lua_State* L) {
  Creature* attacker = g_game->getCreature(argCid(L, 1));
  Creature* target = g_game->getCreature(argCid(L, 2));
  int amount = static_cast<int>(luaL_checkinteger(L, 3));
  std::string effect = luaL_optstring(L, 4, "hit");
  bool ok = target && attacker && g_game->canAttack(*attacker, *target);
  if (ok) g_game->damage(attacker, *target, amount, effect);
  lua_pushboolean(L, ok);
  return 1;
}

int l_sendEffect(lua_State* L) {
  g_game->addEffect({static_cast<int>(luaL_checkinteger(L, 1)), static_cast<int>(luaL_checkinteger(L, 2))},
                    luaL_checkstring(L, 3), luaL_optstring(L, 4, ""));
  return 0;
}

int l_getDistance(lua_State* L) {
  Creature* a = g_game->getCreature(argCid(L, 1));
  Creature* b = g_game->getCreature(argCid(L, 2));
  if (!a || !b) return 0;
  lua_pushinteger(L, distance(a->pos, b->pos));
  return 1;
}

int l_getCreaturesInRange(lua_State* L) {
  Position center{static_cast<int>(luaL_checkinteger(L, 1)), static_cast<int>(luaL_checkinteger(L, 2))};
  int radius = static_cast<int>(luaL_checkinteger(L, 3));
  auto list = g_game->creaturesInRange(center, radius);
  lua_createtable(L, static_cast<int>(list.size()), 0);
  int i = 1;
  for (CreatureId id : list) {
    lua_pushinteger(L, id);
    lua_rawseti(L, -2, i++);
  }
  return 1;
}

int l_getOnlinePlayers(lua_State* L) {
  auto list = g_game->onlinePlayers();
  lua_createtable(L, static_cast<int>(list.size()), 0);
  int i = 1;
  for (Player* p : list) {
    lua_pushinteger(L, p->id);
    lua_rawseti(L, -2, i++);
  }
  return 1;
}

int l_addItem(lua_State* L) {
  Player* p = argPlayer(L, 1);
  const ItemType* t = g_game->itemType(luaL_checkstring(L, 2));
  int count = static_cast<int>(luaL_optinteger(L, 3, 1));
  lua_pushinteger(L, p && t ? g_game->giveItem(*p, t, count) : 0);
  return 1;
}

int l_removeItem(lua_State* L) {
  Player* p = argPlayer(L, 1);
  const ItemType* t = g_game->itemType(luaL_checkstring(L, 2));
  int count = static_cast<int>(luaL_optinteger(L, 3, 1));
  lua_pushboolean(L, p && t && g_game->takeItem(*p, t, count));
  return 1;
}

int l_getItemCount(lua_State* L) {
  Player* p = argPlayer(L, 1);
  const ItemType* t = g_game->itemType(luaL_checkstring(L, 2));
  lua_pushinteger(L, p && t ? p->inventory.countOf(t) : 0);
  return 1;
}

int l_getItemName(lua_State* L) {
  if (const ItemType* t = g_game->itemType(luaL_checkstring(L, 1))) {
    lua_pushstring(L, t->name.c_str());
    return 1;
  }
  return 0;
}

int l_getMagicBonus(lua_State* L) {
  Player* p = argPlayer(L, 1);
  lua_pushinteger(L, p ? p->inventory.totalMagic() : 0);
  return 1;
}

int l_isNpc(lua_State* L) {
  lua_pushboolean(L, g_game->getNpc(argCid(L, 1)) != nullptr);
  return 1;
}

int l_npcSay(lua_State* L) {
  if (Npc* n = g_game->getNpc(argCid(L, 1))) {
    Player* listener = lua_isnoneornil(L, 3) ? nullptr : argPlayer(L, 3);
    g_game->npcSay(*n, luaL_checkstring(L, 2), listener);
  }
  return 0;
}

int l_openShop(lua_State* L) {
  Npc* n = g_game->getNpc(argCid(L, 1));
  Player* p = argPlayer(L, 2);
  lua_pushboolean(L, n && p && g_game->openShop(*n, *p));
  return 1;
}

int l_closeShop(lua_State* L) {
  if (Player* p = argPlayer(L, 1)) g_game->closeShop(*p);
  return 0;
}

int l_getTime(lua_State* L) {
  lua_pushinteger(L, nowMs());
  return 1;
}
}  // namespace

Scripting::Scripting() : L_(luaL_newstate()) {
  luaL_openlibs(L_);
  registerApi();
}

Scripting::~Scripting() { lua_close(L_); }

void Scripting::bindGame(Game* game) { g_game = game; }

void Scripting::registerApi() {
  static const luaL_Reg api[] = {
      {"sendMessage", l_sendMessage},   {"broadcast", l_broadcast},
      {"getName", l_getName},           {"isPlayer", l_isPlayer},
      {"getPosition", l_getPosition},   {"teleport", l_teleport},
      {"getTemplePosition", l_getTemplePosition},
      {"getLevel", l_getLevel},         {"getVocation", l_getVocation},
      {"getHealth", l_getHealth},       {"getMana", l_getMana},
      {"addHealth", l_addHealth},       {"addMana", l_addMana},
      {"getTarget", l_getTarget},       {"doDamage", l_doDamage},
      {"sendEffect", l_sendEffect},     {"getDistance", l_getDistance},
      {"getCreaturesInRange", l_getCreaturesInRange},
      {"getOnlinePlayers", l_getOnlinePlayers},
      {"getTime", l_getTime},
      {"addItem", l_addItem},           {"removeItem", l_removeItem},
      {"getItemCount", l_getItemCount}, {"getItemName", l_getItemName},
      {"getMagicBonus", l_getMagicBonus},
      {"isNpc", l_isNpc},               {"npcSay", l_npcSay},
      {"openShop", l_openShop},         {"closeShop", l_closeShop},
  };
  for (const auto& fn : api) lua_register(L_, fn.name, fn.func);
}

bool Scripting::runFile(const std::string& path) {
  if (luaL_dofile(L_, path.c_str()) != LUA_OK) {
    LOG("Erro Lua em " << path << ": " << lua_tostring(L_, -1));
    lua_pop(L_, 1);
    return false;
  }
  return true;
}

std::string Scripting::getString(const char* global, const std::string& def) {
  lua_getglobal(L_, global);
  std::string out = lua_isstring(L_, -1) ? lua_tostring(L_, -1) : def;
  lua_pop(L_, 1);
  return out;
}

int64_t Scripting::getInt(const char* global, int64_t def) {
  lua_getglobal(L_, global);
  int64_t out = lua_isnumber(L_, -1) ? static_cast<int64_t>(lua_tonumber(L_, -1)) : def;
  lua_pop(L_, 1);
  return out;
}

double Scripting::getNumber(const char* global, double def) {
  lua_getglobal(L_, global);
  double out = lua_isnumber(L_, -1) ? lua_tonumber(L_, -1) : def;
  lua_pop(L_, 1);
  return out;
}

bool Scripting::callEvent(const char* name, const std::function<int()>& pushArgs, int nresults) {
  lua_getglobal(L_, name);
  if (!lua_isfunction(L_, -1)) {
    lua_pop(L_, 1);
    return false;
  }
  int nargs = pushArgs();
  if (lua_pcall(L_, nargs, nresults, 0) != LUA_OK) {
    LOG("Erro no evento " << name << ": " << lua_tostring(L_, -1));
    lua_pop(L_, 1);
    return false;
  }
  return true;
}

void Scripting::onLogin(CreatureId cid) {
  callEvent("onLogin", [&] { lua_pushinteger(L_, cid); return 1; }, 0);
}

void Scripting::onLogout(CreatureId cid) {
  callEvent("onLogout", [&] { lua_pushinteger(L_, cid); return 1; }, 0);
}

bool Scripting::onSay(CreatureId cid, const std::string& text) {
  if (!callEvent("onSay", [&] { lua_pushinteger(L_, cid); lua_pushstring(L_, text.c_str()); return 2; }, 1))
    return false;
  bool consumed = lua_toboolean(L_, -1);
  lua_pop(L_, 1);
  return consumed;
}

void Scripting::onMove(CreatureId cid, Position pos) {
  callEvent("onMove", [&] {
    lua_pushinteger(L_, cid);
    lua_pushinteger(L_, pos.x);
    lua_pushinteger(L_, pos.y);
    return 3;
  }, 0);
}

void Scripting::onKill(CreatureId cid, const std::string& monsterName) {
  callEvent("onKill", [&] { lua_pushinteger(L_, cid); lua_pushstring(L_, monsterName.c_str()); return 2; }, 0);
}

void Scripting::onDeath(CreatureId cid) {
  callEvent("onDeath", [&] { lua_pushinteger(L_, cid); return 1; }, 0);
}

void Scripting::onLevelUp(CreatureId cid, int level) {
  callEvent("onLevelUp", [&] { lua_pushinteger(L_, cid); lua_pushinteger(L_, level); return 2; }, 0);
}

bool Scripting::onUseItem(CreatureId cid, const std::string& item, int slot) {
  if (!callEvent("onUseItem", [&] {
        lua_pushinteger(L_, cid);
        lua_pushstring(L_, item.c_str());
        lua_pushinteger(L_, slot);
        return 3;
      }, 1))
    return false;
  bool handled = lua_toboolean(L_, -1);
  lua_pop(L_, 1);
  return handled;
}

bool Scripting::onNpcHear(CreatureId npc, CreatureId cid, const std::string& text) {
  if (!callEvent("onNpcHear", [&] {
        lua_pushinteger(L_, npc);
        lua_pushinteger(L_, cid);
        lua_pushstring(L_, text.c_str());
        return 3;
      }, 1))
    return false;
  bool handled = lua_toboolean(L_, -1);
  lua_pop(L_, 1);
  return handled;
}

void Scripting::onNpcThink(CreatureId npc) {
  callEvent("onNpcThink", [&] { lua_pushinteger(L_, npc); return 1; }, 0);
}

int64_t luaFieldInt(lua_State* L, int idx, const char* key, int64_t def) {
  idx = lua_absindex(L, idx);
  lua_getfield(L, idx, key);
  int64_t out = lua_isnumber(L, -1) ? static_cast<int64_t>(lua_tonumber(L, -1)) : def;
  lua_pop(L, 1);
  return out;
}

double luaFieldNumber(lua_State* L, int idx, const char* key, double def) {
  idx = lua_absindex(L, idx);
  lua_getfield(L, idx, key);
  double out = lua_isnumber(L, -1) ? lua_tonumber(L, -1) : def;
  lua_pop(L, 1);
  return out;
}

std::string luaFieldString(lua_State* L, int idx, const char* key, const std::string& def) {
  idx = lua_absindex(L, idx);
  lua_getfield(L, idx, key);
  std::string out = lua_isstring(L, -1) ? lua_tostring(L, -1) : def;
  lua_pop(L, 1);
  return out;
}

bool luaFieldBool(lua_State* L, int idx, const char* key, bool def) {
  idx = lua_absindex(L, idx);
  lua_getfield(L, idx, key);
  bool out = lua_isnil(L, -1) ? def : lua_toboolean(L, -1);
  lua_pop(L, 1);
  return out;
}
