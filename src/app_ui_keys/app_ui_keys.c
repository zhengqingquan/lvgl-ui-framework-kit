/**
 * @file app_ui_keys.c
 *
 * @brief 逻辑按键 feed → 栈顶窗口 on_event
 */

#include "app_ui_keys/app_ui_keys.h"

#include <stdbool.h>
#include <string.h>

#include "lvgl/lvgl.h"

#include "app_ui_event/app_ui_event.h"
#include "app_ui_win_manage/app_ui_win_manage.h"

static bool s_keys_inited;

typedef struct app_ui_key_desc
{
    uint32_t lv_key;
    const char* name;
} app_ui_key_desc_t;

/** 允许 feed 的键（产品可按需增删） */
static const app_ui_key_desc_t s_app_ui_key_table[] = {
    {LV_KEY_UP, "UP"},
    {LV_KEY_DOWN, "DOWN"},
    {LV_KEY_LEFT, "LEFT"},
    {LV_KEY_RIGHT, "RIGHT"},
    {LV_KEY_ENTER, "OK"},
    {LV_KEY_ESC, "BACK"},
    {LV_KEY_POWER, "POWER"},
    {LV_KEY_MENU, "MENU"},
};

static const app_ui_key_desc_t* app_ui_keys_lookup(uint32_t lv_key)
{
    unsigned i;

    for (i = 0; i < (unsigned)(sizeof(s_app_ui_key_table) / sizeof(s_app_ui_key_table[0]));
         i++)
    {
        if (s_app_ui_key_table[i].lv_key == lv_key)
            return &s_app_ui_key_table[i];
    }
    return NULL;
}

static uint32_t app_ui_keys_filter_lv_key(uint32_t lv_key)
{
    const app_ui_key_desc_t* d = app_ui_keys_lookup(lv_key);

    return d != NULL ? d->lv_key : 0U;
}

const char* app_ui_keys_key_name(uint32_t k)
{
    const app_ui_key_desc_t* d = app_ui_keys_lookup(k);

    return d != NULL ? d->name : "?";
}

bool app_ui_keys_default_handle(app_ui_win_id_t win_id, uint32_t lv_key)
{
    bool handled = false;

    if (lv_key == LV_KEY_ESC)
    {
        (void)app_ui_win_manage_close_top_win_try_id(win_id);
        handled = true;
    }

    {
        lv_group_t* g = lv_group_get_default();

        if (g != NULL)
        {
            switch (lv_key)
            {
                case LV_KEY_DOWN:
                case LV_KEY_RIGHT:
                    lv_group_focus_next(g);
                    handled = true;
                    break;
                case LV_KEY_UP:
                case LV_KEY_LEFT:
                    lv_group_focus_prev(g);
                    handled = true;
                    break;
                default:
                    break;
            }
        }
    }

    if (lv_key == LV_KEY_ENTER)
    {
        lv_group_t* g = lv_group_get_default();
        lv_obj_t* foc = (g != NULL) ? lv_group_get_focused(g) : NULL;

        if (foc != NULL)
        {
            (void)lv_event_send(foc, LV_EVENT_CLICKED, NULL);
            handled = true;
        }
    }

    return handled;
}

void app_ui_keys_feed(uint32_t lv_key)
{
    uint32_t k;
    app_ui_event_t ev;

    k = app_ui_keys_filter_lv_key(lv_key);
    if (k == 0)
    {
        LV_LOG_WARN("app_ui_keys: feed drop unmapped lv_key=0x%x",
                    (unsigned)lv_key);
        return;
    }

    memset(&ev, 0, sizeof(ev));
    ev.evt_kind = APP_UI_EVENT_KIND_LV;
    ev.evt_code = (uint32_t)LV_EVENT_KEY;
    ev.key = k;

    if (!app_ui_win_manage_event_post_top(&ev))
    {
        LV_LOG_WARN("app_ui_keys: feed post_top failed key=%s",
                    app_ui_keys_key_name(k));
        return;
    }
}

void app_ui_keys_init(void)
{
    if (s_keys_inited)
        return;

    s_keys_inited = true;
    LV_LOG_USER("app_ui_keys: init ok");
}

void app_ui_keys_route_refocus(void)
{
}
