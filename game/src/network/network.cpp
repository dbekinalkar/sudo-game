#include "network.hpp"

#include "terminal/cli.hpp"
#include "terminal/tui.hpp"

#include <asio.hpp>

#include <algorithm>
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

constexpr std::string_view join_required = "Seat code required.\n";

class SeatRegistry {
public:
  SeatRegistry(std::optional<SeatCodes> codes, std::size_t count, bool waiting)
      : codes_(std::move(codes)), count_(count), waiting_(waiting) {
    if (codes_ && codes_->size() != count_)
      throw std::invalid_argument("Seat codes do not match the player count.");
  }

  bool reconnectable() const {
    return codes_.has_value();
  }

  std::optional<Seat> claim(std::string_view code) {
    std::size_t index{};
    if (codes_) {
      const auto found = std::ranges::find(*codes_, code);
      if (found == codes_->end())
        return std::nullopt;
      index = static_cast<std::size_t>(found - codes_->begin());
    } else {
      const auto occupied = std::span{occupied_}.first(count_);
      const auto free = std::ranges::find(occupied, false);
      if (free == occupied.end())
        return std::nullopt;
      index = static_cast<std::size_t>(free - occupied.begin());
    }
    if (occupied_[index])
      return std::nullopt;
    occupied_[index] = true;
    return static_cast<Seat>(index);
  }

  void release(Seat seat) {
    const auto index = seat_index(seat);
    if (waiting_)
      ready_[index] = false;
    if (waiting_ || reconnectable())
      occupied_[index] = false;
  }

  bool waiting() const {
    return waiting_;
  }

  void ready(Seat seat) {
    ready_[seat_index(seat)] = true;
    waiting_ = !std::ranges::all_of(std::span{ready_}.first(count_),
                                    [](bool value) { return value; });
  }

  std::string readiness() const {
    std::string result;
    for (std::size_t index = 0; index < count_; ++index) {
      result += "Seat " + std::to_string(index + 1) + " | " +
                (ready_[index]      ? "Ready\n"
                 : occupied_[index] ? "Connected\n"
                                    : "Open\n");
    }
    return result;
  }

private:
  std::optional<SeatCodes> codes_;
  std::size_t count_;
  SeatArray<bool> occupied_{};
  SeatArray<bool> ready_{};
  bool waiting_;
};

std::string lobby_configuration(const MatchRecord &record, std::size_t count) {
  const auto opponent = record.mode == MatchMode::microsoft_gnu     ? "GNU"
                        : record.mode == MatchMode::microsoft_virus ? "Virus"
                        : record.mode == MatchMode::microsoft_worm  ? "Worm"
                                                                    : "IBM";
  std::ostringstream out;
  out << "SUDO lobby | " << count << " players | ";
  if (record.factions) {
    for (std::size_t seat = 0; seat < count; ++seat)
      out << (seat ? " / " : "") << faction_name(*(*record.factions)[seat]);
  } else if (record.draft) {
    out << "Draft eligible";
    for (const auto faction : record.draft->eligible)
      out << ' ' << faction_name(faction);
  } else {
    out << "Microsoft vs. " << opponent;
  }
  out << '\n'
      << (record.advanced ? "Advanced" : "Standard") << " Setup | "
      << map_name(record.map) << " | " << deck_name(record.deck) << " deck | "
      << record.landmarks << " landmarks\n";
  if (record.relocate_preplaced_landmark)
    out << "Printed landmark eligible for relocation\n";
  if (record.map == MapKind::outage)
    out << "Outage overlays | " << record.outage.brown << ' '
        << record.outage.dark_green << ' ' << record.outage.light_green << '\n';
  return out.str();
}

class PlayerConnection : public std::enable_shared_from_this<PlayerConnection> {
public:
  PlayerConnection(tcp::socket socket, MatchSession &match,
                   std::shared_ptr<SeatRegistry> seats, const SaveMatch &save,
                   const std::string &configuration)
      : socket_(std::move(socket)), match_(match), seats_(std::move(seats)),
        save_(save), configuration_(configuration) {
  }

  ~PlayerConnection() {
    if (seat_)
      seats_->release(*seat_);
  }

  void start() {
    if (seats_->reconnectable()) {
      send(std::string(join_required));
      return;
    }
    seat_ = seats_->claim({});
    if (seat_)
      send_view();
  }

private:
  bool controls_history() const {
    return !seats_->reconnectable() && seat_ == Seat::one;
  }

