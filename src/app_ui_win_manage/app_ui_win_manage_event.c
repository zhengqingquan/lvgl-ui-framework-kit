/**
 * @file app_ui_win_manage_event.c
 *
 * @brief 窗口事件 FIFO 入队与分发
 */

// 源文件对应的头文件
#include "app_ui_win_manage/app_ui_win_manage_event.h"

// 标准库
#include <errno.h>
#include <stddef.h>
#include <string.h>

#if !defined(APP_UI_EVENT_NO_MUTEX)
// 操作系统/系统头文件
#include <pthread.h>
#endif

// 第三方库头文件
#include "lvgl/lvgl.h"

// 项目其他头文件
#include "app_ui_event/app_ui_event.h"
#include "app_ui_logical_deliver_stack/app_ui_logical_deliver_stack.h"
#include "app_ui_win_manage/app_ui_win_manage.h"
#include "app_ui_win_registry/app_ui_win_registry.h"
#include "jx_queue.h"

#ifndef APP_UI_EVENT_QUEUE_CAPACITY
#define APP_UI_EVENT_QUEUE_CAPACITY 48U
#endif

#if !defined(APP_UI_EVENT_NO_MUTEX)
#define APP_UI_EVENT_USE_MUTEX 1
#endif

/**
 * @brief 内部事件路由种类（仅本文件）
 */
enum win_manage_evt_kind
{
    WIN_MANAGE_EVT_TOP_DOWN = 0, /**< 自栈顶向栈底 */
    WIN_MANAGE_EVT_TOP, /**< 仅栈顶 */
    WIN_MANAGE_EVT_WIN, /**< 指定 win_id */
    WIN_MANAGE_EVT_BROADCAST, /**< 栈内广播 */
};

typedef enum win_manage_evt_kind win_manage_evt_kind_t;

/**
 * @brief 入队消息：事件载荷（含参体副本缓冲）+ 路由种类 + 目标 win_id
 *
 * 出队后须将 ev.evt_param 指回本项 param_buf（len>0 时），因入队 memcpy 后指针仍指向入队时栈上缓冲。
 */
typedef struct win_manage_evt_msg
{
    app_ui_event_t ev; /**< 事件副本；len>0 时 evt_param 在 fixup 后指向 param_buf */
    uint8_t param_buf[APP_UI_EVENT_PARAM_MAX]; /**< evt_param 浅拷贝缓冲 */
    win_manage_evt_kind_t kind; /**< 分发路由 */
    app_ui_win_id_t win_id; /**< WIN 路由时的目标 ID */
} win_manage_evt_msg_t;

static jx_queue_t* s_evt_queue;
static uint32_t s_event_ring_dedup; /**< 环检测丢弃累计（非队列溢出） */

#if defined(APP_UI_EVENT_USE_MUTEX)
static pthread_mutex_t s_evt_mutex;
static bool s_evt_mutex_ready;
#endif

static bool win_manage_evt_run_top_down(const app_ui_event_t* e, app_ui_win_id_t win_id);
static bool win_manage_evt_run_top(const app_ui_event_t* e, app_ui_win_id_t win_id);
static bool win_manage_evt_run_win(const app_ui_event_t* e, app_ui_win_id_t win_id);
static bool win_manage_evt_run_broadcast_all(const app_ui_event_t* e, app_ui_win_id_t win_id);

static const char* win_manage_evt_kind_name(win_manage_evt_kind_t kind)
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
 * @brief 向指定 win_id 层投递事件（经 logical_deliver_stack 防重入）
 *
 * @param win_id 目标窗口 ID
 * @param e 事件载荷
 *
 * @return on_event 返回 true 表示已处理
 */
static bool win_manage_deliver_to_win(app_ui_win_id_t win_id, const app_ui_event_t* e)
{
    const app_ui_win_registry_ops_t* o;
    bool handled;
    const char* name;

    if (e == NULL || win_id >= APP_UI_WIN_ID_COUNT)
    {
        return false;
    }

    o = app_ui_win_registry_find_ops_by_id(win_id);
    if (o == NULL || o->on_event == NULL)
    {
        return false;
    }

    if (!app_ui_logical_deliver_stack_enter(win_id, e))
    {
        name = app_ui_win_registry_get_name(win_id);
        LV_LOG_WARN("win manage event: logical deliver enter failed name=%s win_id=%u",
                    name != NULL ? name : "?", (unsigned)win_id);
        return false;
    }

    handled = o->on_event(e);
    app_ui_logical_deliver_stack_leave();
    return handled;
}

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
 * @return 目标 win_id；无特定目标为 APP_UI_WIN_ID_INVALID
 */
static app_ui_win_id_t win_manage_evt_enqueue_target_win_id(const win_manage_evt_msg_t* msg_in)
{
    if (msg_in == NULL)
    {
        return APP_UI_WIN_ID_INVALID;
    }

    if (msg_in->kind == WIN_MANAGE_EVT_WIN)
    {
        return msg_in->win_id;
    }

    if (msg_in->kind == WIN_MANAGE_EVT_TOP)
    {
        return app_ui_win_manage_get_top_win_id();
    }

    return APP_UI_WIN_ID_INVALID;
}

