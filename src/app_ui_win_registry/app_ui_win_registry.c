/**
 * @file app_ui_win_registry.c
 *
 * @brief 窗口登记表实现
 */

// 源文件对应的头文件
#include "app_ui_win_registry/app_ui_win_registry.h"

// 标准库
#include <stddef.h>
#include <string.h>

// 第三方库头文件
#include "lvgl/lvgl.h"

/**
 * @brief 当前 register_all 正在处理的表项索引
 *
 * (size_t)-1 表示无
 */
static size_t s_registering_entry_ix = (size_t)-1;

void app_ui_win_registry_reset(void)
{
    LV_LOG_USER("win registry reset, entry_count=%u", (unsigned)APP_UI_WIN_ID_COUNT);

    for (unsigned i = 0; i < (unsigned)APP_UI_WIN_ID_COUNT; ++i)
    {
        g_app_ui_win_registry_list[i].ops = NULL;
    }
}

void app_ui_win_register(const app_ui_win_registry_ops_t * ops)
{
    if (ops == NULL)
    {
        LV_LOG_WARN("win register ignored: ops is NULL");
        return;
    }

    if (s_registering_entry_ix >= APP_UI_WIN_ID_COUNT)
    {
        LV_LOG_WARN("win register ignored: invalid registering index %u",
                    (unsigned)s_registering_entry_ix);
        return;
    }

    g_app_ui_win_registry_list[s_registering_entry_ix].ops = ops;

    LV_LOG_USER("win registered: table_ix=%u win_id=%u name=%s boot_create=%d",
                (unsigned)s_registering_entry_ix,
                (unsigned)g_app_ui_win_registry_list[s_registering_entry_ix].id,
                ops->win_name != NULL ? ops->win_name : "(null)",
                ops->win_create_at_boot ? 1 : 0);
}

const app_ui_win_registry_ops_t * app_ui_win_registry_find_ops_by_id(app_ui_win_id_t win_id)
{
    if ((unsigned)win_id >= (unsigned)APP_UI_WIN_ID_COUNT)
    {
        LV_LOG_WARN("find ops by id failed: invalid win_id=%u", (unsigned)win_id);
        return NULL;
    }

    for (unsigned i = 0; i < (unsigned)APP_UI_WIN_ID_COUNT; ++i)
    {
        if (g_app_ui_win_registry_list[i].id == win_id)
        {
            const app_ui_win_registry_ops_t * found = g_app_ui_win_registry_list[i].ops;

            if (found == NULL)
            {
                LV_LOG_WARN("find ops by id: win_id=%u table_ix=%u ops not registered",
                            (unsigned)win_id, i);
            }
            return found;
        }
    }

    LV_LOG_WARN("find ops by id failed: win_id=%u not in table", (unsigned)win_id);
    return NULL;
}

void app_ui_win_register_all(void)
{
    LV_LOG_USER("win register_all start, entry_count=%u", (unsigned)APP_UI_WIN_ID_COUNT);

    app_ui_win_registry_reset();

    for (size_t i = 0; i < APP_UI_WIN_ID_COUNT; ++i)
    {
        if (g_app_ui_win_registry_list[i].register_callback != NULL)
        {
            LV_LOG_USER("win register_all: table_ix=%u win_id=%u invoking callback",
                        (unsigned)i,
                        (unsigned)g_app_ui_win_registry_list[i].id);

            s_registering_entry_ix = i;
            g_app_ui_win_registry_list[i].register_callback();

            if (g_app_ui_win_registry_list[i].ops == NULL)
            {
                LV_LOG_WARN("win register_all: table_ix=%u win_id=%u callback done but ops is NULL",
                            (unsigned)i,
                            (unsigned)g_app_ui_win_registry_list[i].id);
            }
        }
        else
        {
            LV_LOG_USER("win register_all: table_ix=%u win_id=%u skip (no callback)",
                        (unsigned)i,
                        (unsigned)g_app_ui_win_registry_list[i].id);
        }
    }

    s_registering_entry_ix = (size_t)-1;
    LV_LOG_USER("win register_all done");
}

const app_ui_win_registry_ops_t * app_ui_win_registry_find_ops_by_name(const char * name)
{
    if (name == NULL)
    {
        LV_LOG_WARN("find ops by name failed: name is NULL");
        return NULL;
    }

    for (unsigned i = 0; i < (unsigned)APP_UI_WIN_ID_COUNT; ++i)
    {
        const app_ui_win_registry_ops_t * o = g_app_ui_win_registry_list[i].ops;

        if (o != NULL && o->win_name != NULL && strcmp(o->win_name, name) == 0)
        {
            LV_LOG_USER("find ops by name ok: name=%s table_ix=%u win_id=%u",
                        name,
                        i,
                        (unsigned)g_app_ui_win_registry_list[i].id);
            return o;
        }
    }

    LV_LOG_WARN("find ops by name failed: name=%s not found", name);
    return NULL;
}
