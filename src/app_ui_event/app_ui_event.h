/**
 * @file app_ui_event.h
 *
 * @brief 应用窗口事件载荷（与 lv_obj lv_event_send / uint8_t filter 分离）
 */

#ifndef APP_UI_EVENT_H
#define APP_UI_EVENT_H

// 标准库
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// 第三方库头文件
#include "lvgl/lvgl.h"

// 项目其他头文件
#include "app_ui_event/app_ui_event_defs.h"
#include "app_ui_win_registry/app_ui_win_registry_list.h"

#ifdef __cplusplus
extern "C"
{
#endif

#ifndef APP_UI_EVENT_PARAM_MAX
#define APP_UI_EVENT_PARAM_MAX 64U /**< 单次事件参数最大字节数（入队时浅拷贝） */
#endif

#if APP_UI_EVENT_PARAM_MAX > 255U
#error APP_UI_EVENT_PARAM_MAX must be <= 255 (stored as uint8_t)
#endif

/**
 * @brief 释放事件参数浅拷贝所引用的深层资源（勿 free 队列内 param 缓冲本身）
 *
 * @param param 参数；len>0 时为副本，len==0 时为投递时的不透明指针
 * @param param_len 字节数
 * @param user_data 投递时传入的上下文；可为 NULL
 */
typedef void (*app_ui_event_param_release_fn)(void* param, size_t param_len, void* user_data);

/**
 * @brief 统一事件结构体（支持 LVGL 与应用程序事件）
 *
 * evt_param_len>0：入队时按长度浅拷贝，on_event 期间指向队列内副本；局部结构体可安全传入。
 * evt_param_len==0：不拷贝参体，仅随结构体带走 evt_param 指针值（常量串 / intptr 等）。
 * release_fn 非 NULL 时：仅当 event_post_* 返回 true 后深层资源才交 FIFO 托管；
 * 分发结束、deinit 清队时由框架回调。返回 false 时框架绝不调用 release_fn，仍归调用方，
 * 须自行 app_ui_event_release_param（或等价释放）。on_event 内勿释放、勿调 release_fn。
 */
typedef struct app_ui_event
{
    app_ui_event_kind_t evt_kind; /**< 事件类型：APP_UI_EVENT_KIND_LV / APP_UI_EVENT_KIND_APP */
    uint32_t evt_code; /**< LV_EVENT_* 或 APP_UI_EVENT_*（由 evt_kind 区分） */
    void* evt_param; /**< 可选载荷；投递前为调用方缓冲，回调时可能已改指向副本 */
    uint8_t evt_param_len; /**< 浅拷贝字节数；0 表示无参体拷贝 */
    app_ui_event_param_release_fn release_fn; /**< 深层释放；可为 NULL */
    void* release_user_data; /**< 传给 release_fn；可为 NULL */
    uint32_t key; /**< evt_code 为 LV_EVENT_KEY 时有效 */
    lv_obj_t* src; /**< 可选：触发控件的 LVGL 对象 */
} app_ui_event_t;

/**
 * @brief 判断事件是否为 LVGL 按键事件
 *
 * @param e 事件指针
 *
 * @return 是 LV_EVENT_KEY 返回 true，否则 false
 */
bool app_ui_event_is_lv_key(const app_ui_event_t* e);

/**
 * @brief 按事件上登记的 release_fn 释放深层资源（调用后清空 release_fn）
 *
 * 供 event_post_* 返回 false 时由调用方使用（框架失败路径不释）。
 * post 已返回 true 后勿再调：改由框架在分发结束 / deinit 清队时调用。
 *
 * @param e 事件；为 NULL 或 release_fn 为 NULL 时无操作
 */
void app_ui_event_release_param(app_ui_event_t* e);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_EVENT_H */
