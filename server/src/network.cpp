#include "network.h"

#include <boost/json.hpp>

#include <deque>
#include <regex>

#include "common.h"
#include "crypto.h"
#include "database.h"
#include "game.h"

namespace net = boost::asio;
namespace beast = boost::beast;
namespace http = beast::http;
namespace websocket = beast::websocket;
namespace json = boost::json;
using tcp = net::ip::tcp;

namespace {

std::string jstr(const json::object& o, const char* key) {
  if (auto* v = o.if_contains(key); v && v->is_string()) return std::string(v->as_string());
  return {};
}

int64_t jint(const json::object& o, const char* key, int64_t def = 0) {
  if (auto* v = o.if_contains(key)) {
    if (v->is_int64()) return v->as_int64();
    if (v->is_uint64()) return static_cast<int64_t>(v->as_uint64());
    if (v->is_double()) return static_cast<int64_t>(v->as_double());
  }
  return def;
}

std::string mimeType(const std::string& path) {
  auto ends = [&](const char* ext) {
    std::string e(ext);
    return path.size() >= e.size() && path.compare(path.size() - e.size(), e.size(), e) == 0;
  };
  if (ends(".html")) return "text/html; charset=utf-8";
  if (ends(".js")) return "application/javascript; charset=utf-8";
  if (ends(".css")) return "text/css; charset=utf-8";
  if (ends(".png")) return "image/png";
  if (ends(".svg")) return "image/svg+xml";
  if (ends(".json")) return "application/json";
  if (ends(".ico")) return "image/x-icon";
  return "application/octet-stream";
}

// ---------------------------------------------------------------------------
// Sessão WebSocket: conta, personagens e comandos de jogo.
// ---------------------------------------------------------------------------
class WsSession : public Connection, public std::enable_shared_from_this<WsSession> {
 public:
  WsSession(tcp::socket&& socket, Game& game, Database& db) : ws_(std::move(socket)), game_(game), db_(db) {}

  void run(http::request<http::string_body> req) {
    req_ = std::move(req);
    ws_.set_option(websocket::stream_base::timeout::suggested(beast::role_type::server));
    ws_.read_message_max(32 * 1024);
    ws_.async_accept(req_, [self = shared_from_this()](beast::error_code ec) {
      if (!ec) self->read();
    });
  }

  void send(std::string message) override {
    if (closed_) return;
    if (queue_.size() > 512) {  // cliente lento demais
      disconnect();
      return;
    }
    queue_.push_back(std::move(message));
    if (queue_.size() == 1) write();
  }

  void disconnect() override {
    if (closed_) return;
    closed_ = true;
    beast::error_code ec;
    beast::get_lowest_layer(ws_).socket().close(ec);
  }

 private:
  void write() {
    ws_.text(true);
    ws_.async_write(net::buffer(queue_.front()), [self = shared_from_this()](beast::error_code ec, size_t) {
      if (ec) {
        self->disconnect();
        return;
      }
      self->queue_.pop_front();
      if (!self->queue_.empty() && !self->closed_) self->write();
    });
  }

  void read() {
    ws_.async_read(buffer_, [self = shared_from_this()](beast::error_code ec, size_t) {
      if (ec) {
        self->onClose();
        return;
      }
      std::string text = beast::buffers_to_string(self->buffer_.data());
      self->buffer_.consume(self->buffer_.size());
      self->onMessage(text);
      self->read();
    });
  }

  void onClose() {
    closed_ = true;
    if (playerId_) {
      game_.leaveGame(playerId_);
      playerId_ = 0;
    }
  }

  void onMessage(const std::string& text) {
    // Limite simples contra flood.
    int64_t now = nowMs();
    if (now - rateWindow_ >= 1000) {
      rateWindow_ = now;
      rateCount_ = 0;
    }
    if (++rateCount_ > 40) {
      disconnect();
      return;
    }

    beast::error_code ec;
    json::value v = json::parse(text, ec);
    if (ec || !v.is_object()) return;
    const json::object& m = v.as_object();
    std::string type = jstr(m, "t");

    try {
      if (playerId_) {
        handleGame(type, m);
      } else {
        handleAccount(type, m);
      }
    } catch (const std::exception& e) {
      LOG("Erro ao tratar mensagem '" << type << "': " << e.what());
      sendError("Erro interno do servidor.");
    }
  }

