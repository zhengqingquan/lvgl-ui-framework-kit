/**
 * @file app_ui_event_defs.h
 *
 * @brief Demo 自定义应用事件码（覆盖 kit 基址头）
 */

#ifndef APP_UI_EVENT_DEFS_H
#define APP_UI_EVENT_DEFS_H

#ifdef __cplusplus
extern "C"
{
#endif

enum app_ui_event_kind
{
    APP_UI_EVENT_KIND_LV = 0,
    APP_UI_EVENT_KIND_APP,
};

typedef enum app_ui_event_kind app_ui_event_kind_t;

enum app_ui_event_code
{
    APP_UI_EVENT_USER_BASE = 0x1000,
    APP_UI_EVENT_BROADCAST_PING = APP_UI_EVENT_USER_BASE,
    APP_UI_EVENT_WORKER_TICK, /**< worker→schedule→broadcast；evt_param 为 intptr 计数 */
    APP_UI_EVENT_STATUS_MSG, /**< 状态横幅；len==0 时常量串，或 len>0 浅拷贝文本 */
    APP_UI_EVENT_WORKER_POD, /**< worker→schedule→post_win；局部 POD 浅拷贝 */
    APP_UI_EVENT_WORKER_HEAP_NOTE, /**< worker→schedule→post_win；浅拷贝壳 + release 深层 */
};

typedef enum app_ui_event_code app_ui_event_code_t;

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_EVENT_DEFS_H */
