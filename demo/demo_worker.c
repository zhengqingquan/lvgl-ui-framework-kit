/**
 * @file demo_worker.c
 * @brief 后台线程经 app_ui_thread_schedule 调度到 UI 线程
 */

#include "demo_worker.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <pthread.h>

#include "app_ui_event/app_ui_event.h"
#include "app_ui_event/app_ui_event_defs.h"
#include "app_ui_win_manage/app_ui_win_manage.h"
#include "app_ui_thread_schedule/app_ui_thread_schedule.h"

static pthread_t s_thread;
static volatile bool s_run;
static unsigned s_ticks;

static void worker_on_ui(void *user_data)
{
	app_ui_event_t ev;
	unsigned n = (unsigned)(uintptr_t)user_data;

	memset(&ev, 0, sizeof(ev));
	ev.evt_kind = APP_UI_EVENT_KIND_APP;
	ev.evt_code = (uint32_t)APP_UI_EVENT_WORKER_TICK;
	ev.evt_param = (void *)(uintptr_t)n;

	/* 广播：Home/About 等打开层都能刷新计数 */
	(void)app_ui_win_manage_event_post_broadcast_all(&ev);
}

static void *worker_main(void *arg)
{
	(void)arg;

	while (s_run) {
		s_ticks++;
		(void)app_ui_thread_schedule(worker_on_ui, (void *)(uintptr_t)s_ticks);
		/* 约 1s；Windows MinGW 有 usleep */
		usleep(1000 * 1000);
	}
	return NULL;
}

void demo_worker_start(void)
{
	if (s_run)
		return;
	s_run = true;
	s_ticks = 0;
	if (pthread_create(&s_thread, NULL, worker_main, NULL) != 0) {
		s_run = false;
		fprintf(stderr, "[demo] worker pthread_create failed\n");
		return;
	}
	fprintf(stderr, "[demo] worker started\n");
}

void demo_worker_stop(void)
{
	if (!s_run)
		return;
	s_run = false;
	(void)pthread_join(s_thread, NULL);
}
