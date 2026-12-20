#include <boost/asio.hpp>

#include <csignal>

#include "common.h"
#include "database.h"
#include "game.h"
#include "map.h"
#include "network.h"
#include "scripting.h"

int main(int argc, char** argv) {
  std::string dataDir = argc > 1 ? argv[1] : "data";

  Scripting lua;
  if (!lua.runFile(dataDir + "/config.lua")) return 1;

  std::string serverName = lua.getString("serverName", "Aurelith");
  auto port = static_cast<unsigned short>(lua.getInt("port", 7171));
  std::string clientDir = lua.getString("clientDir", "client");
  std::string dbPath = lua.getString("database", "aurelith.db");
  std::string mapFile = lua.getString("mapFile", dataDir + "/world.txt");

  LOG("Iniciando " << serverName << "...");

  Map map;
  std::string error;
  if (!map.load(mapFile, error)) {
    LOG("Erro ao carregar o mapa: " << error);
    return 1;
  }
  LOG("Mapa " << mapFile << " carregado (" << map.width() << "x" << map.height() << ").");

  Database db;
  if (!db.open(dbPath)) return 1;

  boost::asio::io_context io{1};
  Game game(io, db, map, lua);
  lua.bindGame(&game);
  if (!game.loadData(dataDir)) return 1;

  try {
    Server server(io, port, clientDir, game, db);
    boost::asio::signal_set signals(io, SIGINT, SIGTERM);
    signals.async_wait([&](const boost::system::error_code&, int) {
      LOG("Encerrando...");
      game.shutdown();
      io.stop();
    });

    game.start();
    server.start();
    LOG(serverName << " online! Abra http://localhost:" << port << " no navegador.");
    io.run();
  } catch (const std::exception& e) {
    LOG("Erro fatal: " << e.what());
    return 1;
  }
  return 0;
}
