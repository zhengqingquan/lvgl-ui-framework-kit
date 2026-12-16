/**
 * @file demo_main.c
 * @brief lvgl-ui-framework-kit 能力演示宿主
 */

#define _DEFAULT_SOURCE
#include <stdio.h>
#include <unistd.h>

#include <SDL2/SDL.h>

#include "lvgl/lvgl.h"

#include "app_ui_keys/app_ui_keys.h"
#include "app_ui_win_manage/app_ui_win_manage.h"
#include "app_ui_thread_schedule/app_ui_thread_schedule.h"

#include "demo_hal.h"
#include "demo_worker.h"
#include "demo_wins.h"

int main(int argc, char** argv)
{
    (void)argc;
    (void)argv;

    lv_init();
    demo_hal_init();

    if (!app_ui_win_manage_event_init())
    {
        fprintf(stderr, "[demo] event_init failed\n");
        return 1;
    }
    app_ui_keys_init();
    demo_wins_register_all();
    (void)app_ui_win_manage_show_win(APP_UI_WIN_ID_HOME, NULL, 0, NULL, NULL);
    app_ui_win_manage_deferred_process(); /* 主循环前立刻建栈底 */

    demo_worker_start();
    fprintf(stderr, "[demo] running — close window or Ctrl+C to quit\n");

    for (;;)
    {
        (void)app_ui_thread_schedule_process();
        (void)app_ui_win_manage_event_process(0);
        lv_timer_handler();
        /* CLICKED 内只入队；离开 timer 后再 destroy / lv_scr_load */
        app_ui_win_manage_deferred_process();
        usleep(5 * 1000);
    }

    demo_worker_stop();
    if (!app_ui_win_manage_event_deinit())
    {
        fprintf(stderr, "[demo] event_deinit failed (lock/dequeue); retry later\n");
    }
    return 0;
}
