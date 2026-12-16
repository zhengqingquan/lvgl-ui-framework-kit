/**
 * @file win_settings.c
 * @brief Settings: push Confirm, demo top_down / ESC close
 */

#include "demo_ui_common.h"
#include "demo_wins.h"

#include <stdio.h>
#include <string.h>

#include "lvgl/lvgl.h"

#include "app_ui_event/app_ui_event.h"
#include "app_ui_keys/app_ui_keys.h"
#include "app_ui_event/app_ui_event_defs.h"
#include "app_ui_win_manage/app_ui_win_manage.h"
#include "app_ui_win_registry/app_ui_win_registry.h"

static lv_obj_t* s_scr;
static lv_obj_t* s_banner;
static lv_obj_t* s_stack_lbl;
static lv_obj_t* s_info;
static unsigned s_ping_count;

static void refresh_info(void)
{
    char buf[96];

    if (s_info == NULL)
        return;
    snprintf(buf, sizeof(buf),
             "Broadcasts here: %u\nEsc=close this layer  Enter=click focused",
             s_ping_count);
    lv_label_set_text(s_info, buf);
}

static void on_open_confirm(lv_event_t* e)
{
    (void)e;
    (void)app_ui_win_manage_show_win(APP_UI_WIN_ID_CONFIRM, NULL, 0, NULL, NULL);
    demo_ui_set_banner("Pushed Confirm (Esc or jump back to Home)");
}

static void on_close_self(lv_event_t* e)
{
    (void)e;
    (void)app_ui_win_manage_close_top_win_try_id(APP_UI_WIN_ID_SETTINGS);
}

static void on_post_top_down(lv_event_t* e)
{
    app_ui_event_t ev;

    (void)e;
    memset(&ev, 0, sizeof(ev));
    ev.evt_kind = APP_UI_EVENT_KIND_APP;
    ev.evt_code = (uint32_t)APP_UI_EVENT_STATUS_MSG;
    ev.evt_param = (void*)"top_down reached Settings (if not eaten above)";
    (void)app_ui_win_manage_event_post_top_down(&ev);
    demo_ui_set_banner("Posted STATUS_MSG via top_down");
}

static void settings_on_create(app_ui_win_id_t win_id, const void* open_args)
{
    (void)win_id;
    (void)open_args;

    s_scr = lv_obj_create(NULL);
    lv_obj_clear_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);

    demo_ui_make_title(s_scr, "Settings");
    s_stack_lbl = demo_ui_make_stack_label(s_scr);
    lv_label_set_text(s_stack_lbl, "Stack depth: -");

    s_info = lv_label_create(s_scr);
    lv_obj_set_width(s_info, LV_PCT(90));
    lv_obj_align(s_info, LV_ALIGN_TOP_MID, 0, 40);
    refresh_info();

    demo_ui_make_btn(s_scr, "Open Confirm dialog", 110, on_open_confirm, NULL);
    demo_ui_make_btn(s_scr, "Post STATUS_MSG (top_down)", 152, on_post_top_down,
                     NULL);
    demo_ui_make_btn(s_scr, "Close Settings", 194, on_close_self, NULL);

    s_banner = demo_ui_make_banner(s_scr);
}

static void settings_on_activate(app_ui_win_id_t win_id, const void* open_args)
{
    (void)win_id;
    (void)open_args;

    if (s_scr != NULL)
        lv_scr_load(s_scr);
    demo_ui_bind_chrome(s_banner, s_stack_lbl);
    demo_ui_notify_stack_changed();
    refresh_info();
}

static void settings_on_deactivate(app_ui_win_id_t win_id, const void* open_args)
{
    (void)win_id;
    (void)open_args;

    demo_ui_unbind_chrome(s_banner, s_stack_lbl);
}

static void settings_on_destroy(app_ui_win_id_t win_id, const void* open_args)
{
    (void)win_id;
    (void)open_args;

    demo_ui_unbind_chrome(s_banner, s_stack_lbl);
    if (s_scr != NULL)
    {
        lv_obj_del(s_scr);
        s_scr = NULL;
        s_banner = NULL;
        s_stack_lbl = NULL;
        s_info = NULL;
    }
}

static bool settings_on_event(const app_ui_event_t* e)
{
    if (e == NULL)
        return false;

    if (e->evt_kind == APP_UI_EVENT_KIND_APP)
    {
        if (e->evt_code == (uint32_t)APP_UI_EVENT_BROADCAST_PING)
        {
            s_ping_count++;
            refresh_info();
            return false;
        }
        if (e->evt_code == (uint32_t)APP_UI_EVENT_STATUS_MSG)
        {
            demo_ui_set_banner(e->evt_param != NULL ? (const char*)e->evt_param : "STATUS_MSG@Settings");
            return true;
        }
    }

    if (app_ui_event_is_lv_key(e))
        return app_ui_keys_default_handle(APP_UI_WIN_ID_SETTINGS, e->key);

    return false;
}

static const app_ui_win_registry_ops_t s_ops = {
    .win_id = APP_UI_WIN_ID_SETTINGS,
    .on_create = settings_on_create,
    .on_activate = settings_on_activate,
    .on_deactivate = settings_on_deactivate,
    .on_destroy = settings_on_destroy,
    .on_event = settings_on_event,
    .win_name = "settings",
};

void demo_win_settings_register(void)
{
    (void)app_ui_win_registry_register(&s_ops);
}
