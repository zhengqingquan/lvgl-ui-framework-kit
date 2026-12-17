/**
 * @file win_home.c
 *
 * @brief 根窗口：层栈、本线程事件、跨线程 schedule 投递结果展示
 */

#include "demo_ui_common.h"
#include "demo_wins.h"
#include "demo_worker.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lvgl/lvgl.h"

#include "app_ui_event/app_ui_event.h"
#include "app_ui_event/app_ui_event_defs.h"
#include "app_ui_keys/app_ui_keys.h"
#include "app_ui_thread_schedule/app_ui_thread_schedule.h"
#include "app_ui_win_manage/app_ui_win_manage.h"
#include "app_ui_win_registry/app_ui_win_registry.h"

static lv_obj_t* s_scr;
static lv_obj_t* s_banner;
static lv_obj_t* s_stack_lbl;
static lv_obj_t* s_ping_lbl;
static unsigned s_ping_count;
static unsigned s_worker_seen;
static unsigned s_pod_seen;
static unsigned s_heap_seen;

static void on_open_settings(lv_event_t* e)
{
    (void)e;
    (void)app_ui_win_manage_show_win(APP_UI_WIN_ID_SETTINGS, NULL, 0, NULL, NULL);
    demo_ui_set_banner("Opened Settings (show/on_create/on_activate)");
}

static void on_open_about(lv_event_t* e)
{
    (void)e;
    (void)app_ui_win_manage_show_win(APP_UI_WIN_ID_ABOUT, NULL, 0, NULL, NULL);
    demo_ui_set_banner("Opened About");
}

static void on_broadcast(lv_event_t* e)
{
    app_ui_event_t ev;

    (void)e;
    memset(&ev, 0, sizeof(ev));
    ev.evt_kind = APP_UI_EVENT_KIND_APP;
    ev.evt_code = (uint32_t)APP_UI_EVENT_BROADCAST_PING;
    (void)app_ui_win_manage_event_post_broadcast_all(&ev);
    demo_ui_set_banner("Broadcast APP_UI_EVENT_BROADCAST_PING");
}

static void on_post_home(lv_event_t* e)
{
    app_ui_event_t ev;

    (void)e;
    memset(&ev, 0, sizeof(ev));
    ev.evt_kind = APP_UI_EVENT_KIND_APP;
    ev.evt_code = (uint32_t)APP_UI_EVENT_STATUS_MSG;
    ev.evt_param = (void*)"post_win -> Home (len=0 const)";
    (void)app_ui_win_manage_event_post_win(APP_UI_WIN_ID_HOME, &ev);
    demo_ui_set_banner("Posted to Home via post_win");
}

/**
 * @brief UI 线程：局部文本缓冲浅拷贝入队（验证 len>0）
 *
 * @param e LVGL 事件
 */
static void on_ui_local_param(lv_event_t* e)
{
    app_ui_event_t ev;
    char local_msg[40];

    (void)e;
    snprintf(local_msg, sizeof(local_msg), "UI-thread local copy ok");
    memset(&ev, 0, sizeof(ev));
    ev.evt_kind = APP_UI_EVENT_KIND_APP;
    ev.evt_code = (uint32_t)APP_UI_EVENT_STATUS_MSG;
    ev.evt_param = local_msg;
    ev.evt_param_len = (uint8_t)(strlen(local_msg) + 1U);
    if (!app_ui_win_manage_event_post_win(APP_UI_WIN_ID_HOME, &ev))
    {
        demo_ui_set_banner("UI local param post FAILED");
        return;
    }
    demo_ui_set_banner("Queued UI local param (shallow copy)");
}

/**
 * @brief schedule 回调：仍在 UI 线程，再 post（演示本线程也可走 schedule 推迟）
 *
 * @param user_data 未使用
 */
static void ui_defer_on_schedule(void* user_data)
{
    app_ui_event_t ev;
    char msg[48];

    (void)user_data;
    snprintf(msg, sizeof(msg), "via schedule on UI thread");
    memset(&ev, 0, sizeof(ev));
    ev.evt_kind = APP_UI_EVENT_KIND_APP;
    ev.evt_code = (uint32_t)APP_UI_EVENT_STATUS_MSG;
    ev.evt_param = msg;
    ev.evt_param_len = (uint8_t)(strlen(msg) + 1U);
    (void)app_ui_win_manage_event_post_top(&ev);
}

/**
 * @brief 按钮：本线程 schedule 一跳再 post（与 worker 外线程 schedule 对照）
 *
 * @param e LVGL 事件
 */
static void on_ui_schedule_then_post(lv_event_t* e)
{
    (void)e;
    if (app_ui_thread_schedule(ui_defer_on_schedule, NULL) != 0)
    {
        demo_ui_set_banner("UI schedule failed");
        return;
    }
    demo_ui_set_banner("Scheduled on UI → next process will post");
}

