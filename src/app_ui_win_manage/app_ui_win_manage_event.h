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
extern "C"
{
#endif

/**
 * @brief 初始化事件 FIFO 与互斥（ui_init 时调用一次）
 *
 * @return 成功 true
 */
bool app_ui_win_manage_event_init(void);

/**
 * @brief 释放事件队列（出队剩余项并调用各事件的 release_fn）
 *
 * 须在未持有本模块事件队列锁时调用（勿在 on_event / release_fn 等同栈重入路径调用）。
 * 拿不到锁时中止并保留队列与互斥，不 destroy，避免未 release 即丢弃；可稍后重试。
 *
 * @return 已清空并销毁 true；未 init 也视为 true；锁失败未销毁 false
 */
bool app_ui_win_manage_event_deinit(void);

/**
 * @brief 在 LVGL/UI 线程处理已入队事件
 *
 * 每条分发结束后调用该事件的 release_fn（若有）。
 *
 * @param max_count 0 表示处理全部；否则本轮最多处理条数
 *
 * @return 已分发条数
 */
uint32_t app_ui_win_manage_event_process(uint32_t max_count);

/**
 * @brief 投递事件：仅栈顶窗口
 *
 * evt_param_len>0 时入队浅拷贝。release_fn 非 NULL 时：
 * - 返回 true：深层资源交 FIFO 托管，分发结束 / deinit 清队时由框架调用 release_fn；
 * - 返回 false：框架不调用 release_fn，仍归调用方，须自行 app_ui_event_release_param。
 *
 * @param e 事件载荷
 *
 * @return 入队成功 true；参数非法 / 环去重拒收 / 队列满等为 false
 */
bool app_ui_win_manage_event_post_top(const app_ui_event_t* e);

/**
 * @brief 投递事件：自栈顶向栈底传播，直至某层 on_event 返回 true
 *
 * 浅拷贝与 release_fn 托管语义同 post_top（false 时框架不释）。
 *
 * @param e 事件载荷
 *
 * @return 入队成功 true；失败 false（框架不释）
 */
bool app_ui_win_manage_event_post_top_down(const app_ui_event_t* e);

/**
 * @brief 投递事件：指定已打开窗口
 *
 * 浅拷贝与 release_fn 托管语义同 post_top（false 时框架不释）。
 *
 * @param win_id 目标窗口 ID
 * @param e 事件载荷
 *
 * @return 入队成功 true；失败 false（框架不释）
 */
bool app_ui_win_manage_event_post_win(app_ui_win_id_t win_id, const app_ui_event_t* e);

/**
 * @brief 投递事件：栈内每一层均调用 on_event（不因 true 停止）
 *
 * 浅拷贝与 release_fn 托管语义同 post_top（false 时框架不释）。
 *
 * @param e 事件载荷
 *
 * @return 入队成功 true；失败 false（框架不释）
 */
bool app_ui_win_manage_event_post_broadcast_all(const app_ui_event_t* e);

/**
 * @brief 窗口管理丢弃计数（队列满拒收 / 环检测丢弃等，便于排障）
 *
 * 队列满策略仍为拒收新项；本结构只做累计观测，溢出自然回绕。
 */
typedef struct app_ui_win_manage_drop_stats
{
    uint32_t event_queue_full; /**< 事件 FIFO 满，拒收入队 */
    uint32_t event_ring_dedup; /**< logical_deliver 判定环，丢弃入队 */
    uint32_t deferred_queue_full; /**< 窗口界面变更队列满，拒收 show/close */
} app_ui_win_manage_drop_stats_t;

/**
 * @brief 读取丢弃计数快照
 *
 * @param out 输出；为 NULL 时无操作
 */
void app_ui_win_manage_get_drop_stats(app_ui_win_manage_drop_stats_t* out);

/**
 * @brief 将丢弃计数清零（含事件队列满、窗口界面变更队列满与环检测）
 */
void app_ui_win_manage_reset_drop_stats(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_WIN_MANAGE_EVENT_H */
