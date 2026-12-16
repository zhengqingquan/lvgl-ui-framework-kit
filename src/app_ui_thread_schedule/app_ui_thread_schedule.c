/**
 * @file app_ui_thread_schedule.c
 *
 * @brief 跨线程 UI 回调队列：worker 只入队，主循环 process 再碰 LVGL
 */

// 源文件对应的头文件
#include "app_ui_thread_schedule/app_ui_thread_schedule.h"

// 标准库
#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

// 操作系统/系统头文件
#include <pthread.h>

// 第三方库头文件
#include "lvgl/lvgl.h"

// 项目其他头文件
#include "jx_queue.h"

#define APP_UI_THREAD_SCHEDULE_QUEUE_CAP 64U

/**
 * @brief 跨线程调度队列元素
 */
typedef struct app_ui_thread_schedule_item
{
    app_ui_thread_cb_t cb; /**< 回调 */
    void* user_data; /**< 回调参数 */
} app_ui_thread_schedule_item_t;

static pthread_mutex_t s_mu = PTHREAD_MUTEX_INITIALIZER;
static jx_queue_t* s_queue;

/**
 * @brief 确保调度队列已创建（须在持锁下调用）
 *
 * @return 队列可用 true
 */
static bool thread_schedule_queue_ensure_locked(void)
{
    if (s_queue != NULL)
    {
        return true;
    }

    s_queue = jx_queue_create((size_t)APP_UI_THREAD_SCHEDULE_QUEUE_CAP,
                              sizeof(app_ui_thread_schedule_item_t));
    if (s_queue == NULL)
    {
        LV_LOG_WARN("thread_schedule: jx_queue_create failed, cap=%u",
                    (unsigned)APP_UI_THREAD_SCHEDULE_QUEUE_CAP);
        return false;
    }
    return true;
}

/**
 * @brief 队列中是否已有相同回调与参数（须在持锁下调用）
 *
 * @param cb 回调
 * @param user_data 参数
 *
 * @return 已存在 1，否则 0
 */
static int thread_schedule_queue_has_locked(app_ui_thread_cb_t cb, void* user_data)
{
    size_t i;
    size_t depth;

    if (s_queue == NULL)
    {
        return 0;
    }

    depth = jx_queue_depth(s_queue);
    for (i = 0; i < depth; ++i)
    {
        app_ui_thread_schedule_item_t item;

        if (!jx_queue_lookup(s_queue, i, (void**)&item))
        {
            continue;
        }
        if (item.cb == cb && item.user_data == user_data)
        {
            return 1;
        }
    }
    return 0;
}

int app_ui_thread_schedule(app_ui_thread_cb_t cb, void* user_data)
{
    app_ui_thread_schedule_item_t item;
    uint32_t drop_n;

    if (cb == NULL)
    {
        LV_LOG_WARN("thread_schedule: cb is NULL");
        return -EINVAL;
    }

    pthread_mutex_lock(&s_mu);

    if (!thread_schedule_queue_ensure_locked())
    {
        pthread_mutex_unlock(&s_mu);
        return -ENOMEM;
    }

    if (thread_schedule_queue_has_locked(cb, user_data))
    {
        pthread_mutex_unlock(&s_mu);
        return 0;
    }

    item.cb = cb;
    item.user_data = user_data;
    if (!jx_queue_enqueue(s_queue, &item))
    {
        drop_n = jx_queue_get_overflow_count(s_queue);
        pthread_mutex_unlock(&s_mu);
        LV_LOG_WARN("thread_schedule: queue full, drop cap=%u drops=%u",
                    (unsigned)APP_UI_THREAD_SCHEDULE_QUEUE_CAP, (unsigned)drop_n);
        return -EBUSY;
    }

    pthread_mutex_unlock(&s_mu);
    return 0;
}

int app_ui_thread_schedule_heap(app_ui_thread_cb_t cb, void* user_data)
{
    int ret;

    ret = app_ui_thread_schedule(cb, user_data);
    if (ret != 0 && user_data != NULL)
    {
        free(user_data);
    }
    return ret;
}

void app_ui_thread_schedule_get_drop_stats(app_ui_thread_schedule_drop_stats_t* out)
{
    if (out == NULL)
    {
        return;
    }

    pthread_mutex_lock(&s_mu);
    out->queue_full = jx_queue_get_overflow_count(s_queue);
    pthread_mutex_unlock(&s_mu);
}

void app_ui_thread_schedule_reset_drop_stats(void)
{
    pthread_mutex_lock(&s_mu);
    jx_queue_reset_overflow_count(s_queue);
    pthread_mutex_unlock(&s_mu);
}

unsigned app_ui_thread_schedule_process(void)
{
    unsigned n = 0;
    app_ui_thread_schedule_item_t item;

    for (;;)
    {
        pthread_mutex_lock(&s_mu);
        if (s_queue == NULL || jx_queue_is_empty(s_queue))
        {
            pthread_mutex_unlock(&s_mu);
            break;
        }
        if (!jx_queue_dequeue(s_queue, (void**)&item))
        {
            pthread_mutex_unlock(&s_mu);
            break;
        }
        pthread_mutex_unlock(&s_mu);

        if (item.cb != NULL)
        {
            item.cb(item.user_data);
        }
        n++;
    }
    return n;
}