  void send_view() {
    if (seats_->waiting()) {
      send(lobby_view());
      return;
    }
    send(handle_request(match_, *seat_, match_.revision(), controls_history(),
                        "view"));
  }

  std::string lobby_view() const {
    return "Seat " + std::to_string(seat_index(*seat_) + 1) + " | " +
           configuration_ + seats_->readiness() +
           "Enter ready when you want to start. Enter refreshes.\n";
  }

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
    if (!seat_) {
      seat_ = seats_->claim(line);
      if (seat_)
        send_view();
      else
        send("Seat code rejected or its seat is already connected.\n");
      return;
    }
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
    const auto command = std::string_view(line).substr(split + 1);
    if (seats_->waiting()) {
      if (command == "ready") {
        seats_->ready(*seat_);
        if (!seats_->waiting()) {
          send(std::string(match_.player_count() == 2
                               ? "Both seats are ready.\n"
                               : "All seats are ready.\n") +
               handle_request(match_, *seat_, match_.revision(),
                              controls_history(), "view"));
          return;
        }
      }
      send(lobby_view());
      return;
    }
    send(handle_request(match_, *seat_, expected, controls_history(), command,
                        save_));
  }

  tcp::socket socket_;
  MatchSession &match_;
  std::shared_ptr<SeatRegistry> seats_;
  std::optional<Seat> seat_;
  const SaveMatch &save_;
  const std::string &configuration_;
  asio::streambuf input_{request_limit};
  std::string reply_;
};

class Server {
public:
  Server(asio::io_context &io, std::uint16_t port, MatchSession &match,
         const SaveMatch &save, const std::optional<SeatCodes> &codes,
         const MatchRecord *lobby)
      : acceptor_(io, local_endpoint(port)), match_(match), save_(save),
        configuration_(lobby ? lobby_configuration(*lobby, match.player_count())
                             : std::string{}),
        seats_(std::make_shared<SeatRegistry>(codes, match.player_count(),
                                              lobby != nullptr)) {
    std::cout << "Listening on " << acceptor_.local_endpoint() << '\n';
    if (codes) {
      for (std::size_t i = 0; i < codes->size(); ++i)
        std::cout << "Seat " << i + 1 << " code: " << (*codes)[i] << '\n';
    }
    std::cout << std::flush;
    accept();
  }

private:
  void accept() {
    acceptor_.async_accept(
        [this](const asio::error_code &error, tcp::socket socket) {
          if (error) {
            throw asio::system_error(error);
          }
          std::make_shared<PlayerConnection>(std::move(socket), match_, seats_,
                                             save_, configuration_)
              ->start();
          accept();
        });
  }

  tcp::acceptor acceptor_;
  MatchSession &match_;
  const SaveMatch &save_;
  const std::string configuration_;
  std::shared_ptr<SeatRegistry> seats_;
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

void run_server(std::uint16_t port, MatchSession &match, const SaveMatch &save,
                const std::optional<SeatCodes> &codes, bool lobby) {
  asio::io_context io;
  const auto record = lobby ? std::optional{match.record()} : std::nullopt;
  Server server(io, port, match, save, codes,
                record && record->commands.empty() ? &*record : nullptr);
  io.run();
}

void run_client(std::uint16_t port, bool terminal) {
  asio::io_context io;
  tcp::socket socket(io);
  socket.connect(local_endpoint(port));
  asio::streambuf input(response_limit + request_limit);
  Revision revision{};
  auto initial = read_response(socket, input, revision);
  if (initial == join_required) {
    std::string code;
    std::cout << "Seat code: " << std::flush;
    if (!std::getline(std::cin, code) || code == "quit")
      return;
    if (code.size() != 32)
      throw std::invalid_argument("Expected a 32-character seat code.");
    code += '\n';
    asio::write(socket, asio::buffer(code));
    initial = read_response(socket, input, revision);
    if (!initial.starts_with("Seat ") || initial.size() < 8 ||
        initial[5] < '1' || initial[5] > '0' + max_seats ||
        initial.substr(6, 2) != " |")
      throw std::runtime_error(initial);
  }
  const auto request = [&](std::string_view command) -> std::string {
    const auto line =
        std::to_string(revision) + ' ' + std::string(command) + '\n';
    if (line.size() > request_limit)
      return "Command is too long.\n";
    asio::write(socket, asio::buffer(line));
    return read_response(socket, input, revision);
  };
  if (terminal) {
    run_terminal(request);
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
