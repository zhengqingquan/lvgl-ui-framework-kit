/**
 * @file win_confirm.c
 * @brief Confirm dialog: close_top / close_until_top_is
 */

#include "demo_ui_common.h"
#include "demo_wins.h"

#include "lvgl/lvgl.h"

#include "app_ui_event/app_ui_event.h"
#include "app_ui_keys/app_ui_keys.h"
#include "app_ui_event/app_ui_event_defs.h"
#include "app_ui_win_manage/app_ui_win_manage.h"
#include "app_ui_win_registry/app_ui_win_registry.h"

static lv_obj_t* s_scr;
static lv_obj_t* s_banner;
static lv_obj_t* s_stack_lbl;

static void on_close_self(lv_event_t* e)
{
    (void)e;
    (void)app_ui_win_manage_close_top_win();
    demo_ui_set_banner("Confirm closed (close_top) -> Settings");
}

static void on_close_to_home(lv_event_t* e)
{
    (void)e;
    app_ui_win_manage_close_win_until_top_is(APP_UI_WIN_ID_HOME);
    demo_ui_set_banner("close_until_top_is(HOME): popped Settings+Confirm");
}

static void confirm_on_create(app_ui_win_id_t win_id, const void* open_args)
{
    lv_obj_t* hint;

    (void)win_id;
    (void)open_args;

    s_scr = lv_obj_create(NULL);
    lv_obj_clear_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);

    demo_ui_make_title(s_scr, "Confirm");
    s_stack_lbl = demo_ui_make_stack_label(s_scr);
    lv_label_set_text(s_stack_lbl, "Stack depth: -");

    hint = lv_label_create(s_scr);
    lv_label_set_text(hint,
                      "Close APIs:\n"
                      "* Close this layer only\n"
                      "* Close until Home is top");
    lv_obj_set_width(hint, LV_PCT(90));
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 44);

    demo_ui_make_btn(s_scr, "Close Confirm only", 130, on_close_self, NULL);
    demo_ui_make_btn(s_scr, "Close until Home", 172, on_close_to_home, NULL);

    s_banner = demo_ui_make_banner(s_scr);
}

static void confirm_on_activate(app_ui_win_id_t win_id, const void* open_args)
{
    (void)win_id;
    (void)open_args;

    if (s_scr != NULL)
        lv_scr_load(s_scr);
    demo_ui_bind_chrome(s_banner, s_stack_lbl);
    demo_ui_notify_stack_changed();
}

static void confirm_on_deactivate(app_ui_win_id_t win_id, const void* open_args)
{
    (void)win_id;
    (void)open_args;

    demo_ui_unbind_chrome(s_banner, s_stack_lbl);
}

static void confirm_on_destroy(app_ui_win_id_t win_id, const void* open_args)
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
    }
}

static bool confirm_on_event(const app_ui_event_t* e)
{
    if (e == NULL)
        return false;

    if (e->evt_kind == APP_UI_EVENT_KIND_APP && e->evt_code == (uint32_t)APP_UI_EVENT_BROADCAST_PING)
    {
        demo_ui_set_banner("Confirm got broadcast Ping");
        return false;
    }

    if (e->evt_kind == APP_UI_EVENT_KIND_APP && e->evt_code == (uint32_t)APP_UI_EVENT_STATUS_MSG)
    {
        demo_ui_set_banner("Confirm ate top_down STATUS_MSG");
        return true;
    }

    if (app_ui_event_is_lv_key(e))
        return app_ui_keys_default_handle(APP_UI_WIN_ID_CONFIRM, e->key);

    return false;
}

static const app_ui_win_registry_ops_t s_ops = {
    .win_id = APP_UI_WIN_ID_CONFIRM,
    .on_create = confirm_on_create,
    .on_activate = confirm_on_activate,
    .on_deactivate = confirm_on_deactivate,
    .on_destroy = confirm_on_destroy,
    .on_event = confirm_on_event,
    .win_name = "confirm",
};

void demo_win_confirm_register(void)
{
    (void)app_ui_win_registry_register(&s_ops);
}
