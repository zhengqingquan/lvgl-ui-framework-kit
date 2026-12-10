cmake_minimum_required(VERSION 3.16)
project(native_lvgl_clicked_close C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(ISSUE_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
set(KIT_ROOT   ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(SIM_ROOT   ${KIT_ROOT}/lvgl_simulator_v8.3)

if(NOT EXISTS "${SIM_ROOT}/lvgl/lvgl.h")
    message(FATAL_ERROR "Need LVGL simulator at ${SIM_ROOT}")
endif()

set(LV_CONF_PATH "${SIM_ROOT}/lv_conf.h" CACHE PATH "" FORCE)
add_subdirectory(${SIM_ROOT}/lvgl ${CMAKE_BINARY_DIR}/lvgl)
target_include_directories(lvgl PUBLIC ${SIM_ROOT})
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE)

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

set(EXECUTABLE_OUTPUT_PATH ${ISSUE_ROOT}/bin)

add_executable(native_lvgl_clicked_close main.c)
target_include_directories(native_lvgl_clicked_close PRIVATE ${SIM_ROOT})
target_compile_definitions(native_lvgl_clicked_close PRIVATE
    LV_CONF_INCLUDE_SIMPLE
    SDL_MAIN_HANDLED
)
target_link_libraries(native_lvgl_clicked_close PRIVATE lv_drivers lvgl)
if(TARGET SDL2::SDL2)
    target_link_libraries(native_lvgl_clicked_close PRIVATE SDL2::SDL2)
else()
    target_link_libraries(native_lvgl_clicked_close PRIVATE ${SDL2_LIBRARIES})
endif()