/**
 * @brief 出队后修正 evt_param 指向本消息内 param_buf
 *
 * @param msg 出队消息
 */
static void win_manage_evt_msg_fixup_param_ptr(win_manage_evt_msg_t* msg)
{
    if (msg == NULL || msg->ev.evt_param_len == 0U)
    {
        return;
    }

    msg->ev.evt_param = msg->param_buf;
}

/**
 * @brief 由调用方事件填充入队消息（len>0 时浅拷贝到 param_buf）
 *
 * @param msg 输出消息
 * @param e 调用方事件
 * @param kind 路由种类
 * @param win_id WIN 路由目标；其余路由可为 INVALID
 *
 * @return 参数合法 true
 */
static bool win_manage_evt_msg_fill(win_manage_evt_msg_t* msg, const app_ui_event_t* e,
                                    win_manage_evt_kind_t kind, app_ui_win_id_t win_id)
{
    if (msg == NULL || e == NULL)
    {
        return false;
    }

    if (e->evt_param == NULL && e->evt_param_len != 0U)
    {
        LV_LOG_WARN("win manage event: evt_param NULL but len=%u", (unsigned)e->evt_param_len);
        return false;
    }

    if ((size_t)e->evt_param_len > (size_t)APP_UI_EVENT_PARAM_MAX)
    {
        LV_LOG_WARN("win manage event: evt_param_len=%u > max=%u", (unsigned)e->evt_param_len,
                    (unsigned)APP_UI_EVENT_PARAM_MAX);
        return false;
    }

    memset(msg, 0, sizeof(*msg));
    msg->ev = *e;
    msg->kind = kind;
    msg->win_id = win_id;

    if (e->evt_param_len > 0U)
    {
        memcpy(msg->param_buf, e->evt_param, (size_t)e->evt_param_len);
        msg->ev.evt_param = msg->param_buf;
    }

    return true;
}

/**
 * @brief 将已填充消息入队（含逻辑投递栈去重）；失败不接管 release
 *
 * @param msg_in 入队消息（param 已拷入 param_buf）
 *
 * @return 入队成功 true
 */
