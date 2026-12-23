#include "game.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("The game reports its title") {
  CHECK(sudo_game::title() == "SUDO");
}
