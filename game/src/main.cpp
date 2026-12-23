#include "cli.hpp"
#include "game.hpp"

#ifdef SUDO_GAME_NETWORK
#include "network.hpp"
#endif

#include <charconv>
#include <iostream>
#include <stdexcept>

namespace {

template <typename Number> Number parse_number(std::string_view text) {
  Number value{};
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    throw std::invalid_argument("Expected an unsigned integer.");
  }
  return value;
}

void usage() {
  std::cout << "Usage:\n"
            << "  sudo_game [local [SEED]]\n";
#ifdef SUDO_GAME_NETWORK
  std::cout << "  sudo_game serve PORT [SEED]\n"
            << "  sudo_game connect PORT\n";
#endif
}

}  // namespace

int main(int argc, char **argv) {
  try {
    const std::string_view mode = argc > 1 ? argv[1] : "local";
    if (mode == "--help") {
      usage();
      return 0;
    }
    if (mode == "local" && argc <= 3) {
      std::cout << sudo_game::title() << " Campus prototype\n";
      sudo_game::run_local(argc == 3 ? parse_number<std::uint32_t>(argv[2])
                                     : std::random_device{}());
      return 0;
    }
#ifdef SUDO_GAME_NETWORK
    if (mode == "serve" && (argc == 3 || argc == 4)) {
      sudo_game::run_server(parse_number<std::uint16_t>(argv[2]),
                            argc == 4 ? parse_number<std::uint32_t>(argv[3])
                                      : std::random_device{}());
      return 0;
    }
    if (mode == "connect" && argc == 3) {
      sudo_game::run_client(parse_number<std::uint16_t>(argv[2]));
      return 0;
    }
#else
    if (mode == "serve" || mode == "connect") {
      throw std::runtime_error("Use the native Conan build for network play.");
    }
#endif
    usage();
    return 1;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
