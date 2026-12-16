/**
 * @file app_ui_logical_deliver_stack.h
 *
 * @brief 单次 UI 事件同步投递链上的 win_id 栈与载荷比对，用于检测入队/投递逻辑环（非线程安全，须在 UI/LVGL 线程使用）
 */

#ifndef APP_UI_LOGICAL_DELIVER_STACK_H
#define APP_UI_LOGICAL_DELIVER_STACK_H

// 标准库
#include <stdbool.h>

// 项目其他头文件
#include "app_ui_event/app_ui_event.h"
#include "app_ui_win_registry/app_ui_win_registry_list.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef APP_UI_LOGICAL_DELIVER_STACK_CAP
#define APP_UI_LOGICAL_DELIVER_STACK_CAP 8U
#endif

/**
 * @brief 进入逻辑投递链的一层（与 #app_ui_logical_deliver_stack_leave 配对）
 *
 * @param win_id 接收事件的层 id
 * @param chain_root 本链起始事件；仅当栈深度为 0 时写入链根
 *
 * @return 超过容量或同载荷重复进入同一 win_id 时返回 false
 */
bool app_ui_logical_deliver_stack_enter(app_ui_win_id_t win_id, const app_ui_event_t * chain_root);

/**
 * @brief on_event 返回后离开当前层
 */
void app_ui_logical_deliver_stack_leave(void);

/**
 * @brief 入队前判断是否会在活跃投递链上形成同载荷逻辑环
 *
 * @param route_revisits_chain top_down/broadcast 为 true（会重_walk 链上各层）
 * @param target_win_id post_top/post_win 的目标层；无效时传 APP_UI_WIN_ID_INVALID
 * @param enqueue_ev 待入队事件
 *
 * @return 应丢弃入队返回 true
 */
bool app_ui_logical_deliver_stack_should_drop_enqueue(bool route_revisits_chain,
                                                   app_ui_win_id_t target_win_id,
                                                   const app_ui_event_t * enqueue_ev);

/**
 * @brief 是否处于一次 dispatch 投递链中
 *
 * @return 深度大于 0 返回 true
 */
bool app_ui_logical_deliver_stack_is_active(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_LOGICAL_DELIVER_STACK_H */
