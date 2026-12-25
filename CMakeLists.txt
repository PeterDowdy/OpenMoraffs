cmake_minimum_required(VERSION 3.20)
project(OpenMoraffs VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(OPENMORAFFS_BUILD_TESTS "Build OpenMoraffs unit tests" ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)

# Core + Assets + Audio + Render + Game library (zero SDL2 dependency so tools and tests are headless!)
add_library(openmoraffs_lib STATIC
    src/core/types.cpp
    src/core/game_detect.cpp
    src/assets/pic_loader.cpp
    src/assets/fnt_loader.cpp
    src/assets/dung_loader.cpp
    src/assets/worldmap_loader.cpp
    src/assets/text_loader.cpp
    src/assets/revenge_loader.cpp
    src/audio/pc_speaker.cpp
    src/render/framebuffer.cpp
    src/render/texture_mapper.cpp
    src/render/dungeon_view.cpp
    src/game/character.cpp
    src/game/items.cpp
    src/game/spells.cpp
    src/game/monsters.cpp
    src/game/combat.cpp
    src/game/shops.cpp
    src/game/persistence.cpp
    src/game/world_features.cpp
    src/game/revenge_data.cpp
    src/game/engine.cpp
)

target_include_directories(openmoraffs_lib PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_options(openmoraffs_lib PRIVATE
    -Wall -Wextra -Wpedantic
)

# Main SDL2 game executable
add_executable(openmoraffs
    src/main.cpp
)
target_link_libraries(openmoraffs PRIVATE
    openmoraffs_lib
    PkgConfig::SDL2
)
target_compile_options(openmoraffs PRIVATE
    -Wall -Wextra -Wpedantic
)

# Headless CLI asset inspector & exporter
add_executable(moraff_inspect
    src/tools/asset_inspect.cpp
)
target_link_libraries(moraff_inspect PRIVATE
    openmoraffs_lib
)
target_compile_options(moraff_inspect PRIVATE
    -Wall -Wextra -Wpedantic
)

# Headless visual parity screenshot preview tool
add_executable(moraff_preview
    src/tools/render_preview.cpp
)
target_link_libraries(moraff_preview PRIVATE
    openmoraffs_lib
)
target_compile_options(moraff_preview PRIVATE
    -Wall -Wextra -Wpedantic
)

if(OPENMORAFFS_BUILD_TESTS)
    enable_testing()
    add_executable(openmoraffs_tests
        tests/test_assets.cpp
    )
    target_link_libraries(openmoraffs_tests PRIVATE
        openmoraffs_lib
    )
    target_compile_options(openmoraffs_tests PRIVATE
        -Wall -Wextra -Wpedantic
    )
    add_test(NAME openmoraffs_tests COMMAND openmoraffs_tests)
endif()
