# lvgl-ui-framework-kit

面向嵌入式 / 模拟器宿主的 **LVGL 应用层框架**：窗口层栈、按键路由、事件分发与跨线程投递。业务界面由宿主自行实现。

## 功能

| 模块 | 说明 |
|------|------|
| `app_ui_win_registry` / `app_ui_win_manage` | 窗口登记 + 层栈；窗口界面变更队列见 `*_deferred`，事件 FIFO 见 `*_event` |
| `app_ui_event` + `app_ui_event_defs` | 统一事件载荷与自定义事件码基址 |
| `app_ui_keys` | 逻辑按键白名单 → 投递栈顶 `on_event` |
| `app_ui_logical_deliver_stack` | 同步投递链环路检测 |
| `app_ui_thread_schedule` | 跨线程回调入队，主线程 `process` |
| `jx_queue` / `jx_stack` | 定长队列与栈（含 threadsafe） |
| `jx_lock` | 可插拔锁，供 threadsafe 包装共用 |

## 目录

按功能分目录，`.c` / `.h` 成对存放：

```
src/app_ui_event/              # 事件载荷 + 自定义事件码
src/app_ui_win_manage/         # 窗口层栈与事件 FIFO
src/app_ui_win_registry/       # 窗口登记（含示例 ID 头，可替换）
src/app_ui_keys/               # 逻辑按键路由
src/app_ui_logical_deliver_stack/ # 同步投递环检测
src/app_ui_thread_schedule/    # 跨线程 UI 回调队列
deps/jx_queue/                 # 定长队列（含 threadsafe）
deps/jx_stack/                 # 定长栈（含 threadsafe）
deps/jx_lock/                  # 可插拔锁（threadsafe 共用）
demo/                          # PC 能力演示（可选）
```

对外头文件形如 `#include "app_ui_event/app_ui_event.h"`。

## 接入

1. 宿主提供 **LVGL**（`#include "lvgl/lvgl.h"` 可解析）。
2. 提供自有 `app_ui_win_registry_list.h`（窗口 ID 枚举；用 include 路径抢先覆盖 kit 示例头）。
3. 各窗实现 `ops`，启动时显式 `app_ui_win_registry_register(id, &ops)`（同 id 重复登记失败）；再 `app_ui_win_manage_show_win(首窗)` 并立刻 `app_ui_win_manage_deferred_process()` 建栈底。
4. 在 `app_ui_event/app_ui_event_defs.h` 中从 `APP_UI_EVENT_USER_BASE` 追加业务事件码。
5. 主循环定期调用 `app_ui_win_manage_event_process()`、`app_ui_thread_schedule_process()`，以及每次 `lv_timer_handler()` 之后的 `app_ui_win_manage_deferred_process()`。
6. 输入源调用 `app_ui_keys_feed(lv_key)`。可选：`app_ui_win_manage_set_allow_empty_stack(true)` 允许关掉最后一层。

## 构建

根 `CMakeLists.txt` 只编 `src/` + `deps/`。宿主先准备好 LVGL，再导入本库并接线：

```cmake
# 先有 lvgl target（或等价的 include + link）
add_subdirectory(lvgl-ui-framework-kit)
target_link_libraries(lvgl_ui_framework_kit PUBLIC lvgl)
target_link_libraries(your_app PRIVATE lvgl_ui_framework_kit)
```

宿主自备窗口 ID 头时，把自有 include 目录排在 kit 的 `src/` 之前，例如：

```cmake
target_include_directories(lvgl_ui_framework_kit BEFORE PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
```
## PC Demo

`demo/` 是**独立程序**（`lvgl_ui_fw_demo.exe`），与原版 `lvgl_simulator_v8.3` 里的 `main.exe` 无关；只借用其 LVGL + SDL 驱动作 PC 宿主，展示层栈、事件投递、按键路由与跨线程 `app_ui_thread_schedule`。窗口标题为 `lvgl_ui_fw_demo`。

```powershell
cd demo
cmake -B build -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH="D:/app/mingw64"
cmake --build build --parallel
.\bin\lvgl_ui_fw_demo.exe
```

需 64 位 `SDL2.dll` 与可执行文件同目录（可用 MinGW 自带的 `x86_64-w64-mingw32/bin/SDL2.dll`）。

## 许可证

MIT。详见 [LICENSE](./LICENSE)。
