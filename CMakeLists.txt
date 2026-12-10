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
# 可选：是否编进「示例窗口登记表」
#
# ON（默认）：编入 app_ui_win_registry_list.c/.h（仅 HOME 占位）
# OFF：宿主自行提供同名 .c，并可用自有头文件覆盖窗口 ID / 事件码
# -----------------------------------------------------------------------------
option(LVGL_UI_FW_USE_EXAMPLE_PORT
    "Build example window registry list (app_ui_win_registry_list)" ON)

# -----------------------------------------------------------------------------
# 库文件列表（按功能目录；.c/.h 成对，仅 .c 参与编译）
# -----------------------------------------------------------------------------
set(LVGL_UI_FW_SOURCES
    # 事件载荷辅助
    src/app_event/app_event.c
    src/app_event/app_event.h
    src/app_event/app_ui_evt_defs.h
    # 层栈 show/close + 事件 FIFO
    src/app_ui_win_manage/app_ui_win_manage.c
    src/app_ui_win_manage/app_ui_win_manage.h
    # 窗口登记 / 按 id·名查找
    src/app_ui_win_registry/app_ui_win_registry.c
    src/app_ui_win_registry/app_ui_win_registry.h
    # 逻辑按键白名单 feed → 栈顶
    src/app_keys/app_keys.c
    src/app_keys/app_keys.h
    src/app_keys/app_key_codes.h
    # 同步投递环检测
    src/app_logical_deliver_stack/app_logical_deliver_stack.c
    src/app_logical_deliver_stack/app_logical_deliver_stack.h
    # 跨线程回调入队，主线程 drain
    src/ui_lv_async_post/ui_lv_async_post.c
    src/ui_lv_async_post/ui_lv_async_post.h
    # 定长队列（事件 FIFO 等）
    deps/jx_queue/jx_queue.c
    deps/jx_queue/jx_queue.h
    # 定长栈（窗口层栈等）
    deps/jx_stack/jx_stack.c
    deps/jx_stack/jx_stack.h
)

if(LVGL_UI_FW_USE_EXAMPLE_PORT)
    list(APPEND LVGL_UI_FW_SOURCES
        src/app_ui_win_registry/app_ui_win_registry_list.c
        src/app_ui_win_registry/app_ui_win_registry_list.h
    )
endif()

add_library(lvgl_ui_framework_kit STATIC ${LVGL_UI_FW_SOURCES})

# PUBLIC include：
#   src/              → #include "app_event/app_event.h" 等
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
