/**
 * @file demo_worker.c
 *
 * @brief 后台线程经 app_ui_thread_schedule 调度到 UI 线程再投事件
 *
 * 演示三条路径：intptr 广播、局部 POD 浅拷贝、含深层堆串的 release_fn。
 */

#include "demo_worker.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <pthread.h>

#include "app_ui_event/app_ui_event.h"
#include "app_ui_event/app_ui_event_defs.h"
#include "app_ui_thread_schedule/app_ui_thread_schedule.h"
#include "app_ui_win_manage/app_ui_win_manage.h"
#include "app_ui_win_registry/app_ui_win_registry_list.h"

static pthread_t s_thread;
static volatile bool s_run;
static unsigned s_ticks;

/**
 * @brief 释放 heap_note 浅拷贝内的 note 串（实现留在本文件）
 *
 * @param param 队列内副本
 * @param param_len 字节数
 * @param user_data 未使用
 */
static void demo_worker_heap_note_release(void* param, size_t param_len, void* user_data)
{
    demo_worker_heap_note_t* note;

    (void)user_data;
    if (param == NULL || param_len < sizeof(demo_worker_heap_note_t))
    {
        return;
    }

    note = (demo_worker_heap_note_t*)param;
    fprintf(stderr, "[demo] worker heap_note release seq=%u note=%s\n", note->seq,
            note->note != NULL ? note->note : "(null)");
    free(note->note);
    note->note = NULL;
}

/**
 * @brief UI 线程：广播 tick + post_win POD；每 4 次附带 heap_note
 *
 * @param user_data 计数（uintptr）
 */
static void worker_on_ui(void* user_data)
{
    app_ui_event_t ev;
    unsigned n = (unsigned)(uintptr_t)user_data;
    demo_worker_pod_t pod;

    memset(&ev, 0, sizeof(ev));
    ev.evt_kind = APP_UI_EVENT_KIND_APP;
    ev.evt_code = (uint32_t)APP_UI_EVENT_WORKER_TICK;
    ev.evt_param = (void*)(uintptr_t)n;
    (void)app_ui_win_manage_event_post_broadcast_all(&ev);

    memset(&pod, 0, sizeof(pod));
    pod.seq = n;
    snprintf(pod.tag, sizeof(pod.tag), "pod#%u", n);
    memset(&ev, 0, sizeof(ev));
    ev.evt_kind = APP_UI_EVENT_KIND_APP;
    ev.evt_code = (uint32_t)APP_UI_EVENT_WORKER_POD;
    ev.evt_param = &pod;
    ev.evt_param_len = (uint8_t)sizeof(pod);
    if (!app_ui_win_manage_event_post_win(APP_UI_WIN_ID_HOME, &ev))
    {
        fprintf(stderr, "[demo] worker POD post_win failed seq=%u\n", n);
    }

    if ((n % 4U) == 0U)
    {
        demo_worker_heap_note_t heap;
        char buf[48];

        memset(&heap, 0, sizeof(heap));
        heap.seq = n;
        snprintf(buf, sizeof(buf), "heap-from-worker-%u", n);
        heap.note = (char*)malloc(strlen(buf) + 1U);
        if (heap.note == NULL)
        {
            fprintf(stderr, "[demo] worker note malloc failed seq=%u\n", n);
            return;
        }
        memcpy(heap.note, buf, strlen(buf) + 1U);

        memset(&ev, 0, sizeof(ev));
        ev.evt_kind = APP_UI_EVENT_KIND_APP;
        ev.evt_code = (uint32_t)APP_UI_EVENT_WORKER_HEAP_NOTE;
        ev.evt_param = &heap;
        ev.evt_param_len = (uint8_t)sizeof(heap);
        ev.release_fn = demo_worker_heap_note_release;
        if (!app_ui_win_manage_event_post_win(APP_UI_WIN_ID_HOME, &ev))
        {
            fprintf(stderr, "[demo] worker HEAP post_win failed seq=%u\n", n);
            app_ui_event_release_param(&ev);
        }
    }
}

static void* worker_main(void* arg)
{
    (void)arg;

    while (s_run)
    {
        s_ticks++;
        /* 外线程只 schedule；真正 post 在 UI 回调里 */
        (void)app_ui_thread_schedule(worker_on_ui, (void*)(uintptr_t)s_ticks);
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
    if (pthread_create(&s_thread, NULL, worker_main, NULL) != 0)
    {
        s_run = false;
        fprintf(stderr, "[demo] worker pthread_create failed\n");
        return;
    }
    fprintf(stderr,
            "[demo] worker started (schedule→TICK broadcast / POD / HEAP every 4)\n");
}

void demo_worker_stop(void)
{
    if (!s_run)
        return;
    s_run = false;
    (void)pthread_join(s_thread, NULL);
}
