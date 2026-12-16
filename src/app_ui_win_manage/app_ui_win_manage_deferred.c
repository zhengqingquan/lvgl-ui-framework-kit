/**
 * @file app_ui_win_manage_deferred.c
 *
 * @brief 窗口推迟改栈队列：show/close 入队，deferred_process 出队后调层栈 apply
 */

// 源文件对应的头文件
#include "app_ui_win_manage/app_ui_win_manage_deferred.h"

// 标准库
#include <stddef.h>

// 第三方库头文件
#include "lvgl/lvgl.h"

// 项目其他头文件
#include "app_ui_win_manage/app_ui_win_manage.h"
#include "app_ui_win_registry/app_ui_win_registry.h"
#include "jx_queue.h"

/* 层栈 apply：定义在 app_ui_win_manage.c */
bool win_manage_show_win_apply(app_ui_win_id_t win_id, void * user_data);
bool win_manage_close_top_win_apply(void);
bool win_manage_close_top_win_try_id_apply(app_ui_win_id_t win_id);
void win_manage_close_win_until_top_is_apply(app_ui_win_id_t win_id);

typedef enum {
	APP_UI_DEFERRED_SHOW = 0,
	APP_UI_DEFERRED_CLOSE_TOP,
	APP_UI_DEFERRED_CLOSE_TRY_ID,
	APP_UI_DEFERRED_CLOSE_UNTIL
} app_ui_deferred_op_t;

typedef struct {
	app_ui_deferred_op_t op;
	app_ui_win_id_t win_id;
	void * user_data;
} app_ui_deferred_req_t;

#ifndef APP_UI_DEFERRED_QUEUE_CAP
#define APP_UI_DEFERRED_QUEUE_CAP 8U
#endif

static jx_queue_t * s_deferred_queue;
static bool s_deferred_processing;

/**
 * @brief 确保推迟改栈队列已创建
 *
 * @return 队列可用 true
 */
static bool win_manage_deferred_queue_ensure(void)
{
	if (s_deferred_queue != NULL) {
		return true;
	}

	s_deferred_queue =
		jx_queue_create((size_t)APP_UI_DEFERRED_QUEUE_CAP, sizeof(app_ui_deferred_req_t));
	if (s_deferred_queue == NULL) {
		LV_LOG_WARN("win manage deferred: jx_queue_create failed, cap=%u",
			    (unsigned)APP_UI_DEFERRED_QUEUE_CAP);
		return false;
	}

	LV_LOG_USER("win manage deferred queue init cap=%u",
		    (unsigned)APP_UI_DEFERRED_QUEUE_CAP);
	return true;
}

/**
 * @brief 推迟改栈请求入队
 *
 * @param req 请求
 *
 * @return 入队成功 true
 */
static bool win_manage_deferred_enqueue(const app_ui_deferred_req_t * req)
{
	if (req == NULL) {
		return false;
	}

	if (!win_manage_deferred_queue_ensure()) {
		return false;
	}

	if (!jx_queue_enqueue(s_deferred_queue, req)) {
		LV_LOG_WARN("win manage deferred: queue full, drop op=%u win_id=%u overflows=%u",
			    (unsigned)req->op, (unsigned)req->win_id,
			    (unsigned)jx_queue_get_overflow_count(s_deferred_queue));
		return false;
	}

	return true;
}

/**
 * @brief 推迟改栈队列溢出次数（供 drop_stats 汇总）
 *
 * @return jx_queue 溢出计数
 */
uint32_t win_manage_deferred_get_overflow_count(void)
{
	return jx_queue_get_overflow_count(s_deferred_queue);
}

/**
 * @brief 清零推迟改栈队列溢出次数
 */
void win_manage_deferred_reset_overflow_count(void)
{
	jx_queue_reset_overflow_count(s_deferred_queue);
}

