/**
 * @file app_ui_win_manage_deferred.h
 *
 * @brief 窗口界面变更队列：show/close 入队，deferred_process 出队 apply
 */

#ifndef APP_UI_WIN_MANAGE_DEFERRED_H
#define APP_UI_WIN_MANAGE_DEFERRED_H

// 标准库
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// 项目其他头文件
#include "app_ui_win_registry/app_ui_win_registry_list.h"

#ifdef __cplusplus
extern "C"
{
#endif

#ifndef APP_UI_WIN_OPEN_ARGS_MAX
#define APP_UI_WIN_OPEN_ARGS_MAX 64U /**< 单次打开参数最大字节数（入队时拷贝） */
#endif

#if APP_UI_WIN_OPEN_ARGS_MAX > 255U
#error APP_UI_WIN_OPEN_ARGS_MAX must be <= 255 (stored as uint8_t)
#endif

/**
 * @brief 释放 show 时浅拷贝所引用的深层资源（勿 free 栈项内 open_args 缓冲本身）
 *
 * @param win_id 窗口 ID
 * @param open_args 参数副本；非 NULL 且 open_args_len > 0
 * @param open_args_len 字节数
 * @param user_data show_win 传入的上下文；可为 NULL
 */
typedef void (*app_ui_win_open_args_release_fn)(app_ui_win_id_t win_id, void* open_args,
                                               size_t open_args_len, void* user_data);

/**
 * @brief 请求显示窗口（入界面变更队列；真正 create/activate/切屏在 deferred_process）
 *
 * 未打开则入队压栈；已打开则入队：覆写栈项内 open_args 并 on_activate（已顶亦同；非顶先抬升）。
 * 宿主须在每次 lv_timer_handler() 之后调用 app_ui_win_manage_deferred_process()。
 * open_args 在入队时浅拷贝；局部结构体可安全传入。不重跑 on_create。
 * release_fn 非 NULL 时：
 * - 返回 true：深层资源交层栈托管（记在本栈项）；覆写成功后释旧参、on_destroy 后释本项参；
 *   apply 入栈失败则由框架释本次新参；
 * - 返回 false（未登记 / 参数非法 / 队列满等）：框架不调用 release_fn，仍归调用方，须自行释放。
 *
 * @param win_id 窗口 ID
 * @param open_args 打开参数；可为 NULL（此时 open_args_len 须为 0）
 * @param open_args_len 参数字节数；须 ≤ APP_UI_WIN_OPEN_ARGS_MAX
 * @param release_fn 深层资源释放；可为 NULL（纯值参或不托管）
 * @param release_user_data 传给 release_fn；可为 NULL
 *
 * @return 接受请求 true；失败 false（框架不释）
 */
bool app_ui_win_manage_show_win(app_ui_win_id_t win_id, const void* open_args,
                                size_t open_args_len,
                                app_ui_win_open_args_release_fn release_fn,
                                void* release_user_data);

/**
 * @brief 请求关闭当前顶层窗口（入界面变更队列；destroy/切屏在 deferred_process）
 *
 * @return 接受请求 true；仅剩一层且未允许空栈、或队列满时 false
 */
bool app_ui_win_manage_close_top_win(void);

/**
 * @brief 仅当指定 ID 为顶层时请求关闭（入队）
 *
 * @param win_id 窗口 ID
 *
 * @return 接受请求 true，非顶层或失败 false
 */
bool app_ui_win_manage_close_top_win_try_id(app_ui_win_id_t win_id);

/**
 * @brief 请求关闭上层直至指定 ID 成为顶层（单条入队，apply 时循环 close）
 *
 * @param win_id 目标窗口 ID
 */
void app_ui_win_manage_close_win_until_top_is(app_ui_win_id_t win_id);

/**
 * @brief 执行窗口界面变更队列中已入队的 show/close（须在 lv_timer_handler 返回后调用）
 *
 * 避免在 LV_EVENT_CLICKED 等同栈路径里 destroy 活动屏再 lv_scr_load。
 */
void app_ui_win_manage_deferred_process(void);

/**
 * @brief 窗口界面变更队列因已满拒收的累计次数
 *
 * 队列未创建时为 0；计数自然回绕为 uint32_t。亦汇总进 drop_stats.deferred_queue_full。
 *
 * @return 溢出次数
 */
uint32_t app_ui_win_manage_deferred_get_overflow_count(void);

/**
 * @brief 将窗口界面变更队列溢出次数清零
 *
 * 不清空队列中待处理请求；亦由 reset_drop_stats 一并清零。
 */
void app_ui_win_manage_deferred_reset_overflow_count(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_WIN_MANAGE_DEFERRED_H */
