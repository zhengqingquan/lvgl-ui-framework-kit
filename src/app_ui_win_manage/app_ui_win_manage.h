/**
 * @file app_ui_win_manage.h
 *
 * @brief 全屏层栈（show/close/nav）；事件 FIFO 见 app_ui_win_manage_event.h
 */

#ifndef APP_UI_WIN_MANAGE_H
#define APP_UI_WIN_MANAGE_H

// 标准库
#include <stdbool.h>
#include <stddef.h>

// 项目其他头文件
#include "app_ui_win_manage/app_ui_win_manage_event.h"
#include "app_ui_win_registry/app_ui_win_registry_list.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 请求显示窗口（入队；真正 create/activate/切屏在 nav_process）
 *
 * 已顶层则立即成功且不入队；已打开则入队提升；否则入队压栈。
 * 宿主须在每次 lv_timer_handler() 之后调用 app_ui_win_manage_nav_process()。
 *
 * @param win_id 窗口 ID
 * @param user_data 传给 on_create 的用户数据
 *
 * @return 接受请求 true，失败 false（未登记 / 队列满等）
 */
bool app_ui_win_manage_show_win(app_ui_win_id_t win_id, void * user_data);

/**
 * @brief 请求关闭当前顶层窗口（入队；destroy/切屏在 nav_process）
 *
 * @return 接受请求 true；仅剩根窗口或队列满时 false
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
void app_ui_win_manage_nav_process(void);

/**
 * @brief 当前栈中窗口数量
 *
 * @return 栈深度
 */
size_t app_ui_win_manage_get_win_num(void);

/**
 * @brief 当前栈顶窗口 ID
 *
 * @return 栈顶 win_id；栈空为 APP_UI_WIN_ID_COUNT
 */
app_ui_win_id_t app_ui_win_manage_get_top_win_id(void);

/**
 * @brief 按栈位查询窗口 ID（0 为栈底 / 根层）
 *
 * @param index_from_bottom 自栈底起的下标，须小于 get_win_num()
 *
 * @return 对应 win_id；越界为 APP_UI_WIN_ID_COUNT
 */
app_ui_win_id_t app_ui_win_manage_get_win_id_at(size_t index_from_bottom);

/**
 * @brief 当前栈顶窗口逻辑名
 *
 * @return win_name；栈空或未设名为 NULL
 */
const char * app_ui_win_manage_get_top_win_name(void);

/**
 * @brief 按栈位查询窗口逻辑名（0 为栈底 / 根层）
 *
 * @param index_from_bottom 自栈底起的下标
 *
 * @return win_name；越界或未设名为 NULL
 */
const char * app_ui_win_manage_get_win_name_at(size_t index_from_bottom);

/**
 * @brief 指定 ID 是否为当前顶层
 *
 * @param win_id 窗口 ID
 *
 * @return 是顶层 true，否则 false
 */
bool app_ui_win_manage_win_is_top(app_ui_win_id_t win_id);

/**
 * @brief 指定 ID 的窗口是否已在栈中
 *
 * @param win_id 窗口 ID
 *
 * @return 已打开 true，否则 false
 */
bool app_ui_win_manage_win_is_open(app_ui_win_id_t win_id);

/**
 * @brief 创建启动根窗口（栈为空时遍历登记表中 win_create_at_boot）
 */
void app_ui_win_manage_create_roots_win(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_WIN_MANAGE_H */
