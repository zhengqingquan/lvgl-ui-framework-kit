/**
 * @file app_ui_win_manage.c
 *
 * @brief 窗口层栈管理与延迟导航（show/close）
 */

// 源文件对应的头文件
#include "app_ui_win_manage/app_ui_win_manage.h"

// 标准库
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// 第三方库头文件
#include "lvgl/lvgl.h"

// 项目其他头文件
#include "app_ui_win_registry/app_ui_win_registry.h"
#include "jx_stack.h"

/**
 * @brief 供 event.c 累计导航队列满（实现见 app_ui_win_manage_event.c）
 */
void app_ui_win_manage_drop_note_nav_queue_full(void);

/**
 * @brief 日志用窗口名（未设时为 "?"）
 */
static const char * win_manage_ops_name(const app_ui_win_registry_ops_t * ops)
{
	const char * name = app_ui_win_registry_ops_get_name(ops);

	return name != NULL ? name : "?";
}

/**
 * @brief 日志用：按 id 取名（未设时为 "?"）
 */
static const char * win_manage_id_name(app_ui_win_id_t win_id)
{
	const char * name = app_ui_win_registry_get_name(win_id);

	return name != NULL ? name : "?";
}

#define APP_UI_WIN_LAYER_STACK_CAP 16

/**
 * @brief 全局窗口层级栈（元素为 app_ui_win_id_t，延迟初始化）
 */
static stack_t * s_ui_layer_stack;

/**
 * @brief 确保层栈已初始化（首次使用时创建）
 *
 * @return 栈可用 true，创建失败 false
 */
static bool layer_stack_ensure(void)
{
	if (s_ui_layer_stack != NULL) {
		return true;
	}

	s_ui_layer_stack = stack_create(APP_UI_WIN_LAYER_STACK_CAP, sizeof(app_ui_win_id_t));
	if (s_ui_layer_stack != NULL) {
		LV_LOG_USER("win manage: layer stack created, cap=%u",
			    (unsigned)APP_UI_WIN_LAYER_STACK_CAP);
	} else {
		LV_LOG_WARN("win manage: layer stack create failed, cap=%u",
			    (unsigned)APP_UI_WIN_LAYER_STACK_CAP);
	}
	return s_ui_layer_stack != NULL;
}

/**
 * @brief 获取当前顶层窗口 ops
 *
 * @return 顶层 ops；栈空为 NULL
 */
static const app_ui_win_registry_ops_t * get_top_win_ops(void)
{
	app_ui_win_id_t win_id;

	if (!stack_peek(s_ui_layer_stack, (void **)&win_id)) {
		return NULL;
	}

	return app_ui_win_registry_find_ops_by_id(win_id);
}

/**
 * @brief 在窗口栈中查找 win_id 的索引（自栈底计数）
 *
 * @param win_id 目标窗口 ID
 *
 * @return 索引；未找到为 (size_t)-1
 */
static size_t win_manage_find_stack_index_for_id(app_ui_win_id_t win_id)
{
	size_t d = stack_depth(s_ui_layer_stack);
	size_t i;

	for (i = 0; i < d; ++i) {
		app_ui_win_id_t on_stack;

		if (stack_lookup(s_ui_layer_stack, i, (void **)&on_stack)) {
			if (on_stack == win_id) {
				return i;
			}
		}
	}
	return (size_t)-1;
}

/**
 * @brief 将已打开窗口提升到栈顶并 on_activate
 *
 * @param win_id 目标窗口 ID
 *
 * @return 提升成功 true，否则 false
 */
