/**
 * @file app_ui_event.h
 *
 * @brief 应用窗口事件载荷（与 lv_obj lv_event_send / uint8_t filter 分离）
 */

#ifndef APP_UI_EVENT_H
#define APP_UI_EVENT_H

// 标准库
#include <stdbool.h>
#include <stdint.h>

// 第三方库头文件
#include "lvgl/lvgl.h"

// 项目其他头文件
#include "app_ui_win_registry/app_ui_win_registry_list.h"
#include "app_ui_event/app_ui_event_defs.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 统一事件结构体（支持 LVGL 与应用程序事件）
 */
typedef struct app_ui_event {
	app_ui_event_kind_t evt_kind;	/**< 事件类型：APP_UI_EVENT_KIND_LV / APP_UI_EVENT_KIND_APP */
	uint32_t evt_code;		/**< LV_EVENT_* 或 APP_UI_EVENT_*（由 evt_kind 区分） */
	void * evt_param;		/**< 可选载荷；如 LV_EVENT_CLICKED 的附加数据 */
	uint32_t key;			/**< evt_code 为 LV_EVENT_KEY 时有效 */
	lv_obj_t * src;			/**< 可选：触发控件的 LVGL 对象 */
} app_ui_event_t;

/**
 * @brief 判断事件是否为 LVGL 按键事件
 *
 * @param e 事件指针
 *
 * @return 是 LV_EVENT_KEY 返回 true，否则 false
 */
bool app_ui_event_is_lv_key(const app_ui_event_t * e);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_EVENT_H */
