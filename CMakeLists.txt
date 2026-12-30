cmake_minimum_required(VERSION 3.16)
project(gd_physics_sim VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(ZLIB REQUIRED)
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)

add_library(gd_sim STATIC
    src/player.cpp
    src/simulation.cpp
    src/object_table.cpp
    src/level_loader.cpp
    src/replay.cpp
    src/click_windows.cpp
)

target_include_directories(gd_sim PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(gd_sim PUBLIC ZLIB::ZLIB Threads::Threads)

target_compile_options(gd_sim PRIVATE -Wall -Wextra -Wpedantic)

add_executable(gd_sim_demo src/main.cpp)
target_link_libraries(gd_sim_demo PRIVATE gd_sim)

add_executable(gd_replay src/replay_tool.cpp)
target_link_libraries(gd_replay PRIVATE gd_sim)
target_compile_options(gd_replay PRIVATE -Wall -Wextra -Wpedantic)

add_executable(gd_click_windows src/click_windows_tool.cpp)
target_link_libraries(gd_click_windows PRIVATE gd_sim)
target_compile_options(gd_click_windows PRIVATE -Wall -Wextra -Wpedantic)

add_executable(gd_visualizer src/visualizer.cpp)
target_link_libraries(gd_visualizer PRIVATE gd_sim PkgConfig::SDL2)
target_compile_options(gd_visualizer PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
add_executable(test_cube tests/test_cube.cpp)
target_link_libraries(test_cube PRIVATE gd_sim)
add_test(NAME cube_physics COMMAND test_cube)

add_executable(test_mechanics tests/test_mechanics.cpp)
target_link_libraries(test_mechanics PRIVATE gd_sim)
add_test(NAME mechanics_physics COMMAND test_mechanics)

add_executable(test_loader_spider_dash tests/test_loader_spider_dash.cpp)
target_link_libraries(test_loader_spider_dash PRIVATE gd_sim)
add_test(NAME loader_spider_dash COMMAND test_loader_spider_dash)

add_executable(test_gamemodes tests/test_gamemodes.cpp)
target_link_libraries(test_gamemodes PRIVATE gd_sim)
add_test(NAME all_gamemodes COMMAND test_gamemodes)

add_executable(test_dual tests/test_dual.cpp)
target_link_libraries(test_dual PRIVATE gd_sim)
add_test(NAME dual_mode COMMAND test_dual)

add_executable(test_move_triggers tests/test_move_triggers.cpp)
target_link_libraries(test_move_triggers PRIVATE gd_sim)
add_test(NAME move_triggers COMMAND test_move_triggers)

add_executable(test_spatial_hitboxes tests/test_spatial_hitboxes.cpp)
target_link_libraries(test_spatial_hitboxes PRIVATE gd_sim)
add_test(NAME spatial_hitboxes COMMAND test_spatial_hitboxes)

add_executable(test_replay tests/test_replay.cpp)
target_link_libraries(test_replay PRIVATE gd_sim)
add_test(NAME replay_validation COMMAND test_replay)

add_executable(test_triggers_22 tests/test_triggers_22.cpp)
target_link_libraries(test_triggers_22 PRIVATE gd_sim)
add_test(NAME triggers_22_and_object_table COMMAND test_triggers_22)

add_executable(test_click_windows tests/test_click_windows.cpp)
target_link_libraries(test_click_windows PRIVATE gd_sim)
add_test(NAME click_windows_analyzer COMMAND test_click_windows)

add_executable(test_advanced_mechanics tests/test_advanced_mechanics.cpp)
target_link_libraries(test_advanced_mechanics PRIVATE gd_sim)
add_test(NAME advanced_mechanics COMMAND test_advanced_mechanics)
