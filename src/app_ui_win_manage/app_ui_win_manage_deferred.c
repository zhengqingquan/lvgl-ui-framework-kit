/**
 * @file app_ui_win_manage_deferred.c
 *
 * @brief 窗口界面变更队列：show/close 入队，deferred_process 出队后调层栈 apply
 */

// 源文件对应的头文件
#include "app_ui_win_manage/app_ui_win_manage_deferred.h"

// 标准库
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// 第三方库头文件
#include "lvgl/lvgl.h"

// 项目其他头文件
#include "app_ui_win_manage/app_ui_win_manage.h"
#include "app_ui_win_registry/app_ui_win_registry.h"
#include "jx_queue.h"

#ifndef APP_UI_DEFERRED_QUEUE_CAPACITY
#define APP_UI_DEFERRED_QUEUE_CAPACITY 8U
#endif

typedef enum
{
    APP_UI_DEFERRED_SHOW = 0,
    APP_UI_DEFERRED_CLOSE_TOP,
    APP_UI_DEFERRED_CLOSE_TRY_ID,
    APP_UI_DEFERRED_CLOSE_UNTIL
} app_ui_deferred_op_t;

/**
 * @brief 窗口界面变更请求（SHOW 时内嵌打开参数副本与释放回调）
 */
typedef struct
{
    app_ui_deferred_op_t op; /**< 界面变更操作 */
    app_ui_win_id_t win_id; /**< 目标窗口 ID */
    uint8_t open_args_len; /**< SHOW：拷贝长度；其余 op 为 0 */
    uint8_t open_args[APP_UI_WIN_OPEN_ARGS_MAX]; /**< SHOW：打开参数副本 */
    app_ui_win_open_args_release_fn release_fn; /**< SHOW：当次深层释放；可为 NULL */
    void* release_user_data; /**< SHOW：传给 release_fn */
} app_ui_deferred_req_t;

/* 层栈 apply：定义在 app_ui_win_manage.c */
bool win_manage_show_win_apply(app_ui_win_id_t win_id, const void* open_args,
                               size_t open_args_len,
                               app_ui_win_open_args_release_fn release_fn,
                               void* release_user_data);
bool win_manage_close_top_win_apply(void);
bool win_manage_close_top_win_try_id_apply(app_ui_win_id_t win_id);
void win_manage_close_win_until_top_is_apply(app_ui_win_id_t win_id);

static jx_queue_t* s_deferred_queue;
static bool s_deferred_processing;

/**
 * @brief 确保窗口界面变更队列已创建
 *
 * @return 队列可用 true
 */
static bool win_manage_deferred_queue_ensure(void)
{
    if (s_deferred_queue != NULL)
    {
        return true;
    }

    s_deferred_queue =
        jx_queue_create((size_t)APP_UI_DEFERRED_QUEUE_CAPACITY, sizeof(app_ui_deferred_req_t));
    if (s_deferred_queue == NULL)
    {
        LV_LOG_WARN("win manage deferred: jx_queue_create failed, cap=%u",
                    (unsigned)APP_UI_DEFERRED_QUEUE_CAPACITY);
        return false;
    }

    LV_LOG_USER("win manage deferred queue init cap=%u",
                (unsigned)APP_UI_DEFERRED_QUEUE_CAPACITY);
    return true;
}

/**
 * @brief 窗口界面变更请求入队
 *
 * @param req 请求
 *
 * @return 入队成功 true
 */
static bool win_manage_deferred_enqueue(const app_ui_deferred_req_t* req)
{
    if (req == NULL)
    {
        return false;
    }

    if (!win_manage_deferred_queue_ensure())
    {
        return false;
    }

    if (!jx_queue_enqueue(s_deferred_queue, req))
    {
        LV_LOG_WARN("win manage deferred: queue full, drop op=%u win_id=%u overflows=%u",
                    (unsigned)req->op, (unsigned)req->win_id,
                    (unsigned)jx_queue_get_overflow_count(s_deferred_queue));
        return false;
    }

    return true;
}

/**
 * @brief 窗口界面变更队列溢出次数（供 drop_stats 汇总）
 *
 * @return jx_queue 溢出计数
 */
uint32_t win_manage_deferred_get_overflow_count(void)
{
    return jx_queue_get_overflow_count(s_deferred_queue);
}

/**
 * @brief 清零窗口界面变更队列溢出次数
 */
void win_manage_deferred_reset_overflow_count(void)
{
    jx_queue_reset_overflow_count(s_deferred_queue);
}

/**
 * @brief 填充无打开参数的 close 类请求公共字段
 *
 * @param req 输出请求
 * @param op 操作码
 * @param win_id 窗口 ID
 */