static bool win_manage_raise_existing_to_top(app_ui_win_id_t win_id)
{
	const size_t d = stack_depth(s_ui_layer_stack);
	size_t i;
	const app_ui_win_registry_ops_t * target;

	target = app_ui_win_registry_find_ops_by_id(win_id);
	if (target == NULL || d < 2U) {
		LV_LOG_WARN("win manage raise: skip, win_id=%u depth=%u", (unsigned)win_id,
			    (unsigned)d);
		return false;
	}

	i = win_manage_find_stack_index_for_id(win_id);
	if (i == (size_t)-1 || i == 0U) {
		LV_LOG_WARN("win manage raise: not found or root, name=%s index=%u",
			    win_manage_ops_name(target), (unsigned)i);
		return false;
	}

	if (i == d - 1U) {
		const app_ui_win_registry_ops_t * o = get_top_win_ops();

		LV_LOG_USER("win manage raise: already below top, re-activate name=%s",
			    win_manage_ops_name(o));
		if (o != NULL && o->on_activate != NULL) {
			LV_LOG_USER("win manage raise: on_activate name=%s", win_manage_ops_name(o));
			o->on_activate();
		}
		return true;
	}

	{
		app_ui_win_id_t top_id;

		if (stack_peek(s_ui_layer_stack, (void **)&top_id)) {
			const app_ui_win_registry_ops_t * const top_o =
				app_ui_win_registry_find_ops_by_id(top_id);

			if (top_o != NULL && top_o->on_deactivate != NULL) {
				LV_LOG_USER("win manage raise: on_deactivate name=%s",
					    win_manage_ops_name(top_o));
				top_o->on_deactivate();
			}
		}
	}

	if (!stack_move_to_top(s_ui_layer_stack, i)) {
		LV_LOG_WARN("win manage raise: stack_move_to_top failed, name=%s index=%u",
			    win_manage_ops_name(target), (unsigned)i);
		return false;
	}

	{
		const app_ui_win_registry_ops_t * o = get_top_win_ops();

		LV_LOG_USER("win manage raise: ok name=%s stack_depth=%u", win_manage_ops_name(o),
			    (unsigned)stack_depth(s_ui_layer_stack));
		if (o != NULL && o->on_activate != NULL) {
			LV_LOG_USER("win manage raise: on_activate name=%s", win_manage_ops_name(o));
			o->on_activate();
		}
	}

	return true;
}

/* ---------- 导航入队：CLICKED 内只排队，timer 返回后 nav_process 再 apply ---------- */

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

#define APP_UI_NAV_QUEUE_CAP 8U

static app_ui_nav_req_t s_nav_q[APP_UI_NAV_QUEUE_CAP];
static size_t s_nav_head;
static size_t s_nav_count;
static bool s_nav_processing;

static bool win_manage_nav_enqueue(const app_ui_nav_req_t * req)
{
	size_t tail;

	if (req == NULL) {
		return false;
	}

	if (s_nav_count >= APP_UI_NAV_QUEUE_CAP) {
		app_ui_win_manage_drop_note_nav_queue_full();
		LV_LOG_WARN("win manage nav: queue full, drop op=%u win_id=%u", (unsigned)req->op,
			    (unsigned)req->win_id);
		return false;
	}

	tail = (s_nav_head + s_nav_count) % APP_UI_NAV_QUEUE_CAP;
	s_nav_q[tail] = *req;
	s_nav_count++;
	return true;
}

static bool win_manage_show_win_apply(app_ui_win_id_t win_id, void * user_data)
{
	const app_ui_win_registry_ops_t * ops = app_ui_win_registry_find_ops_by_id(win_id);

	if (ops == NULL) {
		LV_LOG_WARN("win manage show: win_id=%u not registered", (unsigned)win_id);
		return false;
	}

	if (app_ui_win_manage_win_is_top(win_id)) {
		LV_LOG_USER("win manage show: win_id=%u name=%s already top", (unsigned)win_id,
			    win_manage_id_name(win_id));
		return true;
	}

	if (!layer_stack_ensure()) {
		LV_LOG_WARN("win manage show: layer stack init failed, win_id=%u name=%s",
			    (unsigned)win_id, win_manage_id_name(win_id));
		return false;
	}

	if (app_ui_win_manage_win_is_open(win_id)) {
		LV_LOG_USER("win manage show: win_id=%u name=%s already open, raising",
			    (unsigned)win_id, win_manage_id_name(win_id));
		return win_manage_raise_existing_to_top(win_id);
	}

	if (stack_is_full(s_ui_layer_stack)) {
		LV_LOG_WARN("win manage show: stack full, win_id=%u name=%s depth=%u",
			    (unsigned)win_id, win_manage_id_name(win_id),
			    (unsigned)stack_depth(s_ui_layer_stack));
		return false;
	}

	if (stack_depth(s_ui_layer_stack) > 0U) {
		app_ui_win_id_t prev_id;

		if (stack_peek(s_ui_layer_stack, (void **)&prev_id)) {
			const app_ui_win_registry_ops_t * const prev =
				app_ui_win_registry_find_ops_by_id(prev_id);

			if (prev != NULL && prev->on_deactivate != NULL) {
				LV_LOG_USER("win manage show: on_deactivate name=%s",
					    win_manage_ops_name(prev));
				prev->on_deactivate();
			}
		}
	}

	{
		app_ui_win_id_t push_id = win_id;

		if (!stack_push(s_ui_layer_stack, &push_id)) {
			LV_LOG_WARN("win manage show: stack_push failed, win_id=%u name=%s",
				    (unsigned)win_id, win_manage_id_name(win_id));
			return false;
		}
	}

	LV_LOG_USER("win manage show: win_id=%u name=%s depth=%u user_data=%p", (unsigned)win_id,
		    win_manage_id_name(win_id), (unsigned)stack_depth(s_ui_layer_stack), user_data);

	if (ops->on_create != NULL) {
		LV_LOG_USER("win manage show: on_create name=%s user_data=%p",
			    win_manage_id_name(win_id), user_data);
		ops->on_create(user_data);
	}

	if (ops->on_activate != NULL) {
		LV_LOG_USER("win manage show: on_activate name=%s", win_manage_id_name(win_id));
		ops->on_activate();
	}

	{
		const char * top_name = app_ui_win_manage_get_top_win_name();

		LV_LOG_USER("win manage show: done depth=%u top=%s",
			    (unsigned)stack_depth(s_ui_layer_stack),
			    top_name != NULL ? top_name : "?");
	}

	return true;
}

