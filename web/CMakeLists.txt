cmake_minimum_required(VERSION 3.23)
project(SudoWeb LANGUAGES CXX)

if(NOT EMSCRIPTEN)
  message(FATAL_ERROR "Configure the web build with emcmake.")
endif()

add_subdirectory(../game game-core EXCLUDE_FROM_ALL)

set(site_dir "${CMAKE_CURRENT_SOURCE_DIR}/dist")
find_program(NPM_EXECUTABLE npm REQUIRED)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/../design/game/MAPS.md"
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/board-positions.mts")
execute_process(COMMAND "${NPM_EXECUTABLE}" exec --no -- tsx engine/board-positions.mts
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  OUTPUT_VARIABLE board_positions COMMAND_ERROR_IS_FATAL ANY)
file(CONFIGURE OUTPUT "${site_dir}/positions.mjs" CONTENT "export const landscapes = @board_positions@;\n" @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/../design/game/DECKS.md"
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/card-text.mts")
execute_process(COMMAND "${NPM_EXECUTABLE}" exec --no -- tsx engine/card-text.mts
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  OUTPUT_VARIABLE card_text COMMAND_ERROR_IS_FATAL ANY)
file(CONFIGURE OUTPUT "${site_dir}/cards.mjs" CONTENT "export const catalog = @card_text@;\n" @ONLY)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/../design/game/LAW.md"
  "${CMAKE_CURRENT_SOURCE_DIR}/engine/worm-profile-text.mts")
execute_process(COMMAND "${NPM_EXECUTABLE}" exec --no -- tsx engine/worm-profile-text.mts
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  OUTPUT_VARIABLE worm_profile_text COMMAND_ERROR_IS_FATAL ANY)
file(CONFIGURE OUTPUT "${site_dir}/worm-profiles.mjs" CONTENT "export const profileAbilities = @worm_profile_text@;\n" @ONLY)
foreach(asset IN ITEMS index.html entry.mjs preview.html browser.mjs game.mjs match.mjs match-assets.mjs game.css ui.mjs board.mjs rules.mjs descriptions.mjs turn.mjs routes.mjs cues.mjs results.mjs
    action-names.mjs worms.mjs account.mjs api.mjs site.css assets/colors.css assets/phrases.mjs assets/icons.mjs assets/sound.mjs assets/campus-in-play.webp)
  configure_file("site/${asset}" "${site_dir}/${asset}" COPYONLY)
endforeach()

# SVGs loaded as standalone images need their palette baked in at build time.
set(color_file "${CMAKE_CURRENT_SOURCE_DIR}/site/assets/colors.css")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${color_file}")
file(STRINGS "${color_file}" color_lines REGEX "^  --")
foreach(token IN ITEMS desk-text desk-panel brand-outline desk-accent desk-background)
  string(REGEX MATCH "--${token}: (#[0-9a-fA-F]+)" color_match "${color_lines}")
  if(NOT color_match)
    message(FATAL_ERROR "Missing ${token} in ${color_file}")
  endif()
  string(REPLACE "-" "_" variable "${token}")
  set("${variable}" "${CMAKE_MATCH_1}")
endforeach()
foreach(icon IN ITEMS bell sudo sudo-wordmark)
  configure_file("site/assets/icons/ui/${icon}.svg.in"
    "${site_dir}/assets/icons/ui/${icon}.svg" @ONLY)
endforeach()