static void refresh_ping_lbl(void)
{
    char buf[96];

    if (s_ping_lbl == NULL)
        return;
    snprintf(buf, sizeof(buf), "Ping:%u  Tick:%u  Pod:%u  Heap:%u", s_ping_count, s_worker_seen,
             s_pod_seen, s_heap_seen);
    lv_label_set_text(s_ping_lbl, buf);
}

static void home_on_create(app_ui_win_id_t win_id, const void* open_args)
{
    (void)win_id;
    (void)open_args;

    s_scr = lv_obj_create(NULL);
    lv_obj_clear_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);

    demo_ui_make_title(s_scr, "Home - lvgl-ui-framework-kit");
    s_stack_lbl = demo_ui_make_stack_label(s_scr);
    lv_label_set_text(s_stack_lbl, "Stack depth: -");

    s_ping_lbl = lv_label_create(s_scr);
    lv_obj_align(s_ping_lbl, LV_ALIGN_TOP_MID, 0, 36);
    refresh_ping_lbl();

    demo_ui_make_btn(s_scr, "Open Settings (stack push)", 64, on_open_settings, NULL);
    demo_ui_make_btn(s_scr, "Open About", 100, on_open_about, NULL);
    demo_ui_make_btn(s_scr, "Broadcast Ping (UI thread)", 136, on_broadcast, NULL);
    demo_ui_make_btn(s_scr, "Post const (len=0)", 172, on_post_home, NULL);
    demo_ui_make_btn(s_scr, "Post local buf (len>0, UI)", 208, on_ui_local_param, NULL);
    demo_ui_make_btn(s_scr, "UI schedule then post", 244, on_ui_schedule_then_post, NULL);

    s_banner = demo_ui_make_banner(s_scr);
}

static void home_on_activate(app_ui_win_id_t win_id, const void* open_args)
{
    (void)win_id;
    (void)open_args;

    if (s_scr != NULL)
        lv_scr_load(s_scr);
    demo_ui_bind_chrome(s_banner, s_stack_lbl);
    demo_ui_notify_stack_changed();
    refresh_ping_lbl();
}

static void home_on_deactivate(app_ui_win_id_t win_id, const void* open_args)
{
    (void)win_id;
    (void)open_args;

    demo_ui_unbind_chrome(s_banner, s_stack_lbl);
}

static void home_on_destroy(app_ui_win_id_t win_id, const void* open_args)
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
        s_ping_lbl = NULL;
    }
}

static bool home_on_event(const app_ui_event_t* e)
{
    char banner[80];

    if (e == NULL)
        return false;

    if (e->evt_kind == APP_UI_EVENT_KIND_APP)
    {
        if (e->evt_code == (uint32_t)APP_UI_EVENT_BROADCAST_PING)
        {
            s_ping_count++;
            refresh_ping_lbl();
            return false;
        }
        if (e->evt_code == (uint32_t)APP_UI_EVENT_WORKER_TICK)
        {
            s_worker_seen = (unsigned)(uintptr_t)e->evt_param;
            refresh_ping_lbl();
            demo_ui_set_banner("Worker thread -> schedule -> TICK broadcast");
            return true;
        }
        if (e->evt_code == (uint32_t)APP_UI_EVENT_WORKER_POD)
        {
            const demo_worker_pod_t* pod = (const demo_worker_pod_t*)e->evt_param;

            if (pod != NULL && e->evt_param_len >= sizeof(*pod))
            {
                s_pod_seen = pod->seq;
                snprintf(banner, sizeof(banner), "Worker POD shallow: %s", pod->tag);
                demo_ui_set_banner(banner);
            }
            refresh_ping_lbl();
            return true;
        }
        if (e->evt_code == (uint32_t)APP_UI_EVENT_WORKER_HEAP_NOTE)
        {
            const demo_worker_heap_note_t* h = (const demo_worker_heap_note_t*)e->evt_param;

            if (h != NULL && e->evt_param_len >= sizeof(*h))
            {
                s_heap_seen = h->seq;
                snprintf(banner, sizeof(banner), "Worker HEAP note: %s",
                         h->note != NULL ? h->note : "?");
                demo_ui_set_banner(banner);
            }
            refresh_ping_lbl();
            return true;
        }
        if (e->evt_code == (uint32_t)APP_UI_EVENT_STATUS_MSG)
        {
            demo_ui_set_banner(e->evt_param != NULL ? (const char*)e->evt_param : "STATUS_MSG");
            return true;
        }
    }

    if (app_ui_event_is_lv_key(e))
        return app_ui_keys_default_handle(APP_UI_WIN_ID_HOME, e->key);

    return false;
}

static const app_ui_win_registry_ops_t s_ops = {
    .win_id = APP_UI_WIN_ID_HOME,
    .on_create = home_on_create,
    .on_activate = home_on_activate,
    .on_deactivate = home_on_deactivate,
    .on_destroy = home_on_destroy,
    .on_event = home_on_event,
    .win_name = "home",
};

void demo_win_home_register(void)
{
    (void)app_ui_win_registry_register(&s_ops);
}
