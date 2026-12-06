cmake_minimum_required(VERSION 3.16)
project(lifering_board_emulator LANGUAGES C CXX)

if(NOT EMSCRIPTEN)
    message(FATAL_ERROR "Configure with emcmake to build the browser firmware.")
endif()

set(ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
set(LV_CONF_PATH "${ROOT}/lv_conf.h" CACHE STRING "" FORCE)
set(LV_CONF_BUILD_DISABLE_DEMOS ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON CACHE BOOL "" FORCE)
set(LV_CONF_BUILD_DISABLE_THORVG_INTERNAL ON CACHE BOOL "" FORCE)
include(FetchContent)
FetchContent_Declare(lvgl
    GIT_REPOSITORY https://github.com/lvgl/lvgl.git
    GIT_TAG v9.2.2
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(lvgl)
target_compile_definitions(lvgl PUBLIC LR_FIRMWARE=1 LV_DRAW_BUF_ALIGN=4)

foreach(board IN ITEMS crowpanel21 viewe21)
    add_executable(${board}
        virtual_esp32.cpp
        ${ROOT}/firmware/src/main.cpp
        ${ROOT}/firmware/src/board.cpp
        ${ROOT}/src/port_input.c
        ${ROOT}/src/model.c
        ${ROOT}/src/ui.c
        ${ROOT}/src/ui_arena.c
        ${ROOT}/src/ui_flow.c
        ${ROOT}/src/font_dial.c
        ${ROOT}/src/font_dial_112.c
        ${ROOT}/src/font_dial_80.c)
    target_compile_definitions(${board} PRIVATE LR_BOARD_EMULATOR=1)
    if(board STREQUAL "viewe21")
        target_compile_definitions(${board} PRIVATE BOARD_VIEWE_21=1)
    endif()
    target_include_directories(${board} PRIVATE . ${ROOT}/src ${ROOT}/firmware/src)
    target_compile_features(${board} PRIVATE cxx_std_17)
    target_link_libraries(${board} PRIVATE lvgl m)
    target_link_options(${board} PRIVATE
        --no-entry -sMODULARIZE=1 -sEXPORT_ES6=1 -sENVIRONMENT=web
        -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAPU16
        -sSTACK_SIZE=1048576)
    set_target_properties(${board} PROPERTIES SUFFIX ".mjs")
endforeach()
