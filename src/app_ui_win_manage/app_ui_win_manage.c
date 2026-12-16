/**
 * @file app_ui_win_manage.c
 *
 * @brief 窗口层栈管理、显示/关闭与事件 FIFO 分发
 */

// 源文件对应的头文件
#include "app_ui_win_manage/app_ui_win_manage.h"

// 标准库
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// 第三方库头文件
#include "lvgl/lvgl.h"

// 项目其他头文件
#include "app_ui_event/app_ui_event.h"
#include "app_ui_keys/app_ui_keys.h"
#include "app_ui_win_registry/app_ui_win_registry.h"
#include "app_ui_logical_deliver_stack/app_ui_logical_deliver_stack.h"
#include "jx_queue.h"
#include "jx_stack.h"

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

// 窗口层级栈的最大容量，最多支持 16 层窗口嵌套
#define APP_UI_WIN_LAYER_STACK_CAP 16

/**
 * @brief 全局窗口层级栈（延迟初始化）
 */
static stack_t * s_ui_layer_stack;

/**
 * @brief 确保层栈已初始化（首次使用时创建）
 *
 * @return 栈可用 true，创建失败 false
 */
static bool layer_stack_ensure(void)
{
    if (s_ui_layer_stack != NULL)
    {
        return true;
    }

    s_ui_layer_stack = stack_create(APP_UI_WIN_LAYER_STACK_CAP, sizeof(void *));
    if (s_ui_layer_stack != NULL)
    {
        LV_LOG_USER("win manage: layer stack created, cap=%u", (unsigned)APP_UI_WIN_LAYER_STACK_CAP);
    }
    else
    {
        LV_LOG_WARN("win manage: layer stack create failed, cap=%u", (unsigned)APP_UI_WIN_LAYER_STACK_CAP);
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
    void * raw;

    if (!stack_peek(s_ui_layer_stack, &raw))
    {
        return NULL;
    }

    return (const app_ui_win_registry_ops_t *)raw;
}

/**
 * @brief 由 ops 指针反查 win_id（用于日志与逻辑投递栈）
 *
 * @param ops 窗口 ops
 *
 * @return 对应 win_id；未找到为 APP_UI_WIN_ID_COUNT
 */
static app_ui_win_id_t win_manage_ops_to_win_id(const app_ui_win_registry_ops_t * ops)
{
    unsigned i;

    if (ops == NULL)
    {
        return APP_UI_WIN_ID_COUNT;
    }

    for (i = 0; i < (unsigned)APP_UI_WIN_ID_COUNT; ++i)
    {
        if (app_ui_win_registry_find_ops_by_id((app_ui_win_id_t)i) == ops)
        {
            return (app_ui_win_id_t)i;
        }
    }

    return APP_UI_WIN_ID_COUNT;
}

/**
 * @brief 向单层投递事件（经 logical_deliver_stack 防重入）
 *
 * @param o 目标层 ops
 * @param e 事件载荷
 *
 * @return on_event 返回 true 表示已处理
 */
static bool win_manage_deliver_to_ops(const app_ui_win_registry_ops_t * o, const app_ui_event_t * e)
{
    app_ui_win_id_t win_id;
    bool handled;

    if (o == NULL || e == NULL || o->on_event == NULL)
    {
        return false;
    }

    win_id = win_manage_ops_to_win_id(o);
    if (!app_ui_logical_deliver_stack_enter(win_id, e))
    {
        LV_LOG_WARN("win manage event: logical deliver enter failed name=%s win_id=%u",
                    win_manage_ops_name(o), (unsigned)win_id);
        return false;
    }

    handled = o->on_event(e);

    app_ui_logical_deliver_stack_leave();

    return handled;
}

/**
 * @brief 在窗口栈中查找 ops 的索引（自栈顶计数）
 *
 * @param target_ops 目标窗口 ops
 *
 * @return 索引；未找到为 (size_t)-1
 */
static size_t win_manage_find_stack_index_for_ops(const app_ui_win_registry_ops_t * target_ops)
{
    size_t d = stack_depth(s_ui_layer_stack);
    size_t i;

    for (i = 0; i < d; ++i)
    {
        void * p;

        if (stack_lookup(s_ui_layer_stack, i, &p))
        {
            const app_ui_win_registry_ops_t * o = (const app_ui_win_registry_ops_t *)p;

            if (o == target_ops)
            {
                return i;
            }
        }
    }
    return (size_t)-1;
}

/**
 * @brief 将已打开窗口提升到栈顶并 on_activate
 *
 * @param target 目标窗口 ops
 *
 * @return 提升成功 true，否则 false
 */
static bool win_manage_raise_existing_to_top(const app_ui_win_registry_ops_t * target)
{
    const size_t d = stack_depth(s_ui_layer_stack);
    size_t i;

    if (target == NULL || d < 2U)
    {
        LV_LOG_WARN("win manage raise: skip, target=%p depth=%u", (const void *)target, (unsigned)d);
        return false;
    }

    i = win_manage_find_stack_index_for_ops(target);
    if (i == (size_t)-1 || i == 0U)
    {
        LV_LOG_WARN("win manage raise: not found or root, name=%s index=%u",
                    win_manage_ops_name(target), (unsigned)i);
        return false;
    }

    if (i == d - 1U)
    {
        const app_ui_win_registry_ops_t * o = get_top_win_ops();

        LV_LOG_USER("win manage raise: already below top, re-activate name=%s", win_manage_ops_name(o));
        if (o != NULL && o->on_activate != NULL)
        {
            LV_LOG_USER("win manage raise: on_activate name=%s", win_manage_ops_name(o));
            o->on_activate();
        }
        return true;
    }

    {
        void * top_p;

        if (stack_peek(s_ui_layer_stack, &top_p))
        {
            const app_ui_win_registry_ops_t * const top_o = (const app_ui_win_registry_ops_t *)top_p;

            if (top_o != NULL && top_o->on_deactivate != NULL)
            {
                LV_LOG_USER("win manage raise: on_deactivate name=%s", win_manage_ops_name(top_o));
                top_o->on_deactivate();
            }
        }
    }

    if (!stack_move_to_top(s_ui_layer_stack, i))
    {
        LV_LOG_WARN("win manage raise: stack_move_to_top failed, name=%s index=%u",
                    win_manage_ops_name(target), (unsigned)i);
        return false;
    }

    {
        const app_ui_win_registry_ops_t * o = get_top_win_ops();

        LV_LOG_USER("win manage raise: ok name=%s stack_depth=%u",
                    win_manage_ops_name(o), (unsigned)stack_depth(s_ui_layer_stack));
        if (o != NULL && o->on_activate != NULL)
        {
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

static app_ui_win_manage_drop_stats_t s_drop_stats;

static bool win_manage_nav_enqueue(const app_ui_nav_req_t * req)
{
    size_t tail;

    if (req == NULL)
    {
        return false;
    }

    if (s_nav_count >= APP_UI_NAV_QUEUE_CAP)
    {
        s_drop_stats.nav_queue_full++;
        LV_LOG_WARN("win manage nav: queue full, drop op=%u win_id=%u",
                    (unsigned)req->op, (unsigned)req->win_id);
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

    if (ops == NULL)
    {
        LV_LOG_WARN("win manage show: win_id=%u not registered", (unsigned)win_id);
        return false;
    }

    if (app_ui_win_manage_win_is_top(win_id))
    {
        LV_LOG_USER("win manage show: win_id=%u name=%s already top",
                    (unsigned)win_id, win_manage_id_name(win_id));
        return true;
    }

    if (!layer_stack_ensure())
    {
        LV_LOG_WARN("win manage show: layer stack init failed, win_id=%u name=%s",
                    (unsigned)win_id, win_manage_id_name(win_id));
        return false;
    }

    if (app_ui_win_manage_win_is_open(win_id))
    {
        LV_LOG_USER("win manage show: win_id=%u name=%s already open, raising",
                    (unsigned)win_id, win_manage_id_name(win_id));
        return win_manage_raise_existing_to_top(ops);
    }

    if (stack_is_full(s_ui_layer_stack))
    {
        LV_LOG_WARN("win manage show: stack full, win_id=%u name=%s depth=%u",
                    (unsigned)win_id, win_manage_id_name(win_id),
                    (unsigned)stack_depth(s_ui_layer_stack));
        return false;
    }

    if (stack_depth(s_ui_layer_stack) > 0U)
    {
        void * prev_p;

        if (stack_peek(s_ui_layer_stack, &prev_p))
        {
            const app_ui_win_registry_ops_t * const prev = (const app_ui_win_registry_ops_t *)prev_p;

            if (prev != NULL && prev->on_deactivate != NULL)
            {
                LV_LOG_USER("win manage show: on_deactivate name=%s", win_manage_ops_name(prev));
                prev->on_deactivate();
            }
        }
    }

    {
        const app_ui_win_registry_ops_t * push_ops = ops;

        if (!stack_push(s_ui_layer_stack, &push_ops))
        {
            LV_LOG_WARN("win manage show: stack_push failed, win_id=%u name=%s",
                        (unsigned)win_id, win_manage_id_name(win_id));
            return false;
        }
    }

    LV_LOG_USER("win manage show: win_id=%u name=%s depth=%u user_data=%p",
                (unsigned)win_id, win_manage_id_name(win_id),
                (unsigned)stack_depth(s_ui_layer_stack), user_data);

    if (ops->on_create != NULL)
    {
        LV_LOG_USER("win manage show: on_create name=%s user_data=%p",
                    win_manage_id_name(win_id), user_data);
        ops->on_create(user_data);
    }

    if (ops->on_activate != NULL)
    {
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
    void * top_p;
    const app_ui_win_registry_ops_t * top_o;
    const app_ui_win_registry_ops_t * next_o = NULL;

    if (stack_depth(s_ui_layer_stack) <= 1U)
    {
        LV_LOG_WARN("win manage close top: refused, depth=%u (keep root)",
                    (unsigned)stack_depth(s_ui_layer_stack));
        return false;
    }

    if (!stack_peek(s_ui_layer_stack, &top_p))
    {
        LV_LOG_WARN("win manage close top: stack_peek failed, depth=%u",
                    (unsigned)stack_depth(s_ui_layer_stack));
        return false;
    }

    top_o = (const app_ui_win_registry_ops_t *)top_p;

    /* 先取下层：必须先 lv_scr_load 再 del 旧活动屏，否则 act_scr=NULL 时切屏可空转 */
    if (stack_depth(s_ui_layer_stack) >= 2U)
    {
        void * next_p;

        if (stack_lookup(s_ui_layer_stack, stack_depth(s_ui_layer_stack) - 2U, &next_p))
        {
            next_o = (const app_ui_win_registry_ops_t *)next_p;
        }
    }

    LV_LOG_USER("win manage close top: name=%s depth_before=%u",
                win_manage_ops_name(top_o), (unsigned)stack_depth(s_ui_layer_stack));

    if (top_o != NULL && top_o->on_deactivate != NULL)
    {
        LV_LOG_USER("win manage close top: on_deactivate name=%s", win_manage_ops_name(top_o));
        top_o->on_deactivate();
    }

    if (next_o != NULL && next_o->on_activate != NULL)
    {
        LV_LOG_USER("win manage close top: on_activate name=%s (before destroy)",
                    win_manage_ops_name(next_o));
        next_o->on_activate();
    }

    if (top_o != NULL && top_o->on_destroy != NULL)
    {
        LV_LOG_USER("win manage close top: on_destroy name=%s", win_manage_ops_name(top_o));
        top_o->on_destroy();
    }

    (void)stack_pop(s_ui_layer_stack, &top_p);

    app_ui_keys_route_refocus();

    LV_LOG_USER("win manage close top: done depth=%u top=%s",
                (unsigned)stack_depth(s_ui_layer_stack), win_manage_ops_name(next_o));

    return true;
}

static bool win_manage_close_top_win_try_id_apply(app_ui_win_id_t win_id)
{
    if (!app_ui_win_manage_win_is_top(win_id))
    {
        LV_LOG_WARN("win manage close try_id: win_id=%u not top", (unsigned)win_id);
        return false;
    }
    LV_LOG_USER("win manage close try_id: win_id=%u", (unsigned)win_id);
    return win_manage_close_top_win_apply();
}

static void win_manage_close_win_until_top_is_apply(app_ui_win_id_t win_id)
{
    const app_ui_win_registry_ops_t * ops = app_ui_win_registry_find_ops_by_id(win_id);

    if (ops == NULL)
    {
        LV_LOG_WARN("win manage close until: win_id=%u not registered", (unsigned)win_id);
        return;
    }

    LV_LOG_USER("win manage close until: win_id=%u name=%s depth=%u",
                (unsigned)win_id, win_manage_id_name(win_id),
                (unsigned)app_ui_win_manage_get_win_num());

    while (app_ui_win_manage_get_win_num() > 1U && get_top_win_ops() != ops)
    {
        if (!win_manage_close_top_win_apply())
        {
            break;
        }
    }

    LV_LOG_USER("win manage close until: done win_id=%u name=%s depth=%u",
                (unsigned)win_id, win_manage_id_name(win_id),
                (unsigned)app_ui_win_manage_get_win_num());
}

bool app_ui_win_manage_show_win(app_ui_win_id_t win_id, void * user_data)
{
    app_ui_nav_req_t req;

    if (app_ui_win_registry_find_ops_by_id(win_id) == NULL)
    {
        LV_LOG_WARN("win manage show: win_id=%u not registered", (unsigned)win_id);
        return false;
    }

    if (app_ui_win_manage_win_is_top(win_id))
    {
        LV_LOG_USER("win manage show: win_id=%u name=%s already top",
                    (unsigned)win_id, win_manage_id_name(win_id));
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

    if (stack_depth(s_ui_layer_stack) <= 1U)
    {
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

    if (!app_ui_win_manage_win_is_top(win_id))
    {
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

    if (app_ui_win_registry_find_ops_by_id(win_id) == NULL)
    {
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
    if (s_nav_processing)
    {
        return;
    }

    s_nav_processing = true;

    if (s_nav_count > 0U)
    {

        while (s_nav_count > 0U)
        {
            app_ui_nav_req_t req = s_nav_q[s_nav_head];

            s_nav_head = (s_nav_head + 1U) % APP_UI_NAV_QUEUE_CAP;
            s_nav_count--;


            switch (req.op)
            {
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

    }

    s_nav_processing = false;
}

size_t app_ui_win_manage_get_win_num(void)
{
    return stack_depth(s_ui_layer_stack);
}

app_ui_win_id_t app_ui_win_manage_get_top_win_id(void)
{
    return win_manage_ops_to_win_id(get_top_win_ops());
}

app_ui_win_id_t app_ui_win_manage_get_win_id_at(size_t index_from_bottom)
{
    void * raw;

    if (s_ui_layer_stack == NULL)
    {
        return APP_UI_WIN_ID_COUNT;
    }

    if (!stack_lookup(s_ui_layer_stack, index_from_bottom, &raw))
    {
        return APP_UI_WIN_ID_COUNT;
    }

    return win_manage_ops_to_win_id((const app_ui_win_registry_ops_t *)raw);
}

const char * app_ui_win_manage_get_top_win_name(void)
{
    return app_ui_win_registry_ops_get_name(get_top_win_ops());
}

const char * app_ui_win_manage_get_win_name_at(size_t index_from_bottom)
{
    void * raw;

    if (s_ui_layer_stack == NULL)
    {
        return NULL;
    }

    if (!stack_lookup(s_ui_layer_stack, index_from_bottom, &raw))
    {
        return NULL;
    }

    return app_ui_win_registry_ops_get_name((const app_ui_win_registry_ops_t *)raw);
}

bool app_ui_win_manage_win_is_top(app_ui_win_id_t win_id)
{
    const app_ui_win_registry_ops_t * ops = app_ui_win_registry_find_ops_by_id(win_id);

    return ops != NULL && get_top_win_ops() == ops;
}

bool app_ui_win_manage_win_is_open(app_ui_win_id_t win_id)
{
    const app_ui_win_registry_ops_t * const target = app_ui_win_registry_find_ops_by_id(win_id);

    if (target == NULL)
    {
        return false;
    }

    return win_manage_find_stack_index_for_ops(target) != (size_t)-1;
}

void app_ui_win_manage_create_roots_win(void)
{
    for (unsigned i = 0; i < (unsigned)APP_UI_WIN_ID_COUNT; ++i)
    {
        app_ui_win_id_t win_id = (app_ui_win_id_t)i;
        const app_ui_win_registry_ops_t * o = app_ui_win_registry_find_ops_by_id(win_id);

        if (o != NULL && o->win_create_at_boot && stack_depth(s_ui_layer_stack) == 0U)
        {
            LV_LOG_USER("win manage create roots: win_id=%u name=%s",
                        (unsigned)win_id, win_manage_id_name(win_id));
            /* 启动时尚无主循环：同步 apply，不走入队 */
            (void)win_manage_show_win_apply(win_id, o->win_boot_user_data);
            break;
        }
    }
}

/**
 * @brief 事件分发前获取栈深度，失败返回 0
 *
 * @param e 事件载荷（仅用于 NULL 检查）
 *
 * @return 栈深度
 */
static size_t win_manage_event_stack_depth_or_zero(const app_ui_event_t * e)
{
    if (e == NULL)
    {
        return 0U;
    }

    if (s_ui_layer_stack == NULL && !layer_stack_ensure())
    {
        return 0U;
    }

    return stack_depth(s_ui_layer_stack);
}

/* ----- 事件队列（原 app_event_bus 合并） ----- */

#ifndef APP_UI_EVENT_QUEUE_CAP
#define APP_UI_EVENT_QUEUE_CAP 48U
#endif

#if !defined(APP_UI_EVENT_NO_MUTEX)
#define APP_UI_EVENT_USE_MUTEX 1
// 操作系统/系统头文件
#include <pthread.h>
#endif

/**
 * @brief 内部事件路由种类（仅本文件，不入头文件）
 */
enum win_manage_evt_kind {
	WIN_MANAGE_EVT_TOP_DOWN = 0,	/**< 自栈顶向栈底 */
	WIN_MANAGE_EVT_TOP,		/**< 仅栈顶 */
	WIN_MANAGE_EVT_WIN,		/**< 指定 win_id */
	WIN_MANAGE_EVT_BROADCAST,	/**< 栈内广播 */
};

typedef enum win_manage_evt_kind win_manage_evt_kind_t;

/**
 * @brief 入队消息：事件载荷 + 路由种类 + 目标 win_id
 */
typedef struct win_manage_evt_msg {
	app_ui_event_t ev;		/**< 事件副本 */
	win_manage_evt_kind_t kind;	/**< 分发路由 */
	app_ui_win_id_t win_id;		/**< WIN 路由时的目标 ID */
} win_manage_evt_msg_t;

static bool win_manage_evt_run_top_down(const app_ui_event_t * e, app_ui_win_id_t win_id);
static bool win_manage_evt_run_top(const app_ui_event_t * e, app_ui_win_id_t win_id);
static bool win_manage_evt_run_win(const app_ui_event_t * e, app_ui_win_id_t win_id);
static bool win_manage_evt_run_broadcast_all(const app_ui_event_t * e,
                                             app_ui_win_id_t win_id);

/**
 * @brief 路由种类名称（日志用）
 *
 * @param kind 路由枚举
 *
 * @return 静态字符串
 */
static const char * win_manage_evt_kind_name(win_manage_evt_kind_t kind)
{
    switch (kind)
    {
        case WIN_MANAGE_EVT_TOP_DOWN:
            return "top_down";
        case WIN_MANAGE_EVT_TOP:
            return "top";
        case WIN_MANAGE_EVT_WIN:
            return "win";
        case WIN_MANAGE_EVT_BROADCAST:
            return "broadcast";
        default:
            return "?";
    }
}

/**
 * @brief 事件 FIFO 队列
 */
static jx_queue_t * s_evt_queue;

#if defined(APP_UI_EVENT_USE_MUTEX)
static pthread_mutex_t s_evt_mutex;
static bool s_evt_mutex_ready;
#endif

#if defined(APP_UI_EVENT_USE_MUTEX)
/**
 * @brief 创建事件队列互斥锁
 *
 * @return 成功 true
 */
static bool win_manage_evt_mutex_create(void)
{
    pthread_mutexattr_t attr;
    int rc;

    if (s_evt_mutex_ready)
    {
        return true;
    }

    rc = pthread_mutexattr_init(&attr);
    if (rc != 0)
    {
        LV_LOG_WARN("win manage event: mutexattr_init failed rc=%d", rc);
        return false;
    }

#if defined(PTHREAD_MUTEX_ERRORCHECK)
    rc = pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
#elif defined(PTHREAD_MUTEX_ERRORCHECK_NP)
    rc = pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK_NP);
#else
    rc = pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_NORMAL);
#endif
    if (rc != 0)
    {
        (void)pthread_mutexattr_destroy(&attr);
        LV_LOG_WARN("win manage event: mutexattr_settype failed rc=%d", rc);
        return false;
    }

    rc = pthread_mutex_init(&s_evt_mutex, &attr);
    (void)pthread_mutexattr_destroy(&attr);
    if (rc != 0)
    {
        LV_LOG_WARN("win manage event: mutex_init failed rc=%d", rc);
        return false;
    }

    s_evt_mutex_ready = true;
    return true;
}

/**
 * @brief 销毁事件队列互斥锁
 */
static void win_manage_evt_mutex_destroy(void)
{
    if (!s_evt_mutex_ready)
    {
        return;
    }

    (void)pthread_mutex_destroy(&s_evt_mutex);
    s_evt_mutex_ready = false;
}
#endif

/**
 * @brief 加锁事件队列
 *
 * @return 成功 true
 */
static bool win_manage_evt_lock(void)
{
#if defined(APP_UI_EVENT_USE_MUTEX)
    int rc;

    if (!s_evt_mutex_ready)
    {
        return false;
    }

    rc = pthread_mutex_lock(&s_evt_mutex);
    if (rc == EDEADLK)
    {
        LV_LOG_ERROR("win manage event: reentrant lock detected");
        return false;
    }
    if (rc != 0)
    {
        LV_LOG_WARN("win manage event: lock failed rc=%d", rc);
        return false;
    }
#endif
    return true;
}

/**
 * @brief 解锁事件队列
 */
static void win_manage_evt_unlock(void)
{
#if defined(APP_UI_EVENT_USE_MUTEX)
    if (!s_evt_mutex_ready)
    {
        return;
    }

    (void)pthread_mutex_unlock(&s_evt_mutex);
#endif
}

/**
 * @brief 确保事件队列已初始化
 *
 * @return 队列可用 true
 */
static bool win_manage_evt_queue_ensure(void)
{
    if (s_evt_queue != NULL)
    {
        return true;
    }

    return app_ui_win_manage_event_init();
}

/**
 * @brief 解析入队时的目标 win_id（逻辑投递栈去重）
 *
 * @param msg_in 入队消息
 *
 * @return 目标 win_id；无特定目标为 APP_UI_WIN_ID_COUNT
 */
static app_ui_win_id_t win_manage_evt_enqueue_target_win_id(const win_manage_evt_msg_t * msg_in)
{
    if (msg_in == NULL)
    {
        return APP_UI_WIN_ID_COUNT;
    }

    if (msg_in->kind == WIN_MANAGE_EVT_WIN)
    {
        return msg_in->win_id;
    }

    if (msg_in->kind == WIN_MANAGE_EVT_TOP)
    {
        return win_manage_ops_to_win_id(get_top_win_ops());
    }

    return APP_UI_WIN_ID_COUNT;
}

/**
 * @brief 将消息入队（含逻辑投递栈去重）
 *
 * @param msg_in 入队消息
 *
 * @return 入队成功 true
 */
static bool win_manage_evt_enqueue_msg(const win_manage_evt_msg_t * msg_in)
{
    win_manage_evt_msg_t msg;
    bool ok;

    if (msg_in == NULL)
    {
        return false;
    }

    {
        bool route_revisits_chain =
            (msg_in->kind == WIN_MANAGE_EVT_TOP_DOWN || msg_in->kind == WIN_MANAGE_EVT_BROADCAST);
        app_ui_win_id_t target = win_manage_evt_enqueue_target_win_id(msg_in);

        if (app_ui_logical_deliver_stack_should_drop_enqueue(route_revisits_chain, target, &msg_in->ev))
        {
            s_drop_stats.event_ring_dedup++;
            LV_LOG_WARN("win manage event: enqueue drop dedup route=%s kind=%u code=0x%x target_win_id=%u",
                        win_manage_evt_kind_name(msg_in->kind), (unsigned)msg_in->ev.evt_kind,
                        (unsigned)msg_in->ev.evt_code, (unsigned)target);
            return false;
        }
    }

    if (!win_manage_evt_queue_ensure())
    {
        return false;
    }

    msg = *msg_in;

    if (!win_manage_evt_lock())
    {
        return false;
    }

    if (jx_queue_is_full(s_evt_queue))
    {
        s_drop_stats.event_queue_full++;
        win_manage_evt_unlock();
        LV_LOG_WARN("win manage event: queue full, drop route=%s code=0x%x",
                    win_manage_evt_kind_name(msg.kind), (unsigned)msg.ev.evt_code);
        return false;
    }

    ok = jx_queue_enqueue(s_evt_queue, &msg);
    win_manage_evt_unlock();
    return ok;
}

bool app_ui_win_manage_event_init(void)
{
    if (s_evt_queue != NULL)
    {
        return true;
    }

#if defined(APP_UI_EVENT_USE_MUTEX)
    if (!win_manage_evt_mutex_create())
    {
        return false;
    }
#endif

    s_evt_queue = jx_queue_create((size_t)APP_UI_EVENT_QUEUE_CAP, sizeof(win_manage_evt_msg_t));
    if (s_evt_queue == NULL)
    {
        LV_LOG_WARN("win manage event: jx_queue_create failed");
#if defined(APP_UI_EVENT_USE_MUTEX)
        win_manage_evt_mutex_destroy();
#endif
        return false;
    }

    app_ui_win_manage_reset_drop_stats();
    LV_LOG_USER("win manage event queue init cap=%u", (unsigned)APP_UI_EVENT_QUEUE_CAP);
    return true;
}

void app_ui_win_manage_get_drop_stats(app_ui_win_manage_drop_stats_t * out)
{
    if (out == NULL)
    {
        return;
    }

    *out = s_drop_stats;
}

void app_ui_win_manage_reset_drop_stats(void)
{
    s_drop_stats.event_queue_full = 0U;
    s_drop_stats.event_ring_dedup = 0U;
    s_drop_stats.nav_queue_full = 0U;
}

void app_ui_win_manage_event_deinit(void)
{
    if (s_evt_queue == NULL)
    {
        return;
    }

    if (win_manage_evt_lock())
    {
        jx_queue_reset(s_evt_queue);
        win_manage_evt_unlock();
    }
    else
    {
        LV_LOG_WARN("win manage event: deinit lock skipped");
    }

    jx_queue_destroy(s_evt_queue);
    s_evt_queue = NULL;

#if defined(APP_UI_EVENT_USE_MUTEX)
    win_manage_evt_mutex_destroy();
#endif
}

/**
 * @brief 按路由种类同步分发单条已出队消息
 *
 * @param msg 出队消息
 */
static void win_manage_evt_dispatch_by_kind(const win_manage_evt_msg_t * msg)
{
    if (msg == NULL)
    {
        return;
    }

    switch (msg->kind)
    {
        case WIN_MANAGE_EVT_TOP_DOWN:
            (void)win_manage_evt_run_top_down(&msg->ev, msg->win_id);
            break;
        case WIN_MANAGE_EVT_TOP:
            (void)win_manage_evt_run_top(&msg->ev, msg->win_id);
            break;
        case WIN_MANAGE_EVT_WIN:
            (void)win_manage_evt_run_win(&msg->ev, msg->win_id);
            break;
        case WIN_MANAGE_EVT_BROADCAST:
            (void)win_manage_evt_run_broadcast_all(&msg->ev, msg->win_id);
            break;
        default:
            LV_LOG_WARN("win manage event: unknown route kind=%u", (unsigned)msg->kind);
            break;
    }
}

uint32_t app_ui_win_manage_event_process(uint32_t max_count)
{
    size_t batch;
    size_t i;

    if (s_evt_queue == NULL)
    {
        return 0U;
    }

    if (!win_manage_evt_lock())
    {
        return 0U;
    }

    batch = jx_queue_depth(s_evt_queue);
    win_manage_evt_unlock();

    if (batch == 0U)
    {
        return 0U;
    }

    if (max_count != 0U && batch > (size_t)max_count)
    {
        batch = (size_t)max_count;
    }

    /* 仅处理入队时深度，不 drain 本轮 process 期间新入队事件 */
    for (i = 0U; i < batch; ++i)
    {
        win_manage_evt_msg_t msg;
        bool dequeued;

        if (!win_manage_evt_lock())
        {
            break;
        }

        if (jx_queue_is_empty(s_evt_queue))
        {
            win_manage_evt_unlock();
            break;
        }

        dequeued = jx_queue_dequeue(s_evt_queue, (void **)&msg);
        win_manage_evt_unlock();

        if (!dequeued)
        {
            break;
        }

        win_manage_evt_dispatch_by_kind(&msg);
    }

    return (uint32_t)i;
}

/**
 * @brief top_down 同步分发：自栈顶向栈底直至 handled
 *
 * @param e 事件载荷
 * @param win_id 未使用（保留参数）
 *
 * @return 已处理 true
 */
static bool win_manage_evt_run_top_down(const app_ui_event_t * e, app_ui_win_id_t win_id)
{
    size_t d;
    size_t i;

    (void)win_id;

    d = win_manage_event_stack_depth_or_zero(e);
    if (d == 0U)
    {
        return false;
    }

    for (i = d; i > 0U; i--)
    {
        void * p;

        if (stack_lookup(s_ui_layer_stack, i - 1U, &p))
        {
            const app_ui_win_registry_ops_t * o = (const app_ui_win_registry_ops_t *)p;

            if (win_manage_deliver_to_ops(o, e))
                return true;
        }
    }

    return false;
}

bool app_ui_win_manage_event_post_top_down(const app_ui_event_t * e)
{
    win_manage_evt_msg_t msg;

    if (e == NULL)
    {
        return false;
    }

    msg.ev = *e;
    msg.kind = WIN_MANAGE_EVT_TOP_DOWN;
    msg.win_id = APP_UI_WIN_ID_COUNT;
    return win_manage_evt_enqueue_msg(&msg);
}

/**
 * @brief 仅栈顶同步分发
 *
 * @param e 事件载荷
 * @param win_id 未使用（保留参数）
 *
 * @return 已处理 true
 */
static bool win_manage_evt_run_top(const app_ui_event_t * e, app_ui_win_id_t win_id)
{
    const app_ui_win_registry_ops_t * o;

    (void)win_id;

    if (win_manage_event_stack_depth_or_zero(e) == 0U)
    {
        return false;
    }

    o = get_top_win_ops();
    if (win_manage_deliver_to_ops(o, e))
        return true;

    return false;
}

bool app_ui_win_manage_event_post_top(const app_ui_event_t * e)
{
    win_manage_evt_msg_t msg;

    if (e == NULL)
    {
        return false;
    }

    msg.ev = *e;
    msg.kind = WIN_MANAGE_EVT_TOP;
    msg.win_id = APP_UI_WIN_ID_COUNT;
    return win_manage_evt_enqueue_msg(&msg);
}

/**
 * @brief 指定 win_id 已打开层同步分发
 *
 * @param e 事件载荷
 * @param win_id 目标窗口 ID
 *
 * @return 已处理 true
 */
static bool win_manage_evt_run_win(const app_ui_event_t * e, app_ui_win_id_t win_id)
{
    const app_ui_win_registry_ops_t * target_ops;
    size_t ix;

    if (win_manage_event_stack_depth_or_zero(e) == 0U)
    {
        return false;
    }

    if (win_id >= APP_UI_WIN_ID_COUNT)
    {
        return false;
    }

    target_ops = app_ui_win_registry_find_ops_by_id(win_id);
    if (target_ops == NULL)
    {
        return false;
    }

    ix = win_manage_find_stack_index_for_ops(target_ops);
    if (ix == (size_t)-1)
    {
        return false;
    }

    {
        void * p;

        if (stack_lookup(s_ui_layer_stack, ix, &p))
        {
            const app_ui_win_registry_ops_t * o = (const app_ui_win_registry_ops_t *)p;

            if (win_manage_deliver_to_ops(o, e))
                return true;
        }
    }

    return false;
}

bool app_ui_win_manage_event_post_win(app_ui_win_id_t win_id, const app_ui_event_t * e)
{
    win_manage_evt_msg_t msg;

    if (e == NULL || win_id >= APP_UI_WIN_ID_COUNT)
    {
        return false;
    }

    msg.ev = *e;
    msg.kind = WIN_MANAGE_EVT_WIN;
    msg.win_id = win_id;
    return win_manage_evt_enqueue_msg(&msg);
}

/**
 * @brief 广播：栈内每一层均尝试 on_event
 *
 * @param e 事件载荷
 * @param win_id 未使用（保留参数）
 *
 * @return 任一层 handled 则 true
 */
static bool win_manage_evt_run_broadcast_all(const app_ui_event_t * e, app_ui_win_id_t win_id)
{
    size_t d;
    size_t i;
    bool any_handled = false;

    (void)win_id;

    d = win_manage_event_stack_depth_or_zero(e);
    if (d == 0U)
    {
        return false;
    }

    for (i = 0; i < d; ++i)
    {
        void * p;

        if (stack_lookup(s_ui_layer_stack, i, &p))
        {
            const app_ui_win_registry_ops_t * o = (const app_ui_win_registry_ops_t *)p;

            if (win_manage_deliver_to_ops(o, e))
                any_handled = true;
        }
    }

    return any_handled;
}

bool app_ui_win_manage_event_post_broadcast_all(const app_ui_event_t * e)
{
    win_manage_evt_msg_t msg;

    if (e == NULL)
    {
        return false;
    }

    msg.ev = *e;
    msg.kind = WIN_MANAGE_EVT_BROADCAST;
    msg.win_id = APP_UI_WIN_ID_COUNT;
    return win_manage_evt_enqueue_msg(&msg);
}
