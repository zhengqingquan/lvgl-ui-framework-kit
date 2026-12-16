/**
 * @file app_ui_win_manage.c
 *
 * @brief 窗口层栈：查询、apply 改栈与空栈策略
 */

// 源文件对应的头文件
#include "app_ui_win_manage/app_ui_win_manage.h"

// 标准库
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// 第三方库头文件
#include "lvgl/lvgl.h"

// 项目其他头文件
#include "app_ui_win_registry/app_ui_win_registry.h"
#include "jx_stack.h"

#ifndef APP_UI_WIN_LAYER_STACK_CAPACITY
#define APP_UI_WIN_LAYER_STACK_CAPACITY 16U
#endif

/**
 * @brief 层栈帧：打开时绑定的 id、open_args 副本与当次释放回调
 */
typedef struct app_ui_win_stack_frame
{
    app_ui_win_id_t win_id; /**< 窗口 ID */
    uint8_t open_args_len; /**< 打开参数字节数；0 表示无参 */
    uint8_t open_args[APP_UI_WIN_OPEN_ARGS_MAX]; /**< show_win 入队时拷贝的参数 */
    app_ui_win_open_args_release_fn release_fn; /**< 当次 show 登记的深层释放；可为 NULL */
    void* release_user_data; /**< 传给 release_fn */
} app_ui_win_stack_frame_t;

/**
 * @brief 全局窗口层级栈（元素为 app_ui_win_stack_frame_t，延迟初始化）
 */
static stack_t* s_ui_layer_stack;

/**
 * @brief 是否允许 close 到空栈（默认 false，保留至少一层）
 */
static bool s_allow_empty_stack;

/**
 * @brief 帧内 open_args 指针；无参时为 NULL
 *
 * @param frame 层栈帧
 *
 * @return 传给生命周期回调的 open_args
 */
static const void* frame_open_args_ptr(const app_ui_win_stack_frame_t* frame)
{
    if (frame == NULL || frame->open_args_len == 0U)
    {
        return NULL;
    }
    return frame->open_args;
}

/**
 * @brief 日志用窗口名（未设时为 "?"）
 */
static const char* win_manage_ops_name(const app_ui_win_registry_ops_t* ops)
{
    const char* name = app_ui_win_registry_ops_get_name(ops);

    return name != NULL ? name : "?";
}

/**
 * @brief 日志用：按 id 取名（未设时为 "?"）
 */
static const char* win_manage_id_name(app_ui_win_id_t win_id)
{
    const char* name = app_ui_win_registry_get_name(win_id);

    return name != NULL ? name : "?";
}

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

    s_ui_layer_stack =
        stack_create(APP_UI_WIN_LAYER_STACK_CAPACITY, sizeof(app_ui_win_stack_frame_t));
    if (s_ui_layer_stack != NULL)
    {
        LV_LOG_USER("win manage: layer stack created, capacity=%u",
                    (unsigned)APP_UI_WIN_LAYER_STACK_CAPACITY);
    }
    else
    {
        LV_LOG_WARN("win manage: layer stack create failed, capacity=%u",
                    (unsigned)APP_UI_WIN_LAYER_STACK_CAPACITY);
    }
    return s_ui_layer_stack != NULL;
}

/**
 * @brief 查看栈顶帧（不弹出）
 *
 * @param out 输出帧；不可为 NULL
 *
 * @return 成功 true，栈空或失败 false
 */
static bool stack_peek_frame(app_ui_win_stack_frame_t* out)
{
    if (out == NULL)
    {
        return false;
    }
    return stack_peek(s_ui_layer_stack, (void**)out);
}

/**
 * @brief 按自底索引取帧
 *
 * @param index 自栈底起的下标
 * @param out 输出帧；不可为 NULL
 *
 * @return 成功 true，否则 false
 */
static bool stack_lookup_frame(size_t index, app_ui_win_stack_frame_t* out)
{
    if (out == NULL)
    {
        return false;
    }
    return stack_lookup(s_ui_layer_stack, index, (void**)out);
}

