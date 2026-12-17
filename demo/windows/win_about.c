/**
 * @file win_about.c
 * @brief Feature list + worker async counter
 */

#include "demo_ui_common.h"
#include "demo_wins.h"

#include <stdint.h>
#include <stdio.h>

#include "lvgl/lvgl.h"

#include "app_ui_event/app_ui_event.h"
#include "app_ui_keys/app_ui_keys.h"
#include "app_ui_event/app_ui_event_defs.h"
#include "app_ui_win_manage/app_ui_win_manage.h"
#include "app_ui_win_registry/app_ui_win_registry.h"

static lv_obj_t* s_scr;
static lv_obj_t* s_banner;
static lv_obj_t* s_stack_lbl;
static lv_obj_t* s_body;
static unsigned s_worker_seen;

static void refresh_body(void)
{
    char buf[320];

    if (s_body == NULL)
        return;

    snprintf(buf, sizeof(buf),
             "Framework features\n"
             "* Window registry + stack show/raise/close\n"
             "* Event FIFO: top / top_down / win / broadcast\n"
             "* Key whitelist feed -> top on_event\n"
             "* thread_schedule: worker or UI defer\n"
             "* Event param: len=0 / shallow POD / release_fn\n"
             "* logical_deliver_stack loop guard\n"
             "\nWorker tick (async broadcast): %u",
             s_worker_seen);
    lv_label_set_text(s_body, buf);
}

static void on_close(lv_event_t* e)
{
    (void)e;
    (void)app_ui_win_manage_close_top_win_try_id(APP_UI_WIN_ID_ABOUT);
}

static void about_on_create(app_ui_win_id_t win_id, const void* open_args)
{
    (void)win_id;
    (void)open_args;

    s_scr = lv_obj_create(NULL);
    lv_obj_clear_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);

    demo_ui_make_title(s_scr, "About");
    s_stack_lbl = demo_ui_make_stack_label(s_scr);
    lv_label_set_text(s_stack_lbl, "Stack depth: -");

    s_body = lv_label_create(s_scr);
    lv_obj_set_width(s_body, LV_PCT(92));
    lv_obj_align(s_body, LV_ALIGN_TOP_LEFT, 16, 40);
    refresh_body();

    demo_ui_make_btn(s_scr, "Close About (Esc also works)", 220, on_close, NULL);
    s_banner = demo_ui_make_banner(s_scr);
}

static void about_on_activate(app_ui_win_id_t win_id, const void* open_args)
{
    (void)win_id;
    (void)open_args;

    if (s_scr != NULL)
        lv_scr_load(s_scr);
    demo_ui_bind_chrome(s_banner, s_stack_lbl);
    demo_ui_notify_stack_changed();
    refresh_body();
}

static void about_on_deactivate(app_ui_win_id_t win_id, const void* open_args)
{
    (void)win_id;
    (void)open_args;

    demo_ui_unbind_chrome(s_banner, s_stack_lbl);
}

static void about_on_destroy(app_ui_win_id_t win_id, const void* open_args)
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
        s_body = NULL;
    }
}

static bool about_on_event(const app_ui_event_t* e)
{
    if (e == NULL)
        return false;

    if (e->evt_kind == APP_UI_EVENT_KIND_APP && e->evt_code == (uint32_t)APP_UI_EVENT_WORKER_TICK)
    {
        s_worker_seen = (unsigned)(uintptr_t)e->evt_param;
        refresh_body();
        return true;
    }

    if (e->evt_kind == APP_UI_EVENT_KIND_APP && e->evt_code == (uint32_t)APP_UI_EVENT_BROADCAST_PING)
    {
        demo_ui_set_banner("About got broadcast Ping");
        return false;
    }

    if (app_ui_event_is_lv_key(e))
        return app_ui_keys_default_handle(APP_UI_WIN_ID_ABOUT, e->key);

    return false;
}

static const app_ui_win_registry_ops_t s_ops = {
    .win_id = APP_UI_WIN_ID_ABOUT,
    .on_create = about_on_create,
    .on_activate = about_on_activate,
    .on_deactivate = about_on_deactivate,
    .on_destroy = about_on_destroy,
    .on_event = about_on_event,
    .win_name = "about",
};

void demo_win_about_register(void)
{
    (void)app_ui_win_registry_register(&s_ops);
}
