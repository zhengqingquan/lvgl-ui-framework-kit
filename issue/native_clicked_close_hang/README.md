# 纯 LVGL：CLICKED 内 del 活动屏再 scr_load

不链接 `lvgl_ui_framework_kit`，只借用 `lvgl_simulator_v8.3` 的 LVGL 8.3 + SDL（**不改**模拟器源码；因仓规禁止改 `lvgl_simulator_v8.3/`，故独立小工程等价验证）。

## 结论（已实测 2026-12-10）

| 路径 | 结果 |
|------|------|
| **BAD: del then load**（CLICKED 内 `lv_obj_del(活动屏)` → `lv_scr_load`） | **假死**：`Responding=False`，日志停在 `BAD -> lv_scr_load`，无 `<-`、无后续 heartbeat |
| **OK: load then del**（先 `lv_scr_load` 再 `lv_obj_del`） | **正常**：完整 LEAVE，心跳继续 |

→ **原生 LVGL 8.3 同样有该问题**，与 kit 无关；kit 只是踩中了「先删活动屏再切屏」的顺序。

## 构建 / 运行

```powershell
cd issue/native_clicked_close_hang
cmake -B build -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH="D:/app/mingw64"
cmake --build build --parallel
copy ..\..\demo\bin\SDL2.dll bin\
.\bin\native_lvgl_clicked_close.exe
```

日志：`bin/native_hang_trace.log`（需从 `bin` 为 cwd 启动）。
