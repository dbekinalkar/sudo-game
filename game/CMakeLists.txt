cmake_minimum_required(VERSION 3.23)
project(SudoGame LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

add_library(sudo_game_core STATIC
  src/decks/cards.cpp
  src/decks/deck_effects.cpp
  src/decks/monopolies.cpp
  src/factions/advanced_setup.cpp
  src/factions/aws.cpp
    src/factions/att.cpp
    src/factions/botnet.cpp
    src/factions/swarm.cpp
    src/factions/scale.cpp
    src/factions/spacex.cpp
    src/factions/crowdstrike.cpp
    src/factions/bears.cpp
  src/factions/gnu.cpp
  src/factions/ibm.cpp
  src/factions/microsoft.cpp
  src/factions/standard_setup.cpp
  src/factions/virus.cpp
  src/factions/worm.cpp
  src/game.cpp
  src/maps/campus.cpp
  src/maps/landmarks.cpp
  src/match/battle_effects.cpp
  src/match/casualties.cpp
  src/match/match.cpp
  src/persistence/record.cpp
)
target_include_directories(sudo_game_core PUBLIC src)
target_compile_features(sudo_game_core PUBLIC cxx_std_20)

add_executable(sudo_game src/main.cpp src/terminal/cli.cpp)
target_link_libraries(sudo_game PRIVATE sudo_game_core)

if(EMSCRIPTEN)
  set_target_properties(sudo_game PROPERTIES SUFFIX ".html")
else()
  target_sources(sudo_game PRIVATE src/terminal/tui.cpp src/terminal/commands.cpp src/persistence/storage.cpp)
  target_compile_definitions(sudo_game PRIVATE SUDO_GAME_TERMINAL)
  find_package(asio CONFIG QUIET)
  if(asio_FOUND)
    target_sources(sudo_game PRIVATE src/network/network.cpp)
    target_link_libraries(sudo_game PRIVATE asio::asio)
    target_compile_definitions(sudo_game PRIVATE SUDO_GAME_NETWORK)
  endif()
endif()

include(CTest)
if(BUILD_TESTING AND NOT EMSCRIPTEN)
  find_package(Catch2 3 CONFIG QUIET)
  if(Catch2_FOUND)
    add_executable(sudo_game_tests
      tests/game_test.cpp
      tests/match_test.cpp
      tests/multiplayer_maps_test.cpp
      tests/aws_test.cpp
      tests/att_test.cpp
      tests/botnet_test.cpp
      tests/swarm_test.cpp
      tests/scale_test.cpp
      tests/spacex_test.cpp
      tests/crowdstrike_test.cpp
      tests/bears_test.cpp
      tests/worm_profiles_test.cpp
      tests/setup_test.cpp
    )
    target_link_libraries(sudo_game_tests PRIVATE sudo_game_core Catch2::Catch2WithMain)

    include(Catch)
    catch_discover_tests(sudo_game_tests)
  else()
    message(STATUS "Catch2 was not found. Use the Conan native preset to build the tests.")
  endif()
endif()
