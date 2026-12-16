/**
 * @file app_ui_thread_schedule.h
 *
 * @brief 跨线程调度到 UI 主线程执行（禁止 worker 直接 lv_async_call）
 */

#ifndef APP_UI_THREAD_SCHEDULE_H
#define APP_UI_THREAD_SCHEDULE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 主线程执行的回调
 *
 * @param user_data 调度时附带的参数
 */
typedef void (*app_ui_thread_cb_t)(void* user_data);

/**
 * @brief 跨线程回调队列丢弃计数（满时拒收，便于排障）
 */
typedef struct app_ui_thread_schedule_drop_stats
{
    uint32_t queue_full; /**< 队列满拒收累计次数 */
} app_ui_thread_schedule_drop_stats_t;

/**
 * @brief 读取丢弃计数快照
 *
 * @param out 输出；为 NULL 时无操作
 */
void app_ui_thread_schedule_get_drop_stats(app_ui_thread_schedule_drop_stats_t* out);

/**
 * @brief 将丢弃计数清零
 */
void app_ui_thread_schedule_reset_drop_stats(void);

/**
 * @brief 将回调入队，由主循环 app_ui_thread_schedule_process 执行
 *
 * 任意线程可调；不触碰 LVGL。同 (cb, user_data) 已在队列中则合并为一次。
 *
 * @param cb 主线程回调，不可为 NULL
 * @param user_data 传给 cb
 *
 * @return 0 已入队或已合并；-EINVAL 参数非法；-EBUSY 队列满
 */
int app_ui_thread_schedule(app_ui_thread_cb_t cb, void* user_data);

/**
 * @brief 同 app_ui_thread_schedule；未入队时 free(user_data)
 *
 * 用于堆分配载荷；intptr 载荷勿用本接口。
 *
 * @param cb 主线程回调，不可为 NULL
 * @param user_data 堆块；失败时释放
 *
 * @return 0 已入队或已合并；负 errno
 */
int app_ui_thread_schedule_heap(app_ui_thread_cb_t cb, void* user_data);

/**
 * @brief 在 UI 主线程取出并执行队列中全部回调
 *
 * @return 本次执行的回调个数
 */
unsigned app_ui_thread_schedule_process(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_THREAD_SCHEDULE_H */
