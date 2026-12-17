/**
 * @file demo_worker.h
 *
 * @brief 后台线程经 schedule 投递事件；导出 POD 布局供窗口侧解读
 */

#ifndef DEMO_WORKER_H
#define DEMO_WORKER_H

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief worker 经 schedule 后 post 的定长 POD（入队浅拷贝，无 release）
 */
typedef struct demo_worker_pod
{
    unsigned seq; /**< 序号 */
    char tag[20]; /**< 短标签 */
} demo_worker_pod_t;

/**
 * @brief worker 堆注：结构体浅拷贝进队列，note 由 release_fn 释放
 */
typedef struct demo_worker_heap_note
{
    unsigned seq; /**< 序号 */
    char* note; /**< strdup；勿 free 队列内壳本身 */
} demo_worker_heap_note_t;

void demo_worker_start(void);
void demo_worker_stop(void);

#ifdef __cplusplus
}
#endif

#endif /* DEMO_WORKER_H */
