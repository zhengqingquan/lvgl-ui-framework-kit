/**
 * @file app_ui_evt_defs.h
 * @brief Demo 自定义应用事件码（覆盖 kit 基址头）
 */

#ifndef APP_UI_EVT_DEFS_H
#define APP_UI_EVT_DEFS_H

#ifdef __cplusplus
extern "C" {
#endif

enum app_ui_evt_kind {
	APP_UI_EVT_KIND_LV = 0,
	APP_UI_EVT_KIND_APP,
};

typedef enum app_ui_evt_kind app_ui_evt_kind_t;

enum app_ui_evt_code {
	APP_UI_EVT_USER_BASE = 0x1000,
	APP_UI_EVT_BROADCAST_PING = APP_UI_EVT_USER_BASE,
	APP_UI_EVT_WORKER_TICK,
	APP_UI_EVT_STATUS_MSG,
};

typedef enum app_ui_evt_code app_ui_evt_code_t;

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_EVT_DEFS_H */
