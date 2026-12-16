/**
 * @file app_ui_win_manage_deferred.h
 *
 * @brief 窗口推迟改栈：show/close 入队与 deferred_process
 */

#ifndef APP_UI_WIN_MANAGE_DEFERRED_H
#define APP_UI_WIN_MANAGE_DEFERRED_H

// 标准库
#include <stdbool.h>
#include <stddef.h>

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
 * @brief 请求显示窗口（入队；真正 create/activate/切屏在 deferred_process）
 *
 * 已顶层则立即成功且不入队；已打开则入队提升；否则入队压栈。
 * 宿主须在每次 lv_timer_handler() 之后调用 app_ui_win_manage_deferred_process()。
 * open_args 在入队时拷贝；局部结构体可安全传入。已打开仅提升时忽略新参数（仍用首次副本）。
 *
 * @param win_id 窗口 ID
 * @param open_args 打开参数；可为 NULL（此时 open_args_len 须为 0）
 * @param open_args_len 参数字节数；须 ≤ APP_UI_WIN_OPEN_ARGS_MAX
 *
 * @return 接受请求 true，失败 false（未登记 / 参数非法 / 队列满等）
 */
bool app_ui_win_manage_show_win(app_ui_win_id_t win_id, const void* open_args,
                                size_t open_args_len);

/**
 * @brief 请求关闭当前顶层窗口（入队；destroy/切屏在 deferred_process）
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
 * @brief 执行已入队的 show/close（须在 lv_timer_handler 返回后调用）
 *
 * 避免在 LV_EVENT_CLICKED 等同栈路径里 destroy 活动屏再 lv_scr_load。
 */
void app_ui_win_manage_deferred_process(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_WIN_MANAGE_DEFERRED_H */
