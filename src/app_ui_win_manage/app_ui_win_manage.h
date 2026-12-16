/**
 * @file app_ui_win_manage.h
 *
 * @brief 全屏层栈查询与空栈策略；窗口界面变更队列见 deferred.h，事件见 event.h
 */

#ifndef APP_UI_WIN_MANAGE_H
#define APP_UI_WIN_MANAGE_H

// 标准库
#include <stdbool.h>
#include <stddef.h>

// 项目其他头文件
#include "app_ui_win_manage/app_ui_win_manage_deferred.h"
#include "app_ui_win_manage/app_ui_win_manage_event.h"
#include "app_ui_win_registry/app_ui_win_registry_list.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 当前栈中窗口数量
 *
 * @return 栈深度
 */
size_t app_ui_win_manage_get_win_num(void);

/**
 * @brief 层栈最大容量（可同时打开的窗口上限）
 *
 * @return 容量；与是否已创建栈无关
 */
size_t app_ui_win_manage_get_stack_capacity(void);

/**
 * @brief 当前栈顶窗口 ID
 *
 * @return 栈顶 win_id；栈空为 APP_UI_WIN_ID_INVALID
 */
app_ui_win_id_t app_ui_win_manage_get_top_win_id(void);

/**
 * @brief 按栈位查询窗口 ID（0 为栈底 / 根层）
 *
 * @param index_from_bottom 自栈底起的下标，须小于 get_win_num()
 *
 * @return 对应 win_id；越界为 APP_UI_WIN_ID_INVALID
 */
app_ui_win_id_t app_ui_win_manage_get_win_id_at(size_t index_from_bottom);

/**
 * @brief 相对基准窗向上（更近栈顶）第 steps 层的窗口 ID
 *
 * @param win_id 基准窗口；须已在栈中
 * @param steps 向上层数；1 为紧邻上层；0 非法
 *
 * @return 目标 win_id；未打开 / steps 为 0 / 越出栈顶为 APP_UI_WIN_ID_INVALID
 */
app_ui_win_id_t app_ui_win_manage_get_win_id_above(app_ui_win_id_t win_id, size_t steps);

/**
 * @brief 相对基准窗向下（更近栈底）第 steps 层的窗口 ID
 *
 * @param win_id 基准窗口；须已在栈中
 * @param steps 向下层数；1 为紧邻下层；0 非法
 *
 * @return 目标 win_id；未打开 / steps 为 0 / 越出栈底为 APP_UI_WIN_ID_INVALID
 */
app_ui_win_id_t app_ui_win_manage_get_win_id_below(app_ui_win_id_t win_id, size_t steps);

/**
 * @brief 当前栈顶窗口逻辑名
 *
 * @return win_name；栈空或未设名为 NULL
 */
const char* app_ui_win_manage_get_top_win_name(void);

/**
 * @brief 按栈位查询窗口逻辑名（0 为栈底 / 根层）
 *
 * @param index_from_bottom 自栈底起的下标
 *
 * @return win_name；越界或未设名为 NULL
 */
const char* app_ui_win_manage_get_win_name_at(size_t index_from_bottom);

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
 * @brief 设置是否允许 close 到空栈
 *
 * 默认 false：仅剩一层时拒绝 close_top（保留栈底）。
 * 为 true 时可关掉最后一层；空栈后由宿主再 show_win 重建。
 *
 * @param allow 允许空栈 true，禁止 false
 */
void app_ui_win_manage_set_allow_empty_stack(bool allow);

/**
 * @brief 当前是否允许 close 到空栈
 *
 * @return 允许 true，否则 false
 */
bool app_ui_win_manage_get_allow_empty_stack(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_WIN_MANAGE_H */
