/**
 * @file app_ui_win_manage_event.h
 *
 * @brief 窗口事件 FIFO：入队路由与主线程 process（复用 jx_queue）
 */

#ifndef APP_UI_WIN_MANAGE_EVENT_H
#define APP_UI_WIN_MANAGE_EVENT_H

// 标准库
#include <stdbool.h>
#include <stdint.h>

// 项目其他头文件
#include "app_ui_event/app_ui_event.h"
#include "app_ui_win_registry/app_ui_win_registry_list.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 初始化事件 FIFO 与互斥（ui_init 时调用一次）
 *
 * @return 成功 true
 */
bool app_ui_win_manage_event_init(void);

/**
 * @brief 释放事件队列
 */
void app_ui_win_manage_event_deinit(void);

/**
 * @brief 窗口管理丢弃计数（队列满拒收 / 环检测丢弃等，便于排障）
 *
 * 队列满策略仍为拒收新项；本结构只做累计观测，溢出自然回绕。
 */
typedef struct app_ui_win_manage_drop_stats {
	uint32_t event_queue_full; /**< 事件 FIFO 满，拒收入队 */
	uint32_t event_ring_dedup; /**< logical_deliver 判定环，丢弃入队 */
	uint32_t deferred_queue_full; /**< 推迟改栈队列满，拒收 show/close */
} app_ui_win_manage_drop_stats_t;

/**
 * @brief 读取丢弃计数快照
 *
 * @param out 输出；为 NULL 时无操作
 */
void app_ui_win_manage_get_drop_stats(app_ui_win_manage_drop_stats_t * out);

/**
 * @brief 将丢弃计数清零
 */
void app_ui_win_manage_reset_drop_stats(void);

/**
 * @brief 累计推迟改栈队列满次数（deferred 入队失败时调用）
 */
void app_ui_win_manage_drop_note_deferred_queue_full(void);

/**
 * @brief 在 LVGL/UI 线程处理已入队事件
 *
 * @param max_count 0 表示处理全部；否则本轮最多处理条数
 *
 * @return 已分发条数
 */
uint32_t app_ui_win_manage_event_process(uint32_t max_count);

/**
 * @brief 投递事件：自栈顶向栈底传播，直至某层 on_event 返回 true
 *
 * @param e 事件载荷
 *
 * @return 入队成功 true
 */
bool app_ui_win_manage_event_post_top_down(const app_ui_event_t * e);

/**
 * @brief 投递事件：仅栈顶窗口
 *
 * @param e 事件载荷
 *
 * @return 入队成功 true
 */
bool app_ui_win_manage_event_post_top(const app_ui_event_t * e);

/**
 * @brief 投递事件：指定已打开窗口
 *
 * @param win_id 目标窗口 ID
 * @param e 事件载荷
 *
 * @return 入队成功 true
 */
bool app_ui_win_manage_event_post_win(app_ui_win_id_t win_id, const app_ui_event_t * e);

/**
 * @brief 投递事件：栈内每一层均调用 on_event（不因 true 停止）
 *
 * @param e 事件载荷
 *
 * @return 入队成功 true
 */
bool app_ui_win_manage_event_post_broadcast_all(const app_ui_event_t * e);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_WIN_MANAGE_EVENT_H */
