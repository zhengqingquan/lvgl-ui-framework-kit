cmake_minimum_required(VERSION 3.16)
project(lvgl_ui_framework_kit C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_library(lvgl_ui_framework_kit STATIC
    src/core/app_event.c
    src/core/app_ui_win_manage.c
    src/core/app_ui_win_registry.c
    src/input/app_keys.c
    src/logical_deliver_stack/app_logical_deliver_stack.c
    src/util/ui_lv_async_post.c
    src/port/app_ui_win_registry_list.c
    deps/jx_queue/jx_queue.c
    deps/jx_stack/jx_stack.c
)

target_include_directories(lvgl_ui_framework_kit
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# 宿主工程需提供 LVGL（含 lvgl/lvgl.h）与线程库
find_package(Threads REQUIRED)
target_link_libraries(lvgl_ui_framework_kit
    PUBLIC
        Threads::Threads
)

if(TARGET lvgl)
    target_link_libraries(lvgl_ui_framework_kit PUBLIC lvgl)
elseif(DEFINED LVGL_DIR)
    target_include_directories(lvgl_ui_framework_kit PUBLIC ${LVGL_DIR})
endif()

install(TARGETS lvgl_ui_framework_kit ARCHIVE DESTINATION lib)
install(DIRECTORY include/ DESTINATION include)
