# lvgl-ui-framework-kit

面向嵌入式 / 模拟器宿主的 **LVGL 应用层框架**：窗口层栈、按键路由、事件分发与跨线程投递。业务界面由宿主自行实现。

## 功能

| 模块 | 说明 |
|------|------|
| `app_ui_win_registry` / `app_ui_win_manage` | 窗口登记表 + 层栈（show / raise / close） |
| `app_event` + `app_ui_evt_defs` | 统一事件载荷与自定义事件码基址 |
| `app_keys` | 逻辑按键白名单 → 投递栈顶 `on_event` |
| `app_logical_deliver_stack` | 同步投递链环路检测 |
| `ui_lv_async_post` | 跨线程回调入队，主线程 `drain` |
| `jx_queue` / `jx_stack` | 定长队列与栈 |

## 目录

```
include/lvgl_ui_fw/   # 对外头文件
src/                  # 框架实现
src/port/             # 示例窗口表（宿主请替换）
deps/                 # jx_queue / jx_stack
```

## 接入

1. 宿主提供 **LVGL**（`#include "lvgl/lvgl.h"` 可解析）。
2. 替换 `app_ui_win_registry_list.h/.c` 为自有窗口 ID 与 `register_callback`。
3. 在 `app_ui_evt_defs.h` 中从 `APP_UI_EVT_USER_BASE` 追加业务事件码。
4. 主循环定期调用 `app_ui_manage_event_process()` 与 `ui_lv_async_drain()`。
5. 输入源调用 `app_keys_feed(lv_key)`。

## 构建

```cmake
add_subdirectory(lvgl-ui-framework-kit)
target_link_libraries(your_app PRIVATE lvgl_ui_framework_kit lvgl)
```

也可设置 `LVGL_DIR` 指向 LVGL 源码根目录后再配置本库。

## 许可证

MIT。详见 [LICENSE](./LICENSE)。
