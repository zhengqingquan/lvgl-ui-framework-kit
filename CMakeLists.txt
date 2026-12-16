# =============================================================================
# lvgl-ui-framework-kit 根 CMakeLists.txt
#
# 作用：把本仓库编成静态库 lvgl_ui_framework_kit，供宿主（产品固件 / PC demo）
#       通过 add_subdirectory() 或 install 后 link 接入。
# 本文件不负责启动模拟器窗口；PC 演示见 demo/CMakeLists.txt。
#
# 目录约定：按功能分目录，.c / .h 成对
#   src/<module>/     各功能模块（#include "<module>/<header>.h"）
#   deps/jx_queue/    定长队列
#   deps/jx_stack/    定长栈
# =============================================================================

cmake_minimum_required(VERSION 3.16)
project(lvgl_ui_framework_kit C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# -----------------------------------------------------------------------------
# 可选：是否带上示例「窗口 ID 头」app_ui_win_registry_list.h（仅 HOME）
#
# ON（默认）：安装/IDE 源列表含示例枚举头
# OFF：从本库源列表排除该头；宿主须提供同名头（include 抢先）并自行
#      调用 app_ui_win_registry_register(id, ops)
# -----------------------------------------------------------------------------
option(LVGL_UI_FW_USE_EXAMPLE_PORT
    "Include example window ID header (app_ui_win_registry_list.h)" ON)

# -----------------------------------------------------------------------------
# 库源文件：自动收集 src/、deps/ 下全部 .c/.h（.h 仅 IDE 浏览）
# CONFIGURE_DEPENDS：增删文件后下次构建会重新扫描
# -----------------------------------------------------------------------------
file(GLOB_RECURSE LVGL_UI_FW_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/deps/*.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/deps/*.h"
)

# 关闭示例 port 时去掉示例窗口 ID 头（宿主自备）
if(NOT LVGL_UI_FW_USE_EXAMPLE_PORT)
    list(FILTER LVGL_UI_FW_SOURCES EXCLUDE REGEX
        ".*/app_ui_win_registry_list\\.h$"
    )
endif()

add_library(lvgl_ui_framework_kit STATIC ${LVGL_UI_FW_SOURCES})

# PUBLIC include：
#   src/              → #include "app_ui_event/app_ui_event.h" 等
#   deps/jx_queue|stack → #include "jx_queue.h" / "jx_stack.h"
target_include_directories(lvgl_ui_framework_kit
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/deps/jx_queue
        ${CMAKE_CURRENT_SOURCE_DIR}/deps/jx_stack
)

# -----------------------------------------------------------------------------
# 外部依赖：Threads（async_post）+ 宿主提供的 LVGL
# -----------------------------------------------------------------------------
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

# -----------------------------------------------------------------------------
# 安装：库 → lib；头文件保持 src/<module>/ 相对结构到 include/
# -----------------------------------------------------------------------------
install(TARGETS lvgl_ui_framework_kit ARCHIVE DESTINATION lib)
install(DIRECTORY src/
    DESTINATION include
    FILES_MATCHING PATTERN "*.h"
)
install(FILES
    deps/jx_queue/jx_queue.h
    deps/jx_stack/jx_stack.h
    DESTINATION include
)
