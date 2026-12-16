/**
 * @file app_ui_win_manage.h
 *
 * @brief 全屏层栈与窗口事件 FIFO 队列（复用 jx_queue）
 */

#ifndef APP_UI_WIN_MANAGE_H
#define APP_UI_WIN_MANAGE_H

// 标准库
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// 项目其他头文件
#include "app_ui_event/app_ui_event.h"
#include "app_ui_win_registry/app_ui_win_registry.h"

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
 * @return 栈顶 win_id；栈空或无法反查为 APP_UI_WIN_ID_COUNT
 */
app_ui_win_id_t app_ui_win_manage_get_top_win_id(void);

/**
 * @brief 按栈位查询窗口 ID（0 为栈底 / 根层）
 *
 * @param index_from_bottom 自栈底起的下标，须小于 get_win_num()
 *
 * @return 对应 win_id；越界或无法反查为 APP_UI_WIN_ID_COUNT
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
	uint32_t event_queue_full;	/**< 事件 FIFO 满，拒收入队 */
	uint32_t event_ring_dedup;	/**< logical_deliver 判定环，丢弃入队 */
	uint32_t nav_queue_full;	/**< 导航队列满，拒收 show/close */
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

#endif /* APP_UI_WIN_MANAGE_H */