file(GLOB_RECURSE icon_assets CONFIGURE_DEPENDS
  RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}/site" "site/assets/icons/*.svg")
foreach(asset IN LISTS icon_assets)
  configure_file("site/${asset}" "${site_dir}/${asset}" COPYONLY)
endforeach()

add_executable(sudo_web_core engine/preview.cpp engine/match.cpp
  ../game/src/terminal/cli.cpp ../game/src/terminal/commands.cpp)
target_link_libraries(sudo_web_core PRIVATE sudo_game_core)
target_compile_options(sudo_web_core PRIVATE -fexceptions)
target_compile_options(sudo_game_core PRIVATE -fexceptions)
# Cloudflare supplies the precompiled module through instantiateWasm.
# The browser glue can fetch the same binary when loaded as a static asset.
target_link_options(sudo_web_core PRIVATE
  --no-entry
  -fexceptions
  "-sMODULARIZE"
  "-sEXPORT_ES6"
  "-sENVIRONMENT=web"
  "-sEXPORTED_RUNTIME_METHODS=UTF8ToString"
  "-sEXPORTED_FUNCTIONS=_malloc,_free"
  "-sALLOW_MEMORY_GROWTH"
  "-sFILESYSTEM=0"
)
set_target_properties(sudo_web_core PROPERTIES
  OUTPUT_NAME sudo_core
  SUFFIX ".mjs"
  RUNTIME_OUTPUT_DIRECTORY "${site_dir}/engine"
)

file(GLOB_RECURSE site_typescript CONFIGURE_DEPENDS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" "site/*.mts")
set(site_modules "")
foreach(source IN LISTS site_typescript)
  if(NOT source MATCHES "\\.d\\.mts$")
    string(REGEX REPLACE "^site/(.*)\\.mts$" "\\1.mjs" module "${source}")
    list(APPEND site_modules "${site_dir}/${module}")
  endif()
endforeach()
add_custom_command(
  OUTPUT ${site_modules}
  COMMAND "${NPM_EXECUTABLE}" exec --no -- tsc -p tsconfig.site.json
    --outDir "${CMAKE_CURRENT_BINARY_DIR}/site-js"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory
    "${CMAKE_CURRENT_BINARY_DIR}/site-js/site" "${site_dir}"
  DEPENDS ${site_typescript} engine/bridge.mts tsconfig.site.json package-lock.json
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
  VERBATIM
)
add_custom_target(sudo_site_modules ALL DEPENDS ${site_modules})

set(client_source "${CMAKE_CURRENT_SOURCE_DIR}/client")
set(match_pane "${site_dir}/react/match-pane.mjs")
set(room_data "${site_dir}/react/room-data.mjs")
set(site_routes "${site_dir}/react/site-routes.mjs")
add_custom_command(
  OUTPUT "${match_pane}" "${room_data}" "${site_routes}"
  COMMAND "${NPM_EXECUTABLE}" --prefix "${client_source}" run build
    -- --outDir "${CMAKE_CURRENT_BINARY_DIR}/react"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${site_dir}/react"
  COMMAND "${CMAKE_COMMAND}" -E copy_directory
    "${CMAKE_CURRENT_BINARY_DIR}/react" "${site_dir}/react"
  DEPENDS client/match-pane.tsx client/components.tsx client/view.ts client/module-market.tsx
    client/factions.tsx client/expansion-panels.tsx client/worm-panel.tsx
    client/protocol.ts client/room-data.ts client/room-events.ts client/match-state.ts
    client/match-header.tsx client/match-views.tsx client/board.tsx client/action-rail.tsx
    client/site-routes.tsx client/lobby.tsx client/account-ui.tsx
    client/vite.config.mjs client/tsconfig.json
    client/package.json client/package-lock.json
  VERBATIM
)
add_custom_target(sudo_react_client ALL DEPENDS "${match_pane}" "${room_data}" "${site_routes}")

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  activity/package-lock.json activity/sdk.mjs)
file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/activity/package-lock.json" activity_lock_hash)
file(SHA256 "${CMAKE_CURRENT_SOURCE_DIR}/activity/sdk.mjs" activity_source_hash)
string(SHA256 activity_hash "${activity_lock_hash}${activity_source_hash}")
string(SUBSTRING "${activity_hash}" 0 12 activity_version)
set(activity_sdk "discord-sdk-${activity_version}.mjs")
configure_file(site/activity.mjs.in "${site_dir}/activity.mjs" @ONLY)
add_custom_command(
  OUTPUT "${site_dir}/${activity_sdk}"
  COMMAND "${NPM_EXECUTABLE}" --prefix "${CMAKE_CURRENT_SOURCE_DIR}/activity"
    run build -- --outfile=${site_dir}/${activity_sdk}
  DEPENDS activity/sdk.mjs activity/package.json activity/package-lock.json
  VERBATIM
)
add_custom_target(sudo_discord_sdk ALL DEPENDS "${site_dir}/${activity_sdk}")
