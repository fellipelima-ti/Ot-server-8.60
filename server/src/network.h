#pragma once

#include <boost/asio.hpp>
#include <boost/beast.hpp>

#include <memory>
#include <string>

class Game;
class Database;

// Interface que o jogo usa para falar com um cliente conectado.
class Connection {
 public:
  virtual ~Connection() = default;
  virtual void send(std::string message) = 0;
  virtual void disconnect() = 0;
};

// Servidor HTTP (arquivos do cliente) + WebSocket (protocolo do jogo) na mesma porta.
class Server {
 public:
  Server(boost::asio::io_context& io, unsigned short port, std::string clientDir, Game& game, Database& db);
  void start();

 private:
  void accept();

  boost::asio::io_context& io_;
  boost::asio::ip::tcp::acceptor acceptor_;
  std::string clientDir_;
  Game& game_;
  Database& db_;
};
