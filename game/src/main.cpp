#include "game.hpp"
#include "terminal/cli.hpp"

#ifdef SUDO_GAME_TERMINAL
#include "persistence/storage.hpp"
#include "terminal/tui.hpp"
#endif

#ifdef SUDO_GAME_NETWORK
#include "network/network.hpp"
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
  std::cout
      << "Usage (optional --record PATH, --deck, --worm-pack, --advanced, "
         "--landmarks, --relocate-landmark and --map "
         "campus|backbone|switchboard|firewall|partition|outage):\n"
      << "  sudo_game [local [SEED]]\n"
      << "  sudo_game standard [SEED]\n";
  std::cout << "  sudo_game gnu [SEED]\n"
            << "  sudo_game worm [SEED]\n"
            << "  sudo_game virus [SEED]\n";
#ifdef SUDO_GAME_TERMINAL
  std::cout << "  sudo_game setup [SEED]\n"
            << "  sudo_game tui [SEED]\n"
            << "  sudo_game tui-gnu [SEED]\n"
            << "  sudo_game tui-worm [SEED]\n"
            << "  sudo_game tui-virus [SEED]\n";
#endif
#ifdef SUDO_GAME_NETWORK
  std::cout << "  sudo_game serve-setup PORT [SEED]\n"
            << "  sudo_game serve PORT [SEED]\n"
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
    std::size_t landmarks = 0;
    bool relocate_preplaced_landmark = false;
    auto deck = sudo_game::DeckKind::base;
    auto worm_pack = sudo_game::WormPack::base;
    std::string_view record_path;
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
      } else if (option == "--record") {
        if (argc < 3)
          throw std::invalid_argument("Usage: --record PATH");
        record_path = argv[2];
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
      } else if (option == "--worm-pack") {
        const auto selected =
            argc >= 3 ? sudo_game::parse_worm_pack(argv[2]) : std::nullopt;
        if (!selected)
          throw std::invalid_argument(
              "Choose --worm-pack base|att|worm|frontiers|all.");
        worm_pack = *selected;
        argv += 2;
        argc -= 2;
      } else if (option == "--landmarks") {
        if (argc < 3)
          throw std::invalid_argument("Usage: --landmarks 1|2");
        landmarks = parse_number<std::size_t>(argv[2]);
        if (landmarks < 1 || landmarks > 2)
          throw std::invalid_argument("Choose one or two landmarks.");
        advanced = true;
        argv += 2;
        argc -= 2;
      } else if (option == "--relocate-landmark") {
        relocate_preplaced_landmark = true;
        ++argv;
        --argc;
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
    if (mode == "standard" || mode == "serve-standard" || mode == "tui" ||
        mode == "setup" || mode == "serve-setup")
      scenario = sudo_game::MatchMode::standard;
    else if (mode == "gnu" || mode == "serve-gnu" || mode == "tui-gnu")
      scenario = sudo_game::MatchMode::microsoft_gnu;
    else if (mode == "worm" || mode == "serve-worm" || mode == "tui-worm")
      scenario = sudo_game::MatchMode::microsoft_worm;
    else if (mode == "virus" || mode == "serve-virus" || mode == "tui-virus")
      scenario = sudo_game::MatchMode::microsoft_virus;
    sudo_game::MatchConfiguration configuration{
        scenario, map,  outage,
        advanced, deck, landmarks,
        {},       {},   relocate_preplaced_landmark,
        worm_pack};
    const bool interactive_setup = mode == "setup" || mode == "serve-setup";
    const bool terminal_mode = mode == "setup" || mode == "tui" ||
                               mode == "tui-gnu" || mode == "tui-worm" ||
                               mode == "tui-virus";
    const bool local_mode = mode == "local" || mode == "standard" ||
                            mode == "gnu" || mode == "worm" ||
                            mode == "virus" || terminal_mode;
    const bool server_mode = mode == "serve-setup" || mode == "serve" ||
                             mode == "serve-standard" || mode == "serve-gnu" ||
                             mode == "serve-worm" || mode == "serve-virus";
    const bool client_mode = mode == "connect" || mode == "connect-tui";
#ifdef SUDO_GAME_NETWORK
    if (client_mode && argc == 3 && record_path.empty()) {
      sudo_game::run_client(parse_number<std::uint16_t>(argv[2]),
                            mode == "connect-tui");
      return 0;
    }
#else
    if (server_mode || client_mode)
      throw std::runtime_error("Use the native Conan build for network play.");
#endif
#ifndef SUDO_GAME_TERMINAL
    if (terminal_mode || !record_path.empty())
      throw std::runtime_error(
          "Use a native build for the TUI or match records.");
#endif
    if ((local_mode && argc <= 3) ||
        (server_mode && (argc == 3 || argc == 4))) {
      const auto seed_argument = server_mode ? 3 : 2;
      std::optional<std::uint32_t> seed;
      if (argc > seed_argument)
        seed = parse_number<std::uint32_t>(argv[seed_argument]);
      sudo_game::SaveMatch save;
#ifdef SUDO_GAME_TERMINAL
      std::optional<sudo_game::MatchStorage> storage;
      if (!record_path.empty()) {
        storage.emplace(record_path);
        save = [&](const sudo_game::MatchRecord &record) {
          storage->save(record);
        };
      }
      auto existing = storage ? storage->load() : std::nullopt;
      if (!existing && interactive_setup &&
          !sudo_game::configure_terminal_match(configuration, seed))
        return 0;
      if (!existing) {
        existing.emplace(seed ? *seed : std::random_device{}(), configuration);
        if (storage)
          storage->save(existing->record());
      }
      auto &match = *existing;
      if (terminal_mode) {
        sudo_game::run_local_terminal(match, save);
        return 0;
      }
#else
      sudo_game::MatchSession match(seed ? *seed : std::random_device{}(),
                                    configuration);
#endif
#ifdef SUDO_GAME_NETWORK
      if (server_mode) {
        const auto players = match.player_count();
        const auto codes = storage ? std::optional{storage->seat_codes(players)}
                                   : std::nullopt;
        sudo_game::run_server(parse_number<std::uint16_t>(argv[2]), match, save,
                              codes, interactive_setup);
        return 0;
      }
#endif
      const auto record = match.record();
      std::cout << sudo_game::title() << ' ' << sudo_game::map_name(record.map)
                << (record.mode == sudo_game::MatchMode::prototype
                        ? " prototype\n"
                    : record.advanced ? " Advanced Setup\n"
                                      : " Standard Setup\n");
      sudo_game::run_local(match, record.seed, save);
      return 0;
    }
    usage();
    return 1;
  } catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
