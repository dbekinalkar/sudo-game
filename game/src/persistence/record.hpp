#pragma once

#include "match/match.hpp"

#include <iosfwd>

namespace sudo_game {

bool write_match_record(std::ostream &output, MatchRecord record);
std::optional<MatchRecord> read_match_record(std::istream &input);

}  // namespace sudo_game
