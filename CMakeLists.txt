# =============================================================================
# lvgl-ui-framework-kit 根 CMakeLists.txt
#
# 只负责把 src/ + deps/ 编成静态库 lvgl_ui_framework_kit。
# 宿主（产品固件 / demo）自行 add_subdirectory 或 install 后导入，并提供 LVGL。
#
# 目录约定：按功能分目录，.c / .h 成对
#   src/<module>/     各功能模块（#include "<module>/<header>.h"）
#   deps/jx_queue/    定长队列（含 threadsafe）
#   deps/jx_stack/    定长栈（含 threadsafe）
#   deps/jx_lock/     可插拔锁（threadsafe 共用）
# =============================================================================

cmake_minimum_required(VERSION 3.16)
project(lvgl_ui_framework_kit C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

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

add_library(lvgl_ui_framework_kit STATIC ${LVGL_UI_FW_SOURCES})

# PUBLIC include：
#   src/              → #include "app_ui_event/app_ui_event.h" 等
#   deps/jx_*         → #include "jx_queue.h" / "jx_stack.h" / "jx_lock.h"
target_include_directories(lvgl_ui_framework_kit
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/deps/jx_queue
        ${CMAKE_CURRENT_SOURCE_DIR}/deps/jx_stack
        ${CMAKE_CURRENT_SOURCE_DIR}/deps/jx_lock
)

# pthread 仅实现层使用（thread_schedule / event FIFO），不向外传播
find_package(Threads REQUIRED)
target_link_libraries(lvgl_ui_framework_kit PRIVATE Threads::Threads)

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
    deps/jx_queue/jx_queue_threadsafe.h
    deps/jx_stack/jx_stack.h
    deps/jx_stack/jx_stack_threadsafe.h
    deps/jx_lock/jx_lock.h
    DESTINATION include
)
