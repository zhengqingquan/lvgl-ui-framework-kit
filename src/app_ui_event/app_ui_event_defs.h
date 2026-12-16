/**
 * @file app_ui_event_defs.h
 *
 * @brief 应用 UI 事件类型与自定义事件码（产品可在此追加 APP_UI_EVENT_*）
 */

#ifndef APP_UI_EVENT_DEFS_H
#define APP_UI_EVENT_DEFS_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 事件类型标识（区分 LVGL 与应用程序事件来源）
 */
enum app_ui_event_kind {
	APP_UI_EVENT_KIND_LV = 0,	/**< LVGL 库产生的事件 */
	APP_UI_EVENT_KIND_APP,	/**< 应用程序自定义事件 */
};

typedef enum app_ui_event_kind app_ui_event_kind_t;

/**
 * @brief 应用程序自定义事件码（命名空间隔离，起始值避开 LVGL 内置码）
 *
 * 产品侧请从 APP_UI_EVENT_USER_BASE 起追加业务事件，勿改动基址。
 */
enum app_ui_event_code {
	APP_UI_EVENT_USER_BASE = 0x1000,	/**< 应用事件码起始基址 */
};

typedef enum app_ui_event_code app_ui_event_code_t;

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_EVENT_DEFS_H */
