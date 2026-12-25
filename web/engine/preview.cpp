#include "match/match.hpp"

#include <emscripten/emscripten.h>
#include <sstream>
#include <string>
#include <utility>

extern "C" {

// This fixture is public and never reads a saved or hosted match.
EMSCRIPTEN_KEEPALIVE const char *sudo_preview() {
  using namespace sudo_game;
  const MatchSession match(
      42, MatchConfiguration{.mode = MatchMode::standard,
                             .factions =
                                 FactionRoster{Faction::microsoft, Faction::ibm,
                                               Faction::gnu, Faction::virus}});
  const auto view = match.view_for(Seat::one);
  std::ostringstream json;
  json << "{\"players\":" << match.player_count()
       << ",\"firstSeat\":" << seat_index(view.active) + 1
       << ",\"deckRemaining\":" << view.deck_size << ",\"handSizes\":[";
  for (std::size_t index = 0; index < match.player_count(); ++index) {
    if (index != 0)
      json << ',';
    json << view.hand_sizes[index];
  }
  json << "]}";
  static std::string result;
  result = std::move(json).str();
  return result.c_str();
}
}
