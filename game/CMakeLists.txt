cmake_minimum_required(VERSION 3.23)
project(SudoGame LANGUAGES CXX)

set(CMAKE_CXX_EXTENSIONS OFF)

add_library(sudo_game_core STATIC src/game.cpp)
target_include_directories(sudo_game_core PUBLIC src)
target_compile_features(sudo_game_core PUBLIC cxx_std_20)

add_executable(sudo_game src/main.cpp)
target_link_libraries(sudo_game PRIVATE sudo_game_core)

if(EMSCRIPTEN)
  set_target_properties(sudo_game PROPERTIES SUFFIX ".html")
endif()

include(CTest)
if(BUILD_TESTING AND NOT EMSCRIPTEN)
  find_package(Catch2 3 CONFIG QUIET)
  if(Catch2_FOUND)
    add_executable(sudo_game_tests tests/game_test.cpp)
    target_link_libraries(sudo_game_tests PRIVATE sudo_game_core Catch2::Catch2WithMain)

    include(Catch)
    catch_discover_tests(sudo_game_tests)
  else()
    message(STATUS "Catch2 was not found. Use the Conan native preset to build the tests.")
  endif()
endif()
