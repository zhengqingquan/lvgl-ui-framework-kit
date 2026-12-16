# 已知问题：LVGL CLICKED 内同步关窗/切屏可能导致假死

| 字段 | 内容 |
|------|------|
| 状态 | **已修复**（show/close 入队 + `deferred_process` 在 `lv_timer_handler` 后 apply；关窗先切屏再 del） |
| 严重度 | 高（修复前：PC demo 可复现无响应 / 单核空转） |
| 范围 | 宿主在 LVGL 控件事件回调里调用 `show` / `close_*`（含 destroy + `lv_scr_load`） |
| 记录日期 | 2026-12-10 |
| 修复日期 | 2026-12-10 |

## 现象（修复前）

- 操作：Home → Settings → Confirm → 点击「Close Confirm only」或「Close until Home」。
- 结果：窗口无响应，主线程占满一核。

## 根因

在 `CLICKED`（或同栈）中：先 `lv_obj_del` **当前活动屏**，再 `lv_scr_load` 下一屏 → LVGL 切屏路径可空转。

原生对照（无 kit）：[`native_clicked_close_hang/`](native_clicked_close_hang/) —— BAD（先 del 再 load）假死；OK（先 load 再 del）正常。属 **LVGL 使用顺序问题**，非 kit 独有。

`lv_async_call` 不够（仍在 `lv_timer_handler` 内）；仅推迟而仍「先 del 再 load」也可假死。

## 修复

1. **窗口界面变更队列**：`show` / `close_*` 入队；`app_ui_win_manage_deferred_process()` 在每次 `lv_timer_handler()` 之后 apply。启动建栈底：宿主 `show_win` 后立刻再调一次 `deferred_process`。
2. **关窗顺序**：`deactivate` → 下层 `on_activate`（`lv_scr_load`）→ 再 `on_destroy`/`lv_obj_del` → `pop`。

```c
lv_timer_handler();
app_ui_win_manage_deferred_process();
```

## 相关代码

- `src/app_ui_win_manage/app_ui_win_manage_deferred.c`：窗口界面变更队列 + `deferred_process`
- `src/app_ui_win_manage/app_ui_win_manage.c`：层栈 apply
- `demo/demo_main.c`：timer 后 `deferred_process`
