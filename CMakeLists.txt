cmake_minimum_required(VERSION 3.16)
project(lifering C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(LV_CONF_PATH "${CMAKE_SOURCE_DIR}/lv_conf.h" CACHE STRING "" FORCE)
set(LV_CONF_BUILD_DISABLE_DEMOS ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON CACHE BOOL "" FORCE)

include(FetchContent)
FetchContent_Declare(
    lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG v9.2.2
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(lvgl)

add_executable(lifering_tests tests/test_model.c src/model.c)
target_include_directories(lifering_tests PRIVATE src)
target_compile_options(lifering_tests PRIVATE -Wall -Wextra -Werror)

add_executable(lifering
    src/main_sdl.c
    src/port_sdl.c
    src/port_input.c
    src/model.c
    src/ui.c
    src/ui_arena.c
    src/ui_flow.c
    src/font_dial.c
    src/font_dial_112.c
    src/font_dial_80.c)
target_include_directories(lifering PRIVATE src)
target_link_libraries(lifering PRIVATE lvgl m)
target_compile_options(lifering PRIVATE -Wall -Wextra -Wno-unused-function)

if(EMSCRIPTEN)
    target_compile_options(lifering PRIVATE -sUSE_SDL=2)
    target_link_options(lifering PRIVATE
        -sUSE_SDL=2
        -sALLOW_MEMORY_GROWTH=1
        -sINITIAL_MEMORY=67108864
        -sSTACK_SIZE=1048576
        --shell-file ${CMAKE_SOURCE_DIR}/web/shell.html)
    set_target_properties(lifering PROPERTIES OUTPUT_NAME "lifering" SUFFIX ".html")
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED sdl2)
    target_include_directories(lifering PRIVATE ${SDL2_INCLUDE_DIRS})
    target_link_libraries(lifering PRIVATE ${SDL2_LIBRARIES})
endif()
