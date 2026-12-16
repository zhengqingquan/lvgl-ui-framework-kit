/**
 * @file app_ui_win_registry.c
 *
 * @brief 窗口登记实现（内部按 win_id 下标存 ops）
 */

// 源文件对应的头文件
#include "app_ui_win_registry/app_ui_win_registry.h"

// 标准库
#include <stddef.h>
#include <string.h>

// 第三方库头文件
#include "lvgl/lvgl.h"

/** 下标即 win_id；未登记项为 NULL */
static const app_ui_win_registry_ops_t* s_ops_by_id[APP_UI_WIN_ID_COUNT];

bool app_ui_win_registry_register(const app_ui_win_registry_ops_t* ops)
{
    app_ui_win_id_t win_id;

    if (ops == NULL)
    {
        LV_LOG_WARN("win register failed: ops is NULL");
        return false;
    }

    win_id = ops->win_id;
    if ((unsigned)win_id >= (unsigned)APP_UI_WIN_ID_COUNT)
    {
        LV_LOG_WARN("win register failed: invalid win_id=%u", (unsigned)win_id);
        return false;
    }

    if (s_ops_by_id[win_id] != NULL)
    {
        const char* existing = app_ui_win_registry_ops_get_name(s_ops_by_id[win_id]);

        LV_LOG_WARN("win register failed: win_id=%u already registered (name=%s)",
                    (unsigned)win_id, existing != NULL ? existing : "(null)");
        return false;
    }

    s_ops_by_id[win_id] = ops;

    {
        const char* name = app_ui_win_registry_ops_get_name(ops);

        LV_LOG_USER("win registered: win_id=%u name=%s", (unsigned)win_id,
                    name != NULL ? name : "(null)");
    }
    return true;
}

void app_ui_win_registry_reset(void)
{
    LV_LOG_USER("win registry reset, entry_count=%u", (unsigned)APP_UI_WIN_ID_COUNT);
    memset(s_ops_by_id, 0, sizeof s_ops_by_id);
}

const app_ui_win_registry_ops_t* app_ui_win_registry_find_ops_by_id(app_ui_win_id_t win_id)
{
    if ((unsigned)win_id >= (unsigned)APP_UI_WIN_ID_COUNT)
    {
        LV_LOG_WARN("find ops by id failed: invalid win_id=%u", (unsigned)win_id);
        return NULL;
    }

    return s_ops_by_id[win_id];
}

bool app_ui_win_registry_is_registered(app_ui_win_id_t win_id)
{
    if ((unsigned)win_id >= (unsigned)APP_UI_WIN_ID_COUNT)
    {
        return false;
    }

    return s_ops_by_id[win_id] != NULL;
}

const char* app_ui_win_registry_get_name(app_ui_win_id_t win_id)
{
    if ((unsigned)win_id >= (unsigned)APP_UI_WIN_ID_COUNT)
    {
        return NULL;
    }

    return app_ui_win_registry_ops_get_name(s_ops_by_id[win_id]);
}

/**
 * @brief 按名扫表并可选写入 ops / id
 *
 * @param name 逻辑名；NULL 返回 0
 * @param out_ops ops 输出；可为 NULL
 * @param out_ids id 输出；可为 NULL
 * @param capacity 两路输出共用的写入上限
 *
 * @return 总命中数（可大于 capacity）
 */
static size_t win_registry_collect_by_name(const char* name,
                                           const app_ui_win_registry_ops_t** out_ops,
                                           app_ui_win_id_t* out_ids, size_t capacity)
{
    size_t found = 0;

    if (name == NULL)
    {
        LV_LOG_WARN("find by name failed: name is NULL");
        return 0;
    }

    for (unsigned i = 0; i < (unsigned)APP_UI_WIN_ID_COUNT; ++i)
    {
        const char* n = app_ui_win_registry_ops_get_name(s_ops_by_id[i]);

        if (n == NULL || strcmp(n, name) != 0)
        {
            continue;
        }

        if (found < capacity)
        {
            if (out_ops != NULL)
            {
                out_ops[found] = s_ops_by_id[i];
            }
            if (out_ids != NULL)
            {
                out_ids[found] = (app_ui_win_id_t)i;
            }
        }
        ++found;
    }

    if (found == 0U)
    {
        LV_LOG_WARN("find by name failed: name=%s not found", name);
    }
    else
    {
        LV_LOG_USER("find by name ok: name=%s count=%u", name, (unsigned)found);
    }

    return found;
}

size_t app_ui_win_registry_find_ops_by_name(const char* name,
                                            const app_ui_win_registry_ops_t** out_ops,
                                            size_t capacity)
{
    return win_registry_collect_by_name(name, out_ops, NULL, out_ops != NULL ? capacity : 0U);
}

size_t app_ui_win_registry_find_ids_by_name(const char* name, app_ui_win_id_t* out_ids,
                                            size_t capacity)
{
    return win_registry_collect_by_name(name, NULL, out_ids, out_ids != NULL ? capacity : 0U);
}

app_ui_win_id_t app_ui_win_registry_find_id_by_ops(const app_ui_win_registry_ops_t* ops)
{
    app_ui_win_id_t win_id;

    if (ops == NULL)
    {
        return APP_UI_WIN_ID_INVALID;
    }

    win_id = ops->win_id;
    if ((unsigned)win_id >= (unsigned)APP_UI_WIN_ID_COUNT)
    {
        return APP_UI_WIN_ID_INVALID;
    }

    return win_id;
}

const char* app_ui_win_registry_ops_get_name(const app_ui_win_registry_ops_t* ops)
{
    if (ops == NULL)
    {
        return NULL;
    }
    return ops->win_name;
}