  void handleGame(const std::string& type, const json::object& m) {
    if (type == "move") {
      std::string d = jstr(m, "dir");
      Direction dir;
      if (d == "n") dir = Direction::North;
      else if (d == "e") dir = Direction::East;
      else if (d == "s") dir = Direction::South;
      else if (d == "w") dir = Direction::West;
      else return;
      game_.playerMove(playerId_, dir);
    } else if (type == "say") {
      game_.playerSay(playerId_, jstr(m, "text"));
    } else if (type == "target") {
      game_.playerSetTarget(playerId_, static_cast<CreatureId>(jint(m, "id")));
    } else if (type == "use") {
      game_.playerUseItem(playerId_, static_cast<int>(jint(m, "slot", -1)));
    } else if (type == "unequip") {
      game_.playerUnequip(playerId_, slotFromName(jstr(m, "slot")));
    } else if (type == "drop") {
      game_.playerDrop(playerId_, static_cast<int>(jint(m, "slot", -1)));
    } else if (type == "pickup") {
      game_.playerPickup(playerId_, {static_cast<int>(jint(m, "x", -1)), static_cast<int>(jint(m, "y", -1))},
                         static_cast<int>(jint(m, "index", -1)));
    } else if (type == "talk") {
      game_.playerTalk(playerId_, static_cast<CreatureId>(jint(m, "id")));
    } else if (type == "buy") {
      game_.playerBuy(playerId_, static_cast<CreatureId>(jint(m, "npc")), jstr(m, "item"),
                      static_cast<int>(jint(m, "count", 1)));
    } else if (type == "sell") {
      game_.playerSell(playerId_, static_cast<CreatureId>(jint(m, "npc")), jstr(m, "item"),
                       static_cast<int>(jint(m, "count", 1)));
    } else if (type == "close_shop") {
      game_.playerCloseShop(playerId_);
    } else if (type == "logout") {
      game_.leaveGame(playerId_);
      playerId_ = 0;
      sendCharacters();
    }
  }

  void handleAccount(const std::string& type, const json::object& m) {
    if (type == "register") {
      std::string name = jstr(m, "account"), password = jstr(m, "password");
      static const std::regex accountRe("^[A-Za-z0-9]{3,32}$");
      if (!std::regex_match(name, accountRe))
        return sendError("A conta deve ter de 3 a 32 letras ou números.");
      if (password.size() < 6 || password.size() > 64)
        return sendError("A senha deve ter de 6 a 64 caracteres.");
      if (db_.findAccount(name)) return sendError("Essa conta já existe.");
      std::string salt = generateSalt();
      auto id = db_.createAccount(name, hashPassword(password, salt), salt);
      if (!id) return sendError("Não foi possível criar a conta.");
      accountId_ = *id;
      accountName_ = name;
      LOG("Conta criada: " << name);
      sendCharacters();
    } else if (type == "login") {
      auto account = db_.findAccount(jstr(m, "account"));
      if (!account || !safeEquals(hashPassword(jstr(m, "password"), account->salt), account->passwordHash)) {
        if (++failedLogins_ >= 5) disconnect();
        return sendError("Conta ou senha incorreta.");
      }
      accountId_ = account->id;
      accountName_ = account->name;
      sendCharacters();
    } else if (!accountId_) {
      sendError("Faça login primeiro.");
    } else if (type == "create_char") {
      createCharacter(jstr(m, "name"), static_cast<int>(jint(m, "vocation", -1)));
    } else if (type == "enter") {
      enterGame(jstr(m, "name"));
    } else if (type == "logout_account") {
      accountId_ = 0;
      accountName_.clear();
      send(json::serialize(json::object{{"t", "logged_out"}}));
    }
  }

  void createCharacter(const std::string& name, int vocation) {
    static const std::regex nameRe("^[A-Za-z]+( [A-Za-z]+){0,2}$");
    if (name.size() < 3 || name.size() > 20 || !std::regex_match(name, nameRe))
      return sendError("Nome inválido: use de 3 a 20 letras (até 3 palavras).");
    if (vocation < 0 || vocation >= static_cast<int>(game_.vocations().size()))
      return sendError("Escolha uma vocação.");
    if (db_.playersByAccount(accountId_).size() >= 10) return sendError("Limite de 10 personagens por conta.");
    if (db_.playerByName(name)) return sendError("Já existe um personagem com esse nome.");

    // Primeira letra de cada palavra em maiúscula.
    std::string fixed = name;
    for (size_t i = 0; i < fixed.size(); ++i)
      fixed[i] = (i == 0 || fixed[i - 1] == ' ') ? std::toupper(fixed[i]) : std::tolower(fixed[i]);

    auto row = game_.newCharacter(accountId_, fixed, vocation);
    if (!db_.createPlayer(row)) return sendError("Não foi possível criar o personagem.");
    db_.saveItems(row.id, game_.startItemRows(vocation));
    LOG("Personagem criado: " << fixed << " (conta " << accountName_ << ")");
    sendCharacters();
  }

  void enterGame(const std::string& name) {
    auto row = db_.playerByName(name);
    if (!row || row->accountId != accountId_) return sendError("Personagem não encontrado.");
    if (game_.isOnline(row->name)) return sendError("Esse personagem já está online.");
    std::string error;
    Player* p = game_.enterGame(shared_from_this(), *row, error);
    if (!p) return sendError(error);
    playerId_ = p->id;
  }

  void sendCharacters() {
    json::array list;
    for (auto& row : db_.playersByAccount(accountId_)) {
      list.push_back(json::object{{"name", row.name},
                                  {"level", row.level},
                                  {"vocation", game_.vocations().at(row.vocation).name}});
    }
    json::array vocs;
    for (auto& v : game_.vocations()) vocs.push_back(json::object{{"name", v.name}, {"color", v.color}});
    send(json::serialize(json::object{
        {"t", "chars"}, {"account", accountName_}, {"list", std::move(list)}, {"vocations", std::move(vocs)}}));
  }