static bool win_manage_close_top_win_apply(void)
{
	app_ui_win_id_t top_id;
	const app_ui_win_registry_ops_t * top_o;
	const app_ui_win_registry_ops_t * next_o = NULL;

	if (stack_depth(s_ui_layer_stack) <= 1U) {
		LV_LOG_WARN("win manage close top: refused, depth=%u (keep root)",
			    (unsigned)stack_depth(s_ui_layer_stack));
		return false;
	}

	if (!stack_peek(s_ui_layer_stack, (void **)&top_id)) {
		LV_LOG_WARN("win manage close top: stack_peek failed, depth=%u",
			    (unsigned)stack_depth(s_ui_layer_stack));
		return false;
	}

	top_o = app_ui_win_registry_find_ops_by_id(top_id);

	/* 先取下层：必须先 lv_scr_load 再 del 旧活动屏，否则 act_scr=NULL 时切屏可空转 */
	if (stack_depth(s_ui_layer_stack) >= 2U) {
		app_ui_win_id_t next_id;

		if (stack_lookup(s_ui_layer_stack, stack_depth(s_ui_layer_stack) - 2U,
				 (void **)&next_id)) {
			next_o = app_ui_win_registry_find_ops_by_id(next_id);
		}
	}

	LV_LOG_USER("win manage close top: name=%s depth_before=%u", win_manage_ops_name(top_o),
		    (unsigned)stack_depth(s_ui_layer_stack));

	if (top_o != NULL && top_o->on_deactivate != NULL) {
		LV_LOG_USER("win manage close top: on_deactivate name=%s", win_manage_ops_name(top_o));
		top_o->on_deactivate();
	}

	if (next_o != NULL && next_o->on_activate != NULL) {
		LV_LOG_USER("win manage close top: on_activate name=%s (before destroy)",
			    win_manage_ops_name(next_o));
		next_o->on_activate();
	}

	if (top_o != NULL && top_o->on_destroy != NULL) {
		LV_LOG_USER("win manage close top: on_destroy name=%s", win_manage_ops_name(top_o));
		top_o->on_destroy();
	}

	(void)stack_pop(s_ui_layer_stack, (void **)&top_id);

	LV_LOG_USER("win manage close top: done depth=%u top=%s",
		    (unsigned)stack_depth(s_ui_layer_stack), win_manage_ops_name(next_o));

	return true;
}

static bool win_manage_close_top_win_try_id_apply(app_ui_win_id_t win_id)
{
	if (!app_ui_win_manage_win_is_top(win_id)) {
		LV_LOG_WARN("win manage close try_id: win_id=%u not top", (unsigned)win_id);
		return false;
	}
	LV_LOG_USER("win manage close try_id: win_id=%u", (unsigned)win_id);
	return win_manage_close_top_win_apply();
}

static void win_manage_close_win_until_top_is_apply(app_ui_win_id_t win_id)
{
	if (app_ui_win_registry_find_ops_by_id(win_id) == NULL) {
		LV_LOG_WARN("win manage close until: win_id=%u not registered", (unsigned)win_id);
		return;
	}

	LV_LOG_USER("win manage close until: win_id=%u name=%s depth=%u", (unsigned)win_id,
		    win_manage_id_name(win_id), (unsigned)app_ui_win_manage_get_win_num());

	while (app_ui_win_manage_get_win_num() > 1U &&
	       app_ui_win_manage_get_top_win_id() != win_id) {
		if (!win_manage_close_top_win_apply()) {
			break;
		}
	}

	LV_LOG_USER("win manage close until: done win_id=%u name=%s depth=%u", (unsigned)win_id,
		    win_manage_id_name(win_id), (unsigned)app_ui_win_manage_get_win_num());
}

