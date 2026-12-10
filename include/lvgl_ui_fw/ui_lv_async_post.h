/**
 * @file ui_lv_async_post.h
 *
 * @brief 跨线程投递到 UI 主线程执行（禁止 worker 直接 lv_async_call）
 */

#ifndef UI_LV_ASYNC_POST_H
#define UI_LV_ASYNC_POST_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 主线程执行的回调
 *
 * @param user_data 投递时附带的参数
 */
typedef void (*ui_lv_async_cb_t)(void *user_data);

/**
 * @brief 将回调入队，由主循环 ui_lv_async_drain 执行
 *
 * 任意线程可调；不触碰 LVGL。同 (cb, user_data) 已在队列中则合并为一次。
 *
 * @param cb 主线程回调，不可为 NULL
 * @param user_data 传给 cb
 *
 * @return 0 已入队或已合并；-EINVAL 参数非法；-EBUSY 队列满
 */
int ui_lv_async_post(ui_lv_async_cb_t cb, void *user_data);

/**
 * @brief 同 ui_lv_async_post；未入队时 free(user_data)
 *
 * 用于堆分配载荷；intptr 载荷勿用本接口。
 *
 * @param cb 主线程回调，不可为 NULL
 * @param user_data 堆块；失败时释放
 *
 * @return 0 已入队或已合并；负 errno
 */
int ui_lv_async_post_heap(ui_lv_async_cb_t cb, void *user_data);

/**
 * @brief 在 UI 主线程取出并执行队列中全部回调
 *
 * @return 本次执行的回调个数
 */
unsigned ui_lv_async_drain(void);

#ifdef __cplusplus
}
#endif

#endif /* UI_LV_ASYNC_POST_H */
