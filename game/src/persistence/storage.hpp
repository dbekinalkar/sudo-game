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

  std::optional<MatchSession> load() const;
  void save(const MatchRecord &record) const;
  std::vector<std::string> seat_codes(std::size_t players) const;

private:
  std::filesystem::path path_;
  std::intptr_t lock_ = -1;
};

}  // namespace sudo_game
