#pragma once

#include "record.hpp"

#include <cstdint>
#include <filesystem>
#include <random>

namespace sudo_game {

class MatchStorage {
public:
  explicit MatchStorage(std::filesystem::path path);
  ~MatchStorage();
  MatchStorage(const MatchStorage &) = delete;
  MatchStorage &operator=(const MatchStorage &) = delete;

  MatchSession load_or_create(std::uint32_t seed,
                              MatchConfiguration configuration) const;
  void save(const MatchRecord &record) const;
  std::array<std::string, 2> seat_codes() const;

private:
  std::filesystem::path path_;
  std::intptr_t lock_ = -1;
};

}  // namespace sudo_game