bool app_ui_win_manage_show_win(app_ui_win_id_t win_id, void * user_data)
{
	app_ui_deferred_req_t req;

	if (app_ui_win_registry_find_ops_by_id(win_id) == NULL) {
		LV_LOG_WARN("win manage show: win_id=%u not registered", (unsigned)win_id);
		return false;
	}

	if (app_ui_win_manage_win_is_top(win_id)) {
		const char * name = app_ui_win_manage_get_top_win_name();

		LV_LOG_USER("win manage show: win_id=%u name=%s already top", (unsigned)win_id,
			    name != NULL ? name : "?");
		return true;
	}

	req.op = APP_UI_DEFERRED_SHOW;
	req.win_id = win_id;
	req.user_data = user_data;
	return win_manage_deferred_enqueue(&req);
}

bool app_ui_win_manage_close_top_win(void)
{
	app_ui_deferred_req_t req;
	const size_t depth = app_ui_win_manage_get_win_num();

	if (depth == 0U) {
		LV_LOG_WARN("win manage close top: refused, stack empty");
		return false;
	}

	if (depth == 1U && !app_ui_win_manage_get_allow_empty_stack()) {
		LV_LOG_WARN("win manage close top: refused, depth=1 (keep bottom)");
		return false;
	}

	req.op = APP_UI_DEFERRED_CLOSE_TOP;
	req.win_id = APP_UI_WIN_ID_INVALID;
	req.user_data = NULL;
	return win_manage_deferred_enqueue(&req);
}

bool app_ui_win_manage_close_top_win_try_id(app_ui_win_id_t win_id)
{
	app_ui_deferred_req_t req;
	const size_t depth = app_ui_win_manage_get_win_num();

	if (!app_ui_win_manage_win_is_top(win_id)) {
		LV_LOG_WARN("win manage close try_id: win_id=%u not top", (unsigned)win_id);
		return false;
	}

	if (depth == 1U && !app_ui_win_manage_get_allow_empty_stack()) {
		LV_LOG_WARN("win manage close try_id: refused, depth=1 (keep bottom)");
		return false;
	}

	req.op = APP_UI_DEFERRED_CLOSE_TRY_ID;
	req.win_id = win_id;
	req.user_data = NULL;
	return win_manage_deferred_enqueue(&req);
}

void app_ui_win_manage_close_win_until_top_is(app_ui_win_id_t win_id)
{
	app_ui_deferred_req_t req;

	if (app_ui_win_registry_find_ops_by_id(win_id) == NULL) {
		LV_LOG_WARN("win manage close until: win_id=%u not registered", (unsigned)win_id);
		return;
	}

	req.op = APP_UI_DEFERRED_CLOSE_UNTIL;
	req.win_id = win_id;
	req.user_data = NULL;
	(void)win_manage_deferred_enqueue(&req);
}

void app_ui_win_manage_deferred_process(void)
{
	if (s_deferred_processing) {
		return;
	}

	s_deferred_processing = true;

	while (s_deferred_queue != NULL && !jx_queue_is_empty(s_deferred_queue)) {
		app_ui_deferred_req_t req;

		if (!jx_queue_dequeue(s_deferred_queue, (void **)&req)) {
			break;
		}

		switch (req.op) {
		case APP_UI_DEFERRED_SHOW:
			(void)win_manage_show_win_apply(req.win_id, req.user_data);
			break;
		case APP_UI_DEFERRED_CLOSE_TOP:
			(void)win_manage_close_top_win_apply();
			break;
		case APP_UI_DEFERRED_CLOSE_TRY_ID:
			(void)win_manage_close_top_win_try_id_apply(req.win_id);
			break;
		case APP_UI_DEFERRED_CLOSE_UNTIL:
			win_manage_close_win_until_top_is_apply(req.win_id);
			break;
		default:
			LV_LOG_WARN("win manage deferred: unknown op=%u", (unsigned)req.op);
			break;
		}
	}

	s_deferred_processing = false;
}
