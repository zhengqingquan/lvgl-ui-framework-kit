/**
 * @file app_ui_win_manage_nav.c
 *
 * @brief 窗口导航队列：show/close 入队，nav_process 出队后调层栈 apply
 */

// 源文件对应的头文件
#include "app_ui_win_manage/app_ui_win_manage_nav.h"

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
	APP_UI_NAV_SHOW = 0,
	APP_UI_NAV_CLOSE_TOP,
	APP_UI_NAV_CLOSE_TRY_ID,
	APP_UI_NAV_CLOSE_UNTIL
} app_ui_nav_op_t;

typedef struct {
	app_ui_nav_op_t op;
	app_ui_win_id_t win_id;
	void * user_data;
} app_ui_nav_req_t;

#ifndef APP_UI_NAV_QUEUE_CAP
#define APP_UI_NAV_QUEUE_CAP 8U
#endif

static jx_queue_t * s_nav_queue;
static bool s_nav_processing;

/**
 * @brief 确保导航队列已创建
 *
 * @return 队列可用 true
 */
static bool win_manage_nav_queue_ensure(void)
{
	if (s_nav_queue != NULL) {
		return true;
	}

	s_nav_queue = jx_queue_create((size_t)APP_UI_NAV_QUEUE_CAP, sizeof(app_ui_nav_req_t));
	if (s_nav_queue == NULL) {
		LV_LOG_WARN("win manage nav: jx_queue_create failed, cap=%u",
			    (unsigned)APP_UI_NAV_QUEUE_CAP);
		return false;
	}

	LV_LOG_USER("win manage nav queue init cap=%u", (unsigned)APP_UI_NAV_QUEUE_CAP);
	return true;
}

/**
 * @brief 导航请求入队
 *
 * @param req 导航请求
 *
 * @return 入队成功 true
 */
static bool win_manage_nav_enqueue(const app_ui_nav_req_t * req)
{
	if (req == NULL) {
		return false;
	}

	if (!win_manage_nav_queue_ensure()) {
		return false;
	}

	if (jx_queue_is_full(s_nav_queue)) {
		app_ui_win_manage_drop_note_nav_queue_full();
		LV_LOG_WARN("win manage nav: queue full, drop op=%u win_id=%u", (unsigned)req->op,
			    (unsigned)req->win_id);
		return false;
	}

	if (!jx_queue_enqueue(s_nav_queue, req)) {
		LV_LOG_WARN("win manage nav: enqueue failed op=%u win_id=%u", (unsigned)req->op,
			    (unsigned)req->win_id);
		return false;
	}

	return true;
}

bool app_ui_win_manage_show_win(app_ui_win_id_t win_id, void * user_data)
{
	app_ui_nav_req_t req;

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

	req.op = APP_UI_NAV_SHOW;
	req.win_id = win_id;
	req.user_data = user_data;
	return win_manage_nav_enqueue(&req);
}

bool app_ui_win_manage_close_top_win(void)
{
	app_ui_nav_req_t req;
	const size_t depth = app_ui_win_manage_get_win_num();

	if (depth == 0U) {
		LV_LOG_WARN("win manage close top: refused, stack empty");
		return false;
	}

	if (depth == 1U && !app_ui_win_manage_get_allow_empty_stack()) {
		LV_LOG_WARN("win manage close top: refused, depth=1 (keep bottom)");
		return false;
	}

	req.op = APP_UI_NAV_CLOSE_TOP;
	req.win_id = APP_UI_WIN_ID_INVALID;
	req.user_data = NULL;
	return win_manage_nav_enqueue(&req);
}

bool app_ui_win_manage_close_top_win_try_id(app_ui_win_id_t win_id)
{
	app_ui_nav_req_t req;
	const size_t depth = app_ui_win_manage_get_win_num();

	if (!app_ui_win_manage_win_is_top(win_id)) {
		LV_LOG_WARN("win manage close try_id: win_id=%u not top", (unsigned)win_id);
		return false;
	}

	if (depth == 1U && !app_ui_win_manage_get_allow_empty_stack()) {
		LV_LOG_WARN("win manage close try_id: refused, depth=1 (keep bottom)");
		return false;
	}

	req.op = APP_UI_NAV_CLOSE_TRY_ID;
	req.win_id = win_id;
	req.user_data = NULL;
	return win_manage_nav_enqueue(&req);
}

void app_ui_win_manage_close_win_until_top_is(app_ui_win_id_t win_id)
{
	app_ui_nav_req_t req;

	if (app_ui_win_registry_find_ops_by_id(win_id) == NULL) {
		LV_LOG_WARN("win manage close until: win_id=%u not registered", (unsigned)win_id);
		return;
	}

	req.op = APP_UI_NAV_CLOSE_UNTIL;
	req.win_id = win_id;
	req.user_data = NULL;
	(void)win_manage_nav_enqueue(&req);
}

void app_ui_win_manage_nav_process(void)
{
	if (s_nav_processing) {
		return;
	}

	s_nav_processing = true;

	while (s_nav_queue != NULL && !jx_queue_is_empty(s_nav_queue)) {
		app_ui_nav_req_t req;

		if (!jx_queue_dequeue(s_nav_queue, (void **)&req)) {
			break;
		}

		switch (req.op) {
		case APP_UI_NAV_SHOW:
			(void)win_manage_show_win_apply(req.win_id, req.user_data);
			break;
		case APP_UI_NAV_CLOSE_TOP:
			(void)win_manage_close_top_win_apply();
			break;
		case APP_UI_NAV_CLOSE_TRY_ID:
			(void)win_manage_close_top_win_try_id_apply(req.win_id);
			break;
		case APP_UI_NAV_CLOSE_UNTIL:
			win_manage_close_win_until_top_is_apply(req.win_id);
			break;
		default:
			LV_LOG_WARN("win manage nav: unknown op=%u", (unsigned)req.op);
			break;
		}
	}

	s_nav_processing = false;
}
