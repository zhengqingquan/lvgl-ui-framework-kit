cmake_minimum_required(VERSION 3.16)
project(lvgl_ui_fw_demo C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(DEMO_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
set(KIT_ROOT  ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(SIM_ROOT  ${KIT_ROOT}/lvgl_simulator_v8.3)

if(NOT EXISTS "${SIM_ROOT}/lvgl/lvgl.h")
    message(FATAL_ERROR "Missing LVGL simulator at ${SIM_ROOT} (needed as PC host)")
endif()

# --- LVGL ---
set(LV_CONF_PATH "${SIM_ROOT}/lv_conf.h" CACHE PATH "" FORCE)
add_subdirectory(${SIM_ROOT}/lvgl ${CMAKE_BINARY_DIR}/lvgl)

# lv_conf / lv_drv_conf live in simulator root
target_include_directories(lvgl PUBLIC ${SIM_ROOT})
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)

# --- lv_drivers (SDL) ---
file(GLOB_RECURSE LV_DRIVERS_SOURCES ${SIM_ROOT}/lv_drivers/*.c)
add_library(lv_drivers STATIC ${LV_DRIVERS_SOURCES})
target_include_directories(lv_drivers PUBLIC ${SIM_ROOT} ${SIM_ROOT}/lv_drivers)
target_compile_definitions(lv_drivers PUBLIC LV_CONF_INCLUDE_SIMPLE)
target_link_libraries(lv_drivers PUBLIC lvgl)

find_package(SDL2 REQUIRED)
if(TARGET SDL2::SDL2)
    target_link_libraries(lv_drivers PUBLIC SDL2::SDL2)
else()
    target_include_directories(lv_drivers PUBLIC ${SDL2_INCLUDE_DIRS})
    target_link_libraries(lv_drivers PUBLIC ${SDL2_LIBRARIES})
endif()

# --- framework kit（宿主自备窗口 ID 头 + 显式 register） ---
set(LVGL_UI_FW_USE_EXAMPLE_PORT OFF CACHE BOOL "" FORCE)
add_subdirectory(${KIT_ROOT} ${CMAKE_BINARY_DIR}/kit)

# Demo 覆盖窗口 ID / 事件码头文件，必须排在 kit include 之前
target_include_directories(lvgl_ui_framework_kit BEFORE PUBLIC
    ${DEMO_ROOT}/include
)
target_link_libraries(lvgl_ui_framework_kit PUBLIC lvgl)

# --- demo app ---
set(EXECUTABLE_OUTPUT_PATH ${DEMO_ROOT}/bin)

add_executable(lvgl_ui_fw_demo
    demo_main.c
    demo_hal.c
    demo_worker.c
    windows/demo_wins.c
    windows/demo_ui_common.c
    windows/win_home.c
    windows/win_settings.c
    windows/win_confirm.c
    windows/win_about.c
)

target_include_directories(lvgl_ui_fw_demo PRIVATE
    ${DEMO_ROOT}
    ${DEMO_ROOT}/include
    ${DEMO_ROOT}/windows
    ${SIM_ROOT}
)

target_compile_definitions(lvgl_ui_fw_demo PRIVATE
    LV_CONF_INCLUDE_SIMPLE
    SDL_MAIN_HANDLED
)

target_link_libraries(lvgl_ui_fw_demo PRIVATE
    lvgl_ui_framework_kit
    lv_drivers
    lvgl
)

if(TARGET SDL2::SDL2)
    target_link_libraries(lvgl_ui_fw_demo PRIVATE SDL2::SDL2)
else()
    target_link_libraries(lvgl_ui_fw_demo PRIVATE ${SDL2_LIBRARIES})
endif()

if(WIN32)
    target_link_libraries(lvgl_ui_fw_demo PRIVATE pthread)
endif()
