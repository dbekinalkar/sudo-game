cmake_minimum_required(VERSION 3.23)
project(SudoWeb LANGUAGES CXX)

if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "Configure the web build with emcmake.")
endif()

add_subdirectory(../game game-core EXCLUDE_FROM_ALL)

set(site_dir "${CMAKE_CURRENT_SOURCE_DIR}/dist")
foreach(asset IN ITEMS index.html browser.mjs preview.mjs)
  configure_file("site/${asset}" "${site_dir}/${asset}" COPYONLY)
endforeach()

add_executable(sudo_web_core engine/preview.cpp)
target_link_libraries(sudo_web_core PRIVATE sudo_game_core)
# Cloudflare supplies the precompiled module through instantiateWasm.
# The browser glue can fetch the same binary when loaded as a static asset.
target_link_options(sudo_web_core PRIVATE
  --no-entry
  "-sMODULARIZE"
  "-sEXPORT_ES6"
  "-sENVIRONMENT=web"
  "-sEXPORTED_RUNTIME_METHODS=UTF8ToString"
  "-sALLOW_MEMORY_GROWTH"
  "-sFILESYSTEM=0"
)
set_target_properties(sudo_web_core PROPERTIES
  OUTPUT_NAME sudo_core
  SUFFIX ".mjs"
  RUNTIME_OUTPUT_DIRECTORY "${site_dir}/engine"
)