/**
 * @brief 获取当前顶层窗口 ops
 *
 * @return 顶层 ops；栈空为 NULL
 */
static const app_ui_win_registry_ops_t* get_top_win_ops(void)
{
    app_ui_win_stack_frame_t frame;

    if (!stack_peek_frame(&frame))
    {
        return NULL;
    }

    return app_ui_win_registry_find_ops_by_id(frame.win_id);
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

    for (i = 0; i < d; ++i)
    {
        app_ui_win_stack_frame_t on_stack;

        if (stack_lookup_frame(i, &on_stack))
        {
            if (on_stack.win_id == win_id)
            {
                return i;
            }
        }
    }
    return (size_t)-1;
}

/**
 * @brief 写入帧的 open_args 字段（浅拷贝；len 为 0 时清空）
 *
 * @param frame 目标帧
 * @param open_args 参数；len 为 0 时忽略
 * @param open_args_len 字节数；须 ≤ APP_UI_WIN_OPEN_ARGS_MAX
 */
static void frame_write_open_args(app_ui_win_stack_frame_t* frame, const void* open_args,
                                  size_t open_args_len)
{
    frame->open_args_len = (uint8_t)open_args_len;
    if (open_args_len == 0U)
    {
        memset(frame->open_args, 0, sizeof(frame->open_args));
        return;
    }
    memcpy(frame->open_args, open_args, open_args_len);
    if (open_args_len < (size_t)APP_UI_WIN_OPEN_ARGS_MAX)
    {
        memset(frame->open_args + open_args_len, 0,
               (size_t)APP_UI_WIN_OPEN_ARGS_MAX - open_args_len);
    }
}

/**
 * @brief 按帧上登记的 release_fn 释放浅拷贝内的深层资源（不修改栈内帧）
 *
 * @param frame 帧副本；可为 NULL
 */
static void frame_release_open_args(app_ui_win_stack_frame_t* frame)
{
    app_ui_win_open_args_release_fn release_fn;

    if (frame == NULL || frame->open_args_len == 0U || frame->release_fn == NULL)
    {
        return;
    }

    release_fn = frame->release_fn;
    frame->release_fn = NULL;
    LV_LOG_USER("win manage: open_args_release name=%s len=%u",
                win_manage_id_name(frame->win_id), (unsigned)frame->open_args_len);
    release_fn(frame->win_id, frame->open_args, (size_t)frame->open_args_len,
               frame->release_user_data);
}

/**
 * @brief 调用当次 show 的 release_fn（入帧失败时释放新参）
 *
 * @param win_id 窗口 ID
 * @param open_args 参数缓冲；可为 NULL
 * @param open_args_len 字节数
 * @param release_fn 释放回调；可为 NULL
 * @param release_user_data 上下文
 */
static void win_manage_invoke_open_args_release(app_ui_win_id_t win_id, void* open_args,
                                                size_t open_args_len,
                                                app_ui_win_open_args_release_fn release_fn,
                                                void* release_user_data)
{
    if (open_args == NULL || open_args_len == 0U || release_fn == NULL)
    {
        return;
    }

    LV_LOG_USER("win manage: open_args_release name=%s len=%u (orphan)",
                win_manage_id_name(win_id), (unsigned)open_args_len);
    release_fn(win_id, open_args, open_args_len, release_user_data);
}

/**
 * @brief 覆写栈内指定 win_id 帧的 open_args 与 release；成功后释放旧参深层资源
 *
 * @param win_id 目标窗口 ID
 * @param open_args 新参数；可为 NULL（此时 open_args_len 须为 0）
 * @param open_args_len 字节数；须 ≤ APP_UI_WIN_OPEN_ARGS_MAX
 * @param release_fn 新参释放回调；可为 NULL
 * @param release_user_data 传给 release_fn
 *
 * @return 找到并写入 true；未找到或写入失败 false（失败时不释放旧参）
 */