  void sendError(const std::string& msg) { send(json::serialize(json::object{{"t", "error"}, {"msg", msg}})); }

  websocket::stream<beast::tcp_stream> ws_;
  http::request<http::string_body> req_;
  beast::flat_buffer buffer_;
  std::deque<std::string> queue_;
  Game& game_;
  Database& db_;
  bool closed_ = false;
  int64_t accountId_ = 0;
  std::string accountName_;
  CreatureId playerId_ = 0;
  int failedLogins_ = 0;
  int64_t rateWindow_ = 0;
  int rateCount_ = 0;
};

// ---------------------------------------------------------------------------
// Sessão HTTP: serve os arquivos do cliente e promove para WebSocket.
// ---------------------------------------------------------------------------
class HttpSession : public std::enable_shared_from_this<HttpSession> {
 public:
  HttpSession(tcp::socket&& socket, const std::string& clientDir, Game& game, Database& db)
      : stream_(std::move(socket)), clientDir_(clientDir), game_(game), db_(db) {}

  void run() { read(); }

 private:
  void read() {
    req_ = {};
    stream_.expires_after(std::chrono::seconds(30));
    http::async_read(stream_, buffer_, req_, [self = shared_from_this()](beast::error_code ec, size_t) {
      self->onRead(ec);
    });
  }

  void onRead(beast::error_code ec) {
    if (ec == http::error::end_of_stream) {
      stream_.socket().shutdown(tcp::socket::shutdown_send, ec);
      return;
    }
    if (ec) return;
    if (websocket::is_upgrade(req_)) {
      stream_.expires_never();
      std::make_shared<WsSession>(stream_.release_socket(), game_, db_)->run(std::move(req_));
      return;
    }
    http::message_generator msg = handleRequest();
    bool keepAlive = msg.keep_alive();
    beast::async_write(stream_, std::move(msg),
                       [self = shared_from_this(), keepAlive](beast::error_code ec, size_t) {
                         if (ec) return;
                         if (!keepAlive) {
                           self->stream_.socket().shutdown(tcp::socket::shutdown_send, ec);
                           return;
                         }
                         self->read();
                       });
  }

  http::message_generator textResponse(http::status status, const std::string& body) {
    http::response<http::string_body> res{status, req_.version()};
    res.set(http::field::content_type, "text/plain; charset=utf-8");
    res.keep_alive(req_.keep_alive());
    res.body() = body;
    res.prepare_payload();
    return http::message_generator(std::move(res));
  }

  http::message_generator handleRequest() {
    if (req_.method() != http::verb::get && req_.method() != http::verb::head)
      return textResponse(http::status::bad_request, "Método não suportado");

    std::string target(req_.target());
    if (auto q = target.find('?'); q != std::string::npos) target.resize(q);
    if (target.empty() || target[0] != '/' || target.find("..") != std::string::npos ||
        target.find('\\') != std::string::npos)
      return textResponse(http::status::bad_request, "Caminho inválido");
    if (target.back() == '/') target += "index.html";

    std::string path = clientDir_ + target;
    beast::error_code ec;
    http::file_body::value_type body;
    body.open(path.c_str(), beast::file_mode::scan, ec);
    if (ec) return textResponse(http::status::not_found, "Não encontrado");
    auto size = body.size();

    if (req_.method() == http::verb::head) {
      http::response<http::empty_body> res{http::status::ok, req_.version()};
      res.set(http::field::content_type, mimeType(path));
      res.content_length(size);
      res.keep_alive(req_.keep_alive());
      return http::message_generator(std::move(res));
    }
    http::response<http::file_body> res{std::piecewise_construct, std::make_tuple(std::move(body)),
                                        std::make_tuple(http::status::ok, req_.version())};
    res.set(http::field::content_type, mimeType(path));
    res.set(http::field::cache_control, "no-cache");
    res.content_length(size);
    res.keep_alive(req_.keep_alive());
    return http::message_generator(std::move(res));
  }

  beast::tcp_stream stream_;
  beast::flat_buffer buffer_;
  http::request<http::string_body> req_;
  const std::string& clientDir_;
  Game& game_;
  Database& db_;
};

}  // namespace

Server::Server(net::io_context& io, unsigned short port, std::string clientDir, Game& game, Database& db)
    : io_(io), acceptor_(io), clientDir_(std::move(clientDir)), game_(game), db_(db) {
  tcp::endpoint endpoint(tcp::v4(), port);
  acceptor_.open(endpoint.protocol());
  acceptor_.set_option(net::socket_base::reuse_address(true));
  acceptor_.bind(endpoint);
  acceptor_.listen(net::socket_base::max_listen_connections);
}

void Server::start() { accept(); }

void Server::accept() {
  acceptor_.async_accept(net::make_strand(io_), [this](beast::error_code ec, tcp::socket socket) {
    if (!ec) std::make_shared<HttpSession>(std::move(socket), clientDir_, game_, db_)->run();
    accept();
  });
}
