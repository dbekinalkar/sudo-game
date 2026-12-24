#include "network.hpp"

#include "cli.hpp"
#include "tui.hpp"

#include <asio.hpp>

#include <charconv>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace sudo_game {
namespace {

using asio::ip::tcp;
constexpr std::size_t request_limit = 256;
constexpr std::size_t response_limit = 4 * 1024 * 1024;

tcp::endpoint local_endpoint(std::uint16_t port) {
  return {asio::ip::address_v4::loopback(), port};
}

class PlayerConnection : public std::enable_shared_from_this<PlayerConnection> {
public:
  PlayerConnection(tcp::socket socket, MatchSession &match, Seat seat)
      : socket_(std::move(socket)), match_(match), seat_(seat) {
  }

  void start() {
    send(handle_request(match_, seat_, match_.revision(), seat_ == Seat::one,
                        "view"));
  }

private:
  void send(std::string body) {
    if (body.size() > response_limit) {
      body = "Response exceeds the CLI protocol limit.\n";
    }
    reply_ = std::to_string(match_.revision()) + ' ' +
             std::to_string(body.size()) + '\n' + body;
    asio::async_write(socket_, asio::buffer(reply_),
                      [self = shared_from_this()](const asio::error_code &error,
                                                  std::size_t) {
                        if (!error) {
                          self->read();
                        }
                      });
  }

  void read() {
    asio::async_read_until(socket_, input_, '\n',
                           [self = shared_from_this()](
                               const asio::error_code &error, std::size_t) {
                             if (!error) {
                               self->process();
                             }
                           });
  }

  void process() {
    std::istream stream(&input_);
    std::string line;
    std::getline(stream, line);
    const auto split = line.find(' ');
    if (split == std::string::npos) {
      send("Expected a revision and a command.\n");
      return;
    }
    Revision expected{};
    const auto *separator = line.data() + split;
    const auto [end, error] = std::from_chars(line.data(), separator, expected);
    if (error != std::errc{} || end != separator) {
      send("Invalid revision.\n");
      return;
    }
    send(handle_request(match_, seat_, expected, seat_ == Seat::one,
                        std::string_view(line).substr(split + 1)));
  }

  tcp::socket socket_;
  MatchSession &match_;
  Seat seat_;
  asio::streambuf input_{request_limit};
  std::string reply_;
};

class Server {
public:
  Server(asio::io_context &io, std::uint16_t port, std::uint32_t seed,
         MatchMode mode, MapKind map, OutageLayout outage)
      : acceptor_(io, local_endpoint(port)), match_(seed, mode, map, outage) {
    std::cout << "Listening on " << acceptor_.local_endpoint() << '\n'
              << std::flush;
    accept();
  }

private:
  void accept() {
    acceptor_.async_accept(
        [this](const asio::error_code &error, tcp::socket socket) {
          if (error) {
            throw asio::system_error(error);
          }
          if (seats_claimed_ < 2) {
            const auto seat = seats_claimed_++ == 0 ? Seat::one : Seat::two;
            std::make_shared<PlayerConnection>(std::move(socket), match_, seat)
                ->start();
          }
          accept();
        });
  }

  tcp::acceptor acceptor_;
  MatchSession match_;
  int seats_claimed_ = 0;
};

std::string read_response(tcp::socket &socket, asio::streambuf &input,
                          Revision &revision) {
  asio::read_until(socket, input, '\n');
  std::istream stream(&input);
  std::string header;
  std::getline(stream, header);
  std::istringstream fields(header);
  std::size_t size{};
  std::string extra;
  if (!(fields >> revision >> size) || fields >> extra ||
      size > response_limit) {
    throw std::runtime_error("Invalid server response.");
  }
  if (input.size() < size) {
    asio::read(socket, input, asio::transfer_exactly(size - input.size()));
  }
  std::string body(size, '\0');
  stream.read(body.data(), static_cast<std::streamsize>(size));
  return body;
}

}  // namespace

void run_server(std::uint16_t port, std::uint32_t seed, MatchMode mode,
                MapKind map, OutageLayout outage) {
  asio::io_context io;
  Server server(io, port, seed, mode, map, outage);
  io.run();
}

void run_client(std::uint16_t port, bool terminal) {
  asio::io_context io;
  tcp::socket socket(io);
  socket.connect(local_endpoint(port));
  asio::streambuf input(response_limit + request_limit);
  Revision revision{};
  const auto initial = read_response(socket, input, revision);
  const auto request = [&](std::string_view command) -> std::string {
    const auto line =
        std::to_string(revision) + ' ' + std::string(command) + '\n';
    if (line.size() > request_limit)
      return "Command is too long.\n";
    asio::write(socket, asio::buffer(line));
    return read_response(socket, input, revision);
  };
  if (terminal) {
    run_terminal(request, false);
    return;
  }
  std::cout << initial;
  std::cout << cli_help();
  std::string command;
  while (std::cout << "> " && std::getline(std::cin, command) &&
         command != "quit") {
    std::cout << request(command);
  }
}

}  // namespace sudo_game