static void deferred_req_init_no_args(app_ui_deferred_req_t* req, app_ui_deferred_op_t op,
                                      app_ui_win_id_t win_id)
{
    memset(req, 0, sizeof(*req));
    req->op = op;
    req->win_id = win_id;
}

bool app_ui_win_manage_show_win(app_ui_win_id_t win_id, const void* open_args,
                                size_t open_args_len,
                                app_ui_win_open_args_release_fn release_fn,
                                void* release_user_data)
{
    app_ui_deferred_req_t req;

    if (open_args == NULL && open_args_len != 0U)
    {
        LV_LOG_WARN("win manage show: open_args NULL but len=%u",
                    (unsigned)open_args_len);
        return false;
    }

    if (open_args != NULL && open_args_len == 0U)
    {
        LV_LOG_WARN("win manage show: open_args non-NULL but len=0");
        return false;
    }

    if (open_args_len > (size_t)APP_UI_WIN_OPEN_ARGS_MAX)
    {
        LV_LOG_WARN("win manage show: open_args_len=%u > max=%u",
                    (unsigned)open_args_len, (unsigned)APP_UI_WIN_OPEN_ARGS_MAX);
        return false;
    }

    if (app_ui_win_registry_find_ops_by_id(win_id) == NULL)
    {
        LV_LOG_WARN("win manage show: win_id=%u not registered", (unsigned)win_id);
        return false;
    }

    memset(&req, 0, sizeof(req));
    req.op = APP_UI_DEFERRED_SHOW;
    req.win_id = win_id;
    req.open_args_len = (uint8_t)open_args_len;
    if (open_args_len > 0U)
    {
        memcpy(req.open_args, open_args, open_args_len);
    }
    req.release_fn = release_fn;
    req.release_user_data = release_user_data;

    return win_manage_deferred_enqueue(&req);
}

bool app_ui_win_manage_close_top_win(void)
{
    app_ui_deferred_req_t req;
    const size_t depth = app_ui_win_manage_get_win_num();

    if (depth == 0U)
    {
        LV_LOG_WARN("win manage close top: refused, stack empty");
        return false;
    }

    if (depth == 1U && !app_ui_win_manage_get_allow_empty_stack())
    {
        LV_LOG_WARN("win manage close top: refused, depth=1 (keep bottom)");
        return false;
    }

    deferred_req_init_no_args(&req, APP_UI_DEFERRED_CLOSE_TOP, APP_UI_WIN_ID_INVALID);
    return win_manage_deferred_enqueue(&req);
}

bool app_ui_win_manage_close_top_win_try_id(app_ui_win_id_t win_id)
{
    app_ui_deferred_req_t req;
    const size_t depth = app_ui_win_manage_get_win_num();

    if (!app_ui_win_manage_win_is_top(win_id))
    {
        LV_LOG_WARN("win manage close try_id: win_id=%u not top", (unsigned)win_id);
        return false;
    }

    if (depth == 1U && !app_ui_win_manage_get_allow_empty_stack())
    {
        LV_LOG_WARN("win manage close try_id: refused, depth=1 (keep bottom)");
        return false;
    }

    deferred_req_init_no_args(&req, APP_UI_DEFERRED_CLOSE_TRY_ID, win_id);
    return win_manage_deferred_enqueue(&req);
}

void app_ui_win_manage_close_win_until_top_is(app_ui_win_id_t win_id)
{
    app_ui_deferred_req_t req;

    if (app_ui_win_registry_find_ops_by_id(win_id) == NULL)
    {
        LV_LOG_WARN("win manage close until: win_id=%u not registered", (unsigned)win_id);
        return;
    }

    deferred_req_init_no_args(&req, APP_UI_DEFERRED_CLOSE_UNTIL, win_id);
    (void)win_manage_deferred_enqueue(&req);
}

void app_ui_win_manage_deferred_process(void)
{
    if (s_deferred_processing)
    {
        return;
    }

    s_deferred_processing = true;

    while (s_deferred_queue != NULL && !jx_queue_is_empty(s_deferred_queue))
    {
        app_ui_deferred_req_t req;
        const void* args_ptr;

        if (!jx_queue_dequeue(s_deferred_queue, (void**)&req))
        {
            break;
        }

        args_ptr = req.open_args_len == 0U ? NULL : req.open_args;

        switch (req.op)
        {
            case APP_UI_DEFERRED_SHOW:
                (void)win_manage_show_win_apply(req.win_id, args_ptr,
                                                (size_t)req.open_args_len, req.release_fn,
                                                req.release_user_data);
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