static bool stack_frame_set_open_args(app_ui_win_id_t win_id, const void* open_args,
                                      size_t open_args_len,
                                      app_ui_win_open_args_release_fn release_fn,
                                      void* release_user_data)
{
    const size_t index = win_manage_find_stack_index_for_id(win_id);
    app_ui_win_stack_frame_t old_frame;
    app_ui_win_stack_frame_t new_frame;

    if (index == (size_t)-1)
    {
        return false;
    }
    if (!stack_lookup_frame(index, &old_frame) || old_frame.win_id != win_id)
    {
        return false;
    }

    new_frame = old_frame;
    frame_write_open_args(&new_frame, open_args, open_args_len);
    new_frame.release_fn = release_fn;
    new_frame.release_user_data = release_user_data;
    if (!stack_replace(s_ui_layer_stack, index, &new_frame))
    {
        return false;
    }

    frame_release_open_args(&old_frame);
    return true;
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
    const app_ui_win_registry_ops_t* target;

    target = app_ui_win_registry_find_ops_by_id(win_id);
    if (target == NULL || d < 2U)
    {
        LV_LOG_WARN("win manage raise: skip, win_id=%u depth=%u", (unsigned)win_id,
                    (unsigned)d);
        return false;
    }

    i = win_manage_find_stack_index_for_id(win_id);
    if (i == (size_t)-1 || i == 0U)
    {
        LV_LOG_WARN("win manage raise: not found or root, name=%s index=%u",
                    win_manage_ops_name(target), (unsigned)i);
        return false;
    }

    if (i == d - 1U)
    {
        app_ui_win_stack_frame_t top;

        if (!stack_peek_frame(&top))
        {
            return false;
        }

        LV_LOG_USER("win manage raise: already top, re-activate name=%s",
                    win_manage_ops_name(target));
        if (target->on_activate != NULL)
        {
            LV_LOG_USER("win manage raise: on_activate name=%s",
                        win_manage_ops_name(target));
            target->on_activate(top.win_id, frame_open_args_ptr(&top));
        }
        return true;
    }

    {
        app_ui_win_stack_frame_t top;

        if (stack_peek_frame(&top))
        {
            const app_ui_win_registry_ops_t* const top_o =
                app_ui_win_registry_find_ops_by_id(top.win_id);

            if (top_o != NULL && top_o->on_deactivate != NULL)
            {
                LV_LOG_USER("win manage raise: on_deactivate name=%s",
                            win_manage_ops_name(top_o));
                top_o->on_deactivate(top.win_id, frame_open_args_ptr(&top));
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
        app_ui_win_stack_frame_t top;

        if (!stack_peek_frame(&top))
        {
            return false;
        }

        LV_LOG_USER("win manage raise: ok name=%s stack_depth=%u", win_manage_ops_name(target),
                    (unsigned)stack_depth(s_ui_layer_stack));
        if (target->on_activate != NULL)
        {
            LV_LOG_USER("win manage raise: on_activate name=%s",
                        win_manage_ops_name(target));
            target->on_activate(top.win_id, frame_open_args_ptr(&top));
        }
    }

    return true;
}

bool win_manage_show_win_apply(app_ui_win_id_t win_id, const void* open_args,
                               size_t open_args_len,
                               app_ui_win_open_args_release_fn release_fn,
                               void* release_user_data)
{
    const app_ui_win_registry_ops_t* ops = app_ui_win_registry_find_ops_by_id(win_id);
    const void* args_for_cb;

    if (ops == NULL)
    {
        LV_LOG_WARN("win manage show: win_id=%u not registered", (unsigned)win_id);
        win_manage_invoke_open_args_release(win_id, (void*)open_args, open_args_len,
                                            release_fn, release_user_data);
        return false;
    }

    if (open_args == NULL && open_args_len != 0U)
    {
        LV_LOG_WARN("win manage show apply: open_args NULL but len=%u",
                    (unsigned)open_args_len);
        win_manage_invoke_open_args_release(win_id, (void*)open_args, open_args_len,
                                            release_fn, release_user_data);
        return false;
    }

    if (open_args_len > (size_t)APP_UI_WIN_OPEN_ARGS_MAX)
    {
        LV_LOG_WARN("win manage show apply: open_args_len=%u > max=%u",
                    (unsigned)open_args_len, (unsigned)APP_UI_WIN_OPEN_ARGS_MAX);
        win_manage_invoke_open_args_release(win_id, (void*)open_args, open_args_len,
                                            release_fn, release_user_data);
        return false;
    }

    if (!layer_stack_ensure())
    {
        LV_LOG_WARN("win manage show: layer stack init failed, win_id=%u name=%s",
                    (unsigned)win_id, win_manage_id_name(win_id));
        win_manage_invoke_open_args_release(win_id, (void*)open_args, open_args_len,
                                            release_fn, release_user_data);
        return false;
    }

    if (app_ui_win_manage_win_is_open(win_id))
    {
        app_ui_win_stack_frame_t frame;

        if (!stack_frame_set_open_args(win_id, open_args, open_args_len, release_fn,
                                       release_user_data))
        {
            LV_LOG_WARN("win manage show: overwrite open_args failed, name=%s",
                        win_manage_id_name(win_id));
            /* 新参未入帧；入队时已托管的深层资源须在此释放 */
            win_manage_invoke_open_args_release(win_id, (void*)open_args, open_args_len,
                                                release_fn, release_user_data);
            return false;
        }

        if (app_ui_win_manage_win_is_top(win_id))
        {
            if (!stack_peek_frame(&frame))
            {
                return false;
            }

            LV_LOG_USER("win manage show: win_id=%u name=%s already top, re-activate "
                        "open_args_len=%u",
                        (unsigned)win_id, win_manage_id_name(win_id),
                        (unsigned)open_args_len);
            if (ops->on_activate != NULL)
            {
                ops->on_activate(win_id, frame_open_args_ptr(&frame));
            }
            return true;
        }

        LV_LOG_USER("win manage show: win_id=%u name=%s already open, raising "
                    "open_args_len=%u",
                    (unsigned)win_id, win_manage_id_name(win_id),
                    (unsigned)open_args_len);
        return win_manage_raise_existing_to_top(win_id);
    }

    if (stack_depth(s_ui_layer_stack) > 0U)
    {
        app_ui_win_stack_frame_t prev;

        if (stack_peek_frame(&prev))
        {
            const app_ui_win_registry_ops_t* const prev_ops =
                app_ui_win_registry_find_ops_by_id(prev.win_id);

            if (prev_ops != NULL && prev_ops->on_deactivate != NULL)
            {
                LV_LOG_USER("win manage show: on_deactivate name=%s",
                            win_manage_ops_name(prev_ops));
                prev_ops->on_deactivate(prev.win_id, frame_open_args_ptr(&prev));
            }
        }
    }

    {
        app_ui_win_stack_frame_t push_frame;

        memset(&push_frame, 0, sizeof(push_frame));
        push_frame.win_id = win_id;
        frame_write_open_args(&push_frame, open_args, open_args_len);
        push_frame.release_fn = release_fn;
        push_frame.release_user_data = release_user_data;

        if (!stack_push(s_ui_layer_stack, &push_frame))
        {
            LV_LOG_WARN(
                "win manage show: stack full, win_id=%u name=%s depth=%u overflows=%u",
                (unsigned)win_id, win_manage_id_name(win_id),
                (unsigned)stack_depth(s_ui_layer_stack),
                (unsigned)stack_get_overflow_count(s_ui_layer_stack));
            /* 入队成功后深层资源已托管；压栈失败须释放本次参 */
            frame_release_open_args(&push_frame);
            return false;
        }
    }

    {
        app_ui_win_stack_frame_t top;

        if (!stack_peek_frame(&top))
        {
            LV_LOG_WARN("win manage show: peek after push failed, win_id=%u",
                        (unsigned)win_id);
            return false;
        }

        /* peek 为帧副本；open_args 仅在本回调链内有效，勿跨回调缓存指针 */
        args_for_cb = frame_open_args_ptr(&top);

        LV_LOG_USER("win manage show: win_id=%u name=%s depth=%u open_args_len=%u",
                    (unsigned)win_id, win_manage_id_name(win_id),
                    (unsigned)stack_depth(s_ui_layer_stack), (unsigned)open_args_len);

        if (ops->on_create != NULL)
        {
            LV_LOG_USER("win manage show: on_create name=%s open_args_len=%u",
                        win_manage_id_name(win_id), (unsigned)open_args_len);
            ops->on_create(win_id, args_for_cb);
        }

        if (ops->on_activate != NULL)
        {
            LV_LOG_USER("win manage show: on_activate name=%s", win_manage_id_name(win_id));
            ops->on_activate(win_id, args_for_cb);
        }
    }

    {
        const char* top_name = app_ui_win_manage_get_top_win_name();

        LV_LOG_USER("win manage show: done depth=%u top=%s",
                    (unsigned)stack_depth(s_ui_layer_stack),
                    top_name != NULL ? top_name : "?");
    }

    return true;
}

bool win_manage_close_top_win_apply(void)
{
    app_ui_win_stack_frame_t top;
    app_ui_win_stack_frame_t next;
    const app_ui_win_registry_ops_t* top_o;
    const app_ui_win_registry_ops_t* next_o = NULL;
    bool have_next = false;
    const size_t depth = stack_depth(s_ui_layer_stack);

    if (depth == 0U)
    {
        LV_LOG_WARN("win manage close top: refused, stack empty");
        return false;
    }

    if (depth == 1U && !s_allow_empty_stack)
    {
        LV_LOG_WARN("win manage close top: refused, depth=1 (keep bottom)");
        return false;
    }

    if (!stack_peek_frame(&top))
    {
        LV_LOG_WARN("win manage close top: stack_peek failed, depth=%u", (unsigned)depth);
        return false;
    }

    top_o = app_ui_win_registry_find_ops_by_id(top.win_id);

    /* 先取下层：必须先 lv_scr_load 再 del 旧活动屏，否则 act_scr=NULL 时切屏可空转 */
    if (depth >= 2U && stack_lookup_frame(depth - 2U, &next))
    {
        next_o = app_ui_win_registry_find_ops_by_id(next.win_id);
        have_next = true;
    }

    LV_LOG_USER("win manage close top: name=%s depth_before=%u", win_manage_ops_name(top_o),
                (unsigned)depth);

    if (top_o != NULL && top_o->on_deactivate != NULL)
    {
        LV_LOG_USER("win manage close top: on_deactivate name=%s", win_manage_ops_name(top_o));
        top_o->on_deactivate(top.win_id, frame_open_args_ptr(&top));
    }

    if (have_next && next_o != NULL && next_o->on_activate != NULL)
    {
        LV_LOG_USER("win manage close top: on_activate name=%s (before destroy)",
                    win_manage_ops_name(next_o));
        next_o->on_activate(next.win_id, frame_open_args_ptr(&next));
    }

    if (top_o != NULL && top_o->on_destroy != NULL)
    {
        LV_LOG_USER("win manage close top: on_destroy name=%s", win_manage_ops_name(top_o));
        top_o->on_destroy(top.win_id, frame_open_args_ptr(&top));
    }

    frame_release_open_args(&top);
    (void)stack_pop(s_ui_layer_stack, (void**)&top);

    LV_LOG_USER("win manage close top: done depth=%u top=%s",
                (unsigned)stack_depth(s_ui_layer_stack), win_manage_ops_name(next_o));

    return true;
}

bool win_manage_close_top_win_try_id_apply(app_ui_win_id_t win_id)
{
    if (!app_ui_win_manage_win_is_top(win_id))
    {
        LV_LOG_WARN("win manage close try_id: win_id=%u not top", (unsigned)win_id);
        return false;
    }
    LV_LOG_USER("win manage close try_id: win_id=%u", (unsigned)win_id);
    return win_manage_close_top_win_apply();
}

void win_manage_close_win_until_top_is_apply(app_ui_win_id_t win_id)
{
    if (app_ui_win_registry_find_ops_by_id(win_id) == NULL)
    {
        LV_LOG_WARN("win manage close until: win_id=%u not registered", (unsigned)win_id);
        return;
    }

    LV_LOG_USER("win manage close until: win_id=%u name=%s depth=%u", (unsigned)win_id,
                win_manage_id_name(win_id), (unsigned)app_ui_win_manage_get_win_num());

    {
        const size_t min_keep = s_allow_empty_stack ? 0U : 1U;

        while (app_ui_win_manage_get_win_num() > min_keep && app_ui_win_manage_get_top_win_id() != win_id)
        {
            if (!win_manage_close_top_win_apply())
            {
                break;
            }
        }
    }

    LV_LOG_USER("win manage close until: done win_id=%u name=%s depth=%u", (unsigned)win_id,
                win_manage_id_name(win_id), (unsigned)app_ui_win_manage_get_win_num());
}

size_t app_ui_win_manage_get_win_num(void)
{
    return stack_depth(s_ui_layer_stack);
}

size_t app_ui_win_manage_get_stack_capacity(void)
{
    return (size_t)APP_UI_WIN_LAYER_STACK_CAPACITY;
}

app_ui_win_id_t app_ui_win_manage_get_top_win_id(void)
{
    app_ui_win_stack_frame_t frame;

    if (!stack_peek_frame(&frame))
    {
        return APP_UI_WIN_ID_INVALID;
    }

    return frame.win_id;
}

app_ui_win_id_t app_ui_win_manage_get_win_id_at(size_t index_from_bottom)
{
    app_ui_win_stack_frame_t frame;

    if (s_ui_layer_stack == NULL)
    {
        return APP_UI_WIN_ID_INVALID;
    }

    if (!stack_lookup_frame(index_from_bottom, &frame))
    {
        return APP_UI_WIN_ID_INVALID;
    }

    return frame.win_id;
}

app_ui_win_id_t app_ui_win_manage_get_win_id_above(app_ui_win_id_t win_id, size_t steps)
{
    size_t index;
    size_t depth;
    size_t target;

    if (steps == 0U || win_id >= APP_UI_WIN_ID_COUNT || s_ui_layer_stack == NULL)
    {
        return APP_UI_WIN_ID_INVALID;
    }

    index = win_manage_find_stack_index_for_id(win_id);
    if (index == (size_t)-1)
    {
        return APP_UI_WIN_ID_INVALID;
    }

    depth = stack_depth(s_ui_layer_stack);
    if (steps > depth - 1U - index)
    {
        return APP_UI_WIN_ID_INVALID;
    }

    target = index + steps;
    return app_ui_win_manage_get_win_id_at(target);
}

app_ui_win_id_t app_ui_win_manage_get_win_id_below(app_ui_win_id_t win_id, size_t steps)
{
    size_t index;
    size_t target;

    if (steps == 0U || win_id >= APP_UI_WIN_ID_COUNT || s_ui_layer_stack == NULL)
    {
        return APP_UI_WIN_ID_INVALID;
    }

    index = win_manage_find_stack_index_for_id(win_id);
    if (index == (size_t)-1 || steps > index)
    {
        return APP_UI_WIN_ID_INVALID;
    }

    target = index - steps;
    return app_ui_win_manage_get_win_id_at(target);
}

const char* app_ui_win_manage_get_top_win_name(void)
{
    return app_ui_win_registry_ops_get_name(get_top_win_ops());
}

const char* app_ui_win_manage_get_win_name_at(size_t index_from_bottom)
{
    app_ui_win_id_t win_id = app_ui_win_manage_get_win_id_at(index_from_bottom);

    if (win_id >= APP_UI_WIN_ID_COUNT)
    {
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
    if (win_id >= APP_UI_WIN_ID_COUNT || s_ui_layer_stack == NULL)
    {
        return false;
    }

    return win_manage_find_stack_index_for_id(win_id) != (size_t)-1;
}

void app_ui_win_manage_set_allow_empty_stack(bool allow)
{
    s_allow_empty_stack = allow;
    LV_LOG_USER("win manage: allow_empty_stack=%d", allow ? 1 : 0);
}

bool app_ui_win_manage_get_allow_empty_stack(void)
{
    return s_allow_empty_stack;
}
