/**
 * @file app_ui_logical_deliver_stack.c
 *
 * @brief 逻辑投递链实现（win_id 栈 + 载荷比对，基于 jx_stack）
 */

// 源文件对应的头文件
#include "app_ui_logical_deliver_stack/app_ui_logical_deliver_stack.h"

// 标准库
#include <string.h>

// 第三方库头文件
#include "lvgl/lvgl.h"

// 项目其他头文件
#include "jx_stack.h"

static stack_t* s_deliver_win_stack;
static app_ui_event_t s_chain_root;
static bool s_chain_root_valid;

/**
 * @brief 延迟创建 win_id 逻辑投递栈
 *
 * @return 栈可用返回 true，创建失败返回 false
 */
static bool logical_deliver_stack_ensure(void)
{
    if (s_deliver_win_stack != NULL)
    {
        return true;
    }

    s_deliver_win_stack = stack_create((size_t)APP_UI_LOGICAL_DELIVER_STACK_CAP,
                                       sizeof(app_ui_win_id_t));
    if (s_deliver_win_stack == NULL)
    {
        LV_LOG_WARN("logical deliver: stack_create failed cap=%u",
                    (unsigned)APP_UI_LOGICAL_DELIVER_STACK_CAP);
        return false;
    }

    return true;
}

/**
 * @brief 比较两事件载荷是否相同（忽略 release_fn / release_user_data）
 *
 * @param a 事件 a
 * @param b 事件 b
 *
 * @return 载荷相同返回 true
 */
static bool logical_deliver_evt_same_payload(const app_ui_event_t* a, const app_ui_event_t* b)
{
    if (a == NULL || b == NULL)
    {
        return false;
    }

    if (a->evt_kind != b->evt_kind || a->evt_code != b->evt_code)
    {
        return false;
    }

    if (app_ui_event_is_lv_key(a))
    {
        return a->key == b->key;
    }

    if (a->evt_param_len != b->evt_param_len)
    {
        return false;
    }

    if (a->evt_param_len > 0U)
    {
        if (a->evt_param == NULL || b->evt_param == NULL)
        {
            return false;
        }
        return memcmp(a->evt_param, b->evt_param, (size_t)a->evt_param_len) == 0;
    }

    return a->evt_param == b->evt_param;
}

/**
 * @brief 逻辑链上是否已包含指定 win_id
 *
 * @param win_id 窗口层 id
 *
 * @return 已存在返回 true
 */
static bool logical_deliver_chain_has_win(app_ui_win_id_t win_id)
{
    size_t depth;
    size_t i;

    if (s_deliver_win_stack == NULL)
    {
        return false;
    }

    depth = stack_depth(s_deliver_win_stack);
    for (i = 0U; i < depth; ++i)
    {
        app_ui_win_id_t on_stack;

        if (!stack_lookup(s_deliver_win_stack, i, (void**)&on_stack))
        {
            continue;
        }

        if (on_stack == win_id)
        {
            return true;
        }
    }

    return false;
}

bool app_ui_logical_deliver_stack_is_active(void)
{
    if (s_deliver_win_stack == NULL)
    {
        return false;
    }

    return stack_depth(s_deliver_win_stack) > 0U;
}

bool app_ui_logical_deliver_stack_enter(app_ui_win_id_t win_id, const app_ui_event_t* chain_root)
{
    if (win_id >= APP_UI_WIN_ID_COUNT)
    {
        return false;
    }

    if (!logical_deliver_stack_ensure())
    {
        return false;
    }

    if (stack_depth(s_deliver_win_stack) == 0U)
    {
        s_chain_root_valid = false;
        if (chain_root != NULL)
        {
            s_chain_root = *chain_root;
            s_chain_root_valid = true;
        }
    }

    if (s_chain_root_valid && chain_root != NULL
        && logical_deliver_evt_same_payload(chain_root, &s_chain_root)
        && logical_deliver_chain_has_win(win_id))
    {
        LV_LOG_WARN("logical deliver: re-enter win_id=%u same payload, drop", (unsigned)win_id);
        return false;
    }

    if (!stack_push(s_deliver_win_stack, &win_id))
    {
        LV_LOG_WARN("logical deliver: stack full, drop win_id=%u overflows=%u",
                    (unsigned)win_id,
                    (unsigned)stack_get_overflow_count(s_deliver_win_stack));
        return false;
    }

    return true;
}

void app_ui_logical_deliver_stack_leave(void)
{
    if (s_deliver_win_stack == NULL || stack_is_empty(s_deliver_win_stack))
    {
        return;
    }

    (void)stack_pop(s_deliver_win_stack, NULL);

    if (stack_is_empty(s_deliver_win_stack))
    {
        s_chain_root_valid = false;
    }
}

bool app_ui_logical_deliver_stack_should_drop_enqueue(bool route_revisits_chain,
                                                      app_ui_win_id_t target_win_id,
                                                      const app_ui_event_t* enqueue_ev)
{
    size_t depth;

    if (s_deliver_win_stack == NULL)
    {
        return false;
    }

    depth = stack_depth(s_deliver_win_stack);
    if (depth == 0U || !s_chain_root_valid || enqueue_ev == NULL)
    {
        return false;
    }

    if (!logical_deliver_evt_same_payload(enqueue_ev, &s_chain_root))
    {
        return false;
    }

    if (route_revisits_chain)
    {
        LV_LOG_WARN("logical deliver: enqueue multi-route loop code=0x%x depth=%zu",
                    (unsigned)enqueue_ev->evt_code, depth);
        return true;
    }

    if (target_win_id >= APP_UI_WIN_ID_COUNT)
    {
        return false;
    }

    if (logical_deliver_chain_has_win(target_win_id))
    {
        LV_LOG_ERROR("logical deliver: enqueue loop win_id=%u code=0x%x",
                     (unsigned)target_win_id, (unsigned)enqueue_ev->evt_code);
        return true;
    }

    return false;
}