bool app_ui_win_manage_show_win(app_ui_win_id_t win_id, void * user_data)
{
	app_ui_nav_req_t req;

	if (app_ui_win_registry_find_ops_by_id(win_id) == NULL) {
		LV_LOG_WARN("win manage show: win_id=%u not registered", (unsigned)win_id);
		return false;
	}

	if (app_ui_win_manage_win_is_top(win_id)) {
		LV_LOG_USER("win manage show: win_id=%u name=%s already top", (unsigned)win_id,
			    win_manage_id_name(win_id));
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

	if (stack_depth(s_ui_layer_stack) <= 1U) {
		LV_LOG_WARN("win manage close top: refused, depth=%u (keep root)",
			    (unsigned)stack_depth(s_ui_layer_stack));
		return false;
	}

	req.op = APP_UI_NAV_CLOSE_TOP;
	req.win_id = APP_UI_WIN_ID_COUNT;
	req.user_data = NULL;
	return win_manage_nav_enqueue(&req);
}

bool app_ui_win_manage_close_top_win_try_id(app_ui_win_id_t win_id)
{
	app_ui_nav_req_t req;

	if (!app_ui_win_manage_win_is_top(win_id)) {
		LV_LOG_WARN("win manage close try_id: win_id=%u not top", (unsigned)win_id);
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

	while (s_nav_count > 0U) {
		app_ui_nav_req_t req = s_nav_q[s_nav_head];

		s_nav_head = (s_nav_head + 1U) % APP_UI_NAV_QUEUE_CAP;
		s_nav_count--;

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

size_t app_ui_win_manage_get_win_num(void)
{
	return stack_depth(s_ui_layer_stack);
}

app_ui_win_id_t app_ui_win_manage_get_top_win_id(void)
{
	app_ui_win_id_t win_id;

	if (!stack_peek(s_ui_layer_stack, (void **)&win_id)) {
		return APP_UI_WIN_ID_COUNT;
	}

	return win_id;
}

app_ui_win_id_t app_ui_win_manage_get_win_id_at(size_t index_from_bottom)
{
	app_ui_win_id_t win_id;

	if (s_ui_layer_stack == NULL) {
		return APP_UI_WIN_ID_COUNT;
	}

	if (!stack_lookup(s_ui_layer_stack, index_from_bottom, (void **)&win_id)) {
		return APP_UI_WIN_ID_COUNT;
	}

	return win_id;
}

const char * app_ui_win_manage_get_top_win_name(void)
{
	return app_ui_win_registry_ops_get_name(get_top_win_ops());
}

const char * app_ui_win_manage_get_win_name_at(size_t index_from_bottom)
{
	app_ui_win_id_t win_id = app_ui_win_manage_get_win_id_at(index_from_bottom);

	if (win_id >= APP_UI_WIN_ID_COUNT) {
		return NULL;
	}

	return app_ui_win_registry_get_name(win_id);
}

bool app_ui_win_manage_win_is_top(app_ui_win_id_t win_id)
{
	return win_id < APP_UI_WIN_ID_COUNT && app_ui_win_manage_get_top_win_id() == win_id;
}

bool app_ui_win_manage_win_is_open(app_ui_win_id_t win_id)
{
	if (win_id >= APP_UI_WIN_ID_COUNT || s_ui_layer_stack == NULL) {
		return false;
	}

	return win_manage_find_stack_index_for_id(win_id) != (size_t)-1;
}

void app_ui_win_manage_create_roots_win(void)
{
	unsigned i;

	for (i = 0; i < (unsigned)APP_UI_WIN_ID_COUNT; ++i) {
		app_ui_win_id_t win_id = (app_ui_win_id_t)i;
		const app_ui_win_registry_ops_t * o = app_ui_win_registry_find_ops_by_id(win_id);

		if (o != NULL && o->win_create_at_boot && stack_depth(s_ui_layer_stack) == 0U) {
			LV_LOG_USER("win manage create roots: win_id=%u name=%s", (unsigned)win_id,
				    win_manage_id_name(win_id));
			/* 启动时尚无主循环：同步 apply，不走入队 */
			(void)win_manage_show_win_apply(win_id, o->win_boot_user_data);
			break;
		}
	}
}