static bool win_manage_evt_enqueue_msg(const win_manage_evt_msg_t* msg_in)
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

        if (app_ui_logical_deliver_stack_should_drop_enqueue(route_revisits_chain, target,
                                                             &msg_in->ev))
        {
            s_event_ring_dedup++;
            LV_LOG_WARN(
                "win manage event: enqueue drop dedup route=%s kind=%u code=0x%x target_win_id=%u",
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

    ok = jx_queue_enqueue(s_evt_queue, &msg);
    win_manage_evt_unlock();
    if (!ok)
    {
        LV_LOG_WARN("win manage event: queue full, drop route=%s code=0x%x overflows=%u",
                    win_manage_evt_kind_name(msg.kind), (unsigned)msg.ev.evt_code,
                    (unsigned)jx_queue_get_overflow_count(s_evt_queue));
    }
    return ok;
}

/**
 * @brief 校验、填充并入队
 *
 * @param e 调用方事件
 * @param kind 路由种类
 * @param win_id WIN 路由目标
 *
 * @return 入队成功 true
 */
static bool win_manage_evt_post(const app_ui_event_t* e, win_manage_evt_kind_t kind,
                                app_ui_win_id_t win_id)
{
    win_manage_evt_msg_t msg;

    if (!win_manage_evt_msg_fill(&msg, e, kind, win_id))
    {
        return false;
    }

    return win_manage_evt_enqueue_msg(&msg);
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

    s_evt_queue = jx_queue_create((size_t)APP_UI_EVENT_QUEUE_CAPACITY, sizeof(win_manage_evt_msg_t));
    if (s_evt_queue == NULL)
    {
        LV_LOG_WARN("win manage event: jx_queue_create failed");
#if defined(APP_UI_EVENT_USE_MUTEX)
        win_manage_evt_mutex_destroy();
#endif
        return false;
    }

    app_ui_win_manage_reset_drop_stats();
    LV_LOG_USER("win manage event queue init cap=%u", (unsigned)APP_UI_EVENT_QUEUE_CAPACITY);
    return true;
}

void app_ui_win_manage_get_drop_stats(app_ui_win_manage_drop_stats_t* out)
{
    if (out == NULL)
    {
        return;
    }

    out->event_queue_full = jx_queue_get_overflow_count(s_evt_queue);
    out->event_ring_dedup = s_event_ring_dedup;
    out->deferred_queue_full = app_ui_win_manage_deferred_get_overflow_count();
}

void app_ui_win_manage_reset_drop_stats(void)
{
    jx_queue_reset_overflow_count(s_evt_queue);
    s_event_ring_dedup = 0U;
    app_ui_win_manage_deferred_reset_overflow_count();
}

bool app_ui_win_manage_event_deinit(void)
{
    if (s_evt_queue == NULL)
    {
        return true;
    }

    for (;;)
    {
        win_manage_evt_msg_t msg;
        bool dequeued;

        if (!win_manage_evt_lock())
        {
            LV_LOG_ERROR("win manage event: deinit lock failed, keep queue for retry");
            return false;
        }

        if (jx_queue_is_empty(s_evt_queue))
        {
            win_manage_evt_unlock();
            break;
        }

        dequeued = jx_queue_dequeue(s_evt_queue, (void**)&msg);
        win_manage_evt_unlock();
        if (!dequeued)
        {
            LV_LOG_ERROR("win manage event: deinit dequeue failed, keep queue for retry");
            return false;
        }

        win_manage_evt_msg_fixup_param_ptr(&msg);
        app_ui_event_release_param(&msg.ev);
    }

    jx_queue_destroy(s_evt_queue);
    s_evt_queue = NULL;

#if defined(APP_UI_EVENT_USE_MUTEX)
    win_manage_evt_mutex_destroy();
#endif
    return true;
}

/**
 * @brief 按路由种类同步分发单条已出队消息
 *
 * @param msg 出队消息
 */
static void win_manage_evt_dispatch_by_kind(const win_manage_evt_msg_t* msg)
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

        dequeued = jx_queue_dequeue(s_evt_queue, (void**)&msg);
        win_manage_evt_unlock();

        if (!dequeued)
        {
            break;
        }

        win_manage_evt_msg_fixup_param_ptr(&msg);
        win_manage_evt_dispatch_by_kind(&msg);
        app_ui_event_release_param(&msg.ev);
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
static bool win_manage_evt_run_top_down(const app_ui_event_t* e, app_ui_win_id_t win_id)
{
    size_t d;
    size_t i;

    (void)win_id;

    if (e == NULL)
    {
        return false;
    }

    d = app_ui_win_manage_get_win_num();
    if (d == 0U)
    {
        return false;
    }

    for (i = d; i > 0U; i--)
    {
        app_ui_win_id_t id = app_ui_win_manage_get_win_id_at(i - 1U);

        if (win_manage_deliver_to_win(id, e))
        {
            return true;
        }
    }

    return false;
}

bool app_ui_win_manage_event_post_top_down(const app_ui_event_t* e)
{
    return win_manage_evt_post(e, WIN_MANAGE_EVT_TOP_DOWN, APP_UI_WIN_ID_INVALID);
}

/**
 * @brief 仅栈顶同步分发
 *
 * @param e 事件载荷
 * @param win_id 未使用（保留参数）
 *
 * @return 已处理 true
 */
static bool win_manage_evt_run_top(const app_ui_event_t* e, app_ui_win_id_t win_id)
{
    app_ui_win_id_t top_id;

    (void)win_id;

    if (e == NULL || app_ui_win_manage_get_win_num() == 0U)
    {
        return false;
    }

    top_id = app_ui_win_manage_get_top_win_id();
    return win_manage_deliver_to_win(top_id, e);
}

bool app_ui_win_manage_event_post_top(const app_ui_event_t* e)
{
    return win_manage_evt_post(e, WIN_MANAGE_EVT_TOP, APP_UI_WIN_ID_INVALID);
}

/**
 * @brief 指定 win_id 已打开层同步分发
 *
 * @param e 事件载荷
 * @param win_id 目标窗口 ID
 *
 * @return 已处理 true
 */
static bool win_manage_evt_run_win(const app_ui_event_t* e, app_ui_win_id_t win_id)
{
    if (e == NULL || win_id >= APP_UI_WIN_ID_COUNT)
    {
        return false;
    }

    if (!app_ui_win_manage_win_is_open(win_id))
    {
        return false;
    }

    return win_manage_deliver_to_win(win_id, e);
}

bool app_ui_win_manage_event_post_win(app_ui_win_id_t win_id, const app_ui_event_t* e)
{
    if (e == NULL || win_id >= APP_UI_WIN_ID_COUNT)
    {
        return false;
    }

    return win_manage_evt_post(e, WIN_MANAGE_EVT_WIN, win_id);
}

/**
 * @brief 广播：栈内每一层均尝试 on_event
 *
 * @param e 事件载荷
 * @param win_id 未使用（保留参数）
 *
 * @return 任一层 handled 则 true
 */
static bool win_manage_evt_run_broadcast_all(const app_ui_event_t* e, app_ui_win_id_t win_id)
{
    size_t d;
    size_t i;
    bool any_handled = false;

    (void)win_id;

    if (e == NULL)
    {
        return false;
    }

    d = app_ui_win_manage_get_win_num();
    if (d == 0U)
    {
        return false;
    }

    for (i = 0; i < d; ++i)
    {
        app_ui_win_id_t id = app_ui_win_manage_get_win_id_at(i);

        if (win_manage_deliver_to_win(id, e))
        {
            any_handled = true;
        }
    }

    return any_handled;
}

bool app_ui_win_manage_event_post_broadcast_all(const app_ui_event_t* e)
{
    return win_manage_evt_post(e, WIN_MANAGE_EVT_BROADCAST, APP_UI_WIN_ID_INVALID);
}
