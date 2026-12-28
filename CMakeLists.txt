cmake_minimum_required(VERSION 3.15)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    # Disable MSVC permissive mode to enforce stricter C++ standard conformance.
    # This helps catch non-standard C++ code on Windows that would otherwise fail to compile on Linux.
    add_compile_options(/permissive-)
endif()

project(OpenEAW CXX)

# External libraries
find_package(cxxopts REQUIRED)

add_executable(${PROJECT_NAME}
    src/dialogs/game_options_dialog.cpp
    src/dialogs/main_menu_dialog.cpp
    src/dialogs/single_player_menu_dialog.cpp
    src/dialogs/skirmish_staging_dialog.cpp
    src/game_modes/game_mode.cpp
    src/game_modes/main_menu_mode.cpp
    src/game_modes/tactical_game_mode.cpp
    src/main.cpp
    src/version.cpp
)

set_property(
  SOURCE src/version.cpp
  APPEND
  PROPERTY COMPILE_DEFINITIONS
  OPENEAW_VERSION_MAJOR=${OPENEAW_VERSION_MAJOR}
  OPENEAW_VERSION_MINOR=${OPENEAW_VERSION_MINOR}
  OPENEAW_VERSION_PATCH=${OPENEAW_VERSION_PATCH}
  OPENEAW_VERSION_STRING="${OPENEAW_VERSION_MAJOR}.${OPENEAW_VERSION_MINOR}.${OPENEAW_VERSION_PATCH}"
  OPENEAW_VERSION_COMMIT="${OPENEAW_VERSION_COMMIT}"
  OPENEAW_VERSION_CLEAN=${OPENEAW_VERSION_CLEAN}
)

target_include_directories(${PROJECT_NAME}
  PRIVATE
    src
)

target_link_libraries(${PROJECT_NAME}
    cxxopts::cxxopts
    openglyph::openglyph
    khepri::khepri
)

install(
    TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION .
)

add_subdirectory(khepri)
add_subdirectory(openglyph)

enable_testing()
add_subdirectory(tools)
