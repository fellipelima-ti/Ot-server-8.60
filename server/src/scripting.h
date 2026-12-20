#pragma once

#include <lua.hpp>

#include <functional>
#include <string>

#include "common.h"

class Game;

// Envolve o estado Lua: carrega config/scripts, expõe a API do jogo e dispara eventos.
class Scripting {
 public:
  Scripting();
  ~Scripting();
  Scripting(const Scripting&) = delete;
  Scripting& operator=(const Scripting&) = delete;

  bool runFile(const std::string& path);
  void bindGame(Game* game);
  lua_State* state() { return L_; }

  std::string getString(const char* global, const std::string& def);
  int64_t getInt(const char* global, int64_t def);
  double getNumber(const char* global, double def);

  // Eventos (definidos em data/lib/core.lua).
  void onLogin(CreatureId cid);
  void onLogout(CreatureId cid);
  bool onSay(CreatureId cid, const std::string& text);
  void onMove(CreatureId cid, Position pos);
  void onKill(CreatureId cid, const std::string& monsterName);
  void onDeath(CreatureId cid);
  void onLevelUp(CreatureId cid, int level);
  bool onUseItem(CreatureId cid, const std::string& item, int slot);
  bool onNpcHear(CreatureId npc, CreatureId cid, const std::string& text);
  void onNpcThink(CreatureId npc);

 private:
  // Empilha a função global `name`, chama pushArgs (que devolve o nº de argumentos)
  // e executa em modo protegido. Em caso de sucesso deixa `nresults` valores na pilha.
  bool callEvent(const char* name, const std::function<int()>& pushArgs, int nresults);
  void registerApi();

  lua_State* L_;
};

// Ajudantes para ler campos de tabelas Lua.
int64_t luaFieldInt(lua_State* L, int idx, const char* key, int64_t def);
double luaFieldNumber(lua_State* L, int idx, const char* key, double def);
std::string luaFieldString(lua_State* L, int idx, const char* key, const std::string& def);
bool luaFieldBool(lua_State* L, int idx, const char* key, bool def);
