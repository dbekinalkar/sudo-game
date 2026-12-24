#include "cli.hpp"
#include "game.hpp"

#ifdef SUDO_GAME_TERMINAL
#include "tui.hpp"
#endif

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
  std::cout << "Usage (optional --deck and --advanced; --map "
               "campus|backbone|switchboard|firewall|partition|outage):\n"
            << "  sudo_game [local [SEED]]\n"
            << "  sudo_game standard [SEED]\n";
  std::cout << "  sudo_game gnu [SEED]\n"
            << "  sudo_game worm [SEED]\n"
            << "  sudo_game virus [SEED]\n";
#ifdef SUDO_GAME_TERMINAL
  std::cout << "  sudo_game tui [SEED]\n"
            << "  sudo_game tui-gnu [SEED]\n"
            << "  sudo_game tui-worm [SEED]\n"
            << "  sudo_game tui-virus [SEED]\n";
#endif
#ifdef SUDO_GAME_NETWORK
  std::cout << "  sudo_game serve PORT [SEED]\n"
            << "  sudo_game serve-standard PORT [SEED]\n"
            << "  sudo_game serve-gnu PORT [SEED]\n"
            << "  sudo_game serve-worm PORT [SEED]\n"
            << "  sudo_game serve-virus PORT [SEED]\n"
            << "  sudo_game connect PORT\n"
            << "  sudo_game connect-tui PORT\n";
#endif
}

}  // namespace

int main(int argc, char **argv) {
  try {
    auto map = sudo_game::MapKind::campus;
    sudo_game::OutageLayout outage{};
    bool advanced = false;
    auto deck = sudo_game::DeckKind::base;
    while (argc > 1) {
      const std::string_view option = argv[1];
      if (option == "--map") {
        if (argc < 3)
          throw std::invalid_argument(
              "Choose a supported map. Enter --help for names.");
        const auto selected = sudo_game::parse_map_kind(argv[2]);
        if (!selected)
          throw std::invalid_argument(
              "Choose a supported map. Enter --help for names.");
        map = *selected;
        argv += 2;
        argc -= 2;
      } else if (option == "--deck") {
        const auto selected =
            argc >= 3 ? sudo_game::parse_deck_kind(argv[2]) : std::nullopt;
        if (!selected)
          throw std::invalid_argument(
              "Choose --deck base|extensions|automation.");
        deck = *selected;
        argv += 2;
        argc -= 2;
      } else if (option == "--advanced") {
        advanced = true;
        ++argv;
        --argc;
      } else if (option == "--outage") {
        if (argc < 5)
          throw std::invalid_argument(
              "Usage: --outage BROWN DARK_GREEN LIGHT_GREEN");
        outage = {parse_number<int>(argv[2]), parse_number<int>(argv[3]),
                  parse_number<int>(argv[4])};
        if (!outage.valid())
          throw std::invalid_argument(
              "Choose Outage overlay sites 10|11 6|8 12|13.");
        argv += 4;
        argc -= 4;
      } else {
        break;
      }
    }
    const std::string_view mode = argc > 1 ? argv[1] : "local";
    if (mode == "--help") {
      usage();
      return 0;
    }
    auto scenario = advanced ? sudo_game::MatchMode::standard
                             : sudo_game::MatchMode::prototype;
    if (mode == "standard" || mode == "serve-standard" || mode == "tui")
      scenario = sudo_game::MatchMode::standard;
    else if (mode == "gnu" || mode == "serve-gnu" || mode == "tui-gnu")
      scenario = sudo_game::MatchMode::microsoft_gnu;
    else if (mode == "worm" || mode == "serve-worm" || mode == "tui-worm")
      scenario = sudo_game::MatchMode::microsoft_worm;
    else if (mode == "virus" || mode == "serve-virus" || mode == "tui-virus")
      scenario = sudo_game::MatchMode::microsoft_virus;
    const sudo_game::MatchConfiguration configuration{scenario, map, outage,
                                                      advanced, deck};
#ifdef SUDO_GAME_TERMINAL
    if ((mode == "tui" || mode == "tui-gnu" || mode == "tui-worm" ||
         mode == "tui-virus") &&
        argc <= 3) {
      sudo_game::run_local_terminal(argc == 3
                                        ? parse_number<std::uint32_t>(argv[2])
                                        : std::random_device{}(),
                                    configuration);
      return 0;
    }
#endif
    if ((mode == "local" || mode == "standard" || mode == "gnu" ||
         mode == "worm" || mode == "virus") &&
        argc <= 3) {
      std::cout << sudo_game::title() << ' ' << sudo_game::map_name(map)
                << (scenario != sudo_game::MatchMode::prototype
                        ? (advanced ? " Advanced Setup\n" : " Standard Setup\n")
                        : " prototype\n");
      sudo_game::run_local(argc == 3 ? parse_number<std::uint32_t>(argv[2])
                                     : std::random_device{}(),
                           configuration);
      return 0;
    }
#ifdef SUDO_GAME_NETWORK
    if ((mode == "serve" || mode == "serve-standard" || mode == "serve-gnu" ||
         mode == "serve-worm" || mode == "serve-virus") &&
        (argc == 3 || argc == 4)) {
      sudo_game::run_server(parse_number<std::uint16_t>(argv[2]),
                            argc == 4 ? parse_number<std::uint32_t>(argv[3])
                                      : std::random_device{}(),
                            configuration);
      return 0;
    }
    if ((mode == "connect" || mode == "connect-tui") && argc == 3) {
      sudo_game::run_client(parse_number<std::uint16_t>(argv[2]),
                            mode == "connect-tui");
      return 0;
    }
#else
    if (mode == "serve" || mode == "serve-standard" || mode == "serve-gnu" ||
        mode == "serve-worm" || mode == "serve-virus" || mode == "connect" ||
        mode == "connect-tui") {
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
