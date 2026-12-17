/**
 * @file jx_queue_threadsafe.h
 *
 * @brief 线程安全定长队列；包装 jx_queue_t，创建时选定 jx_lock 类型或自定义 ops
 *
 * @author zqingquan
 */

#ifndef JX_QUEUE_THREADSAFE_H
#define JX_QUEUE_THREADSAFE_H

// 标准库
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// 项目其他头文件
#include "jx_lock.h"

#ifdef __cplusplus
extern "C"
{
#endif

/** @name 线程安全队列模块版本（语义化版本号） */
/**@{*/
#define JX_QUEUE_THREADSAFE_VERSION_MAJOR 1 /**< 主版本号 */
#define JX_QUEUE_THREADSAFE_VERSION_MINOR 3 /**< 次版本号 */
#define JX_QUEUE_THREADSAFE_VERSION_PATCH 0 /**< 修订号 */
#define JX_QUEUE_THREADSAFE_VERSION_STRING "1.3.0" /**< 完整版本字符串 */
/**@}*/

typedef struct jx_queue_threadsafe jx_queue_threadsafe_t;

/**
 * @brief 获取线程安全队列模块版本字符串
 *
 * @return const char* 版本字符串（如 "1.3.0"），指向静态存储，勿释放
 */
const char* jx_queue_threadsafe_version(void);

/**
 * @brief 创建线程安全队列（选用内置锁类型）
 *
 * @param capacity 队列容量（最多可存储元素个数），可为 0
 * @param elem_size 每个元素的大小（字节数），必须大于 0
 * @param lock_kind 内置锁类型（见 jx_lock_kind_t）
 *
 * @return 成功返回队列指针，失败返回 NULL（含未知 lock_kind）
 *
 * @note capacity == 0 时只建结构体与锁，不分配元素缓冲
 * @note 须用 jx_queue_destroy_threadsafe 释放
 */
jx_queue_threadsafe_t* jx_queue_create_threadsafe(size_t capacity, size_t elem_size,
                                                  jx_lock_kind_t lock_kind);

/**
 * @brief 创建线程安全队列（自定义锁 ops，便于 RTOS 扩展）
 *
 * @param capacity 队列容量
 * @param elem_size 元素字节数，必须大于 0
 * @param lock_ops 锁操作表；不可为 NULL，且 init/destroy/lock/unlock 与 lock_size 须有效；
 *                 lock/unlock 成功须返回 0
 *
 * @return 成功返回队列指针，失败返回 NULL
 *
 * @note 运行期加锁/解锁失败时：写/查接口返回 false，depth/overflow 返回 0，
 *       is_empty/is_full 按保守值 true，void 接口直接返回
 */
jx_queue_threadsafe_t* jx_queue_create_threadsafe_with_ops(
    size_t capacity, size_t elem_size, const jx_lock_ops_t* lock_ops);

/**
 * @brief 销毁线程安全队列对象，释放所有相关内存
 *
 * @param queue 要销毁的队列指针（可以为 NULL）
 *
 * @note 调用方须保证销毁时无其他线程正在访问该队列
 */
void jx_queue_destroy_threadsafe(jx_queue_threadsafe_t* queue);

/**
 * @brief 重置队列（清空所有元素）
 *
 * @param queue 队列指针
 */
void jx_queue_reset_threadsafe(jx_queue_threadsafe_t* queue);

/**
 * @brief 检查队列是否为空
 *
 * @param queue 队列指针
 *
 * @return true 队列为空（或队列无效），false 非空
 */
bool jx_queue_is_empty_threadsafe(const jx_queue_threadsafe_t* queue);

/**
 * @brief 获取队列当前元素个数
 *
 * @param queue 队列指针
 *
 * @return size_t 元素个数，队列无效时返回 0
 */
size_t jx_queue_depth_threadsafe(const jx_queue_threadsafe_t* queue);

/**
 * @brief 检查队列是否已满
 *
 * @param queue 队列指针
 *
 * @return true 队列已满（或队列无效），false 未满
 */
bool jx_queue_is_full_threadsafe(const jx_queue_threadsafe_t* queue);

/**
 * @brief 查看队首元素（不出队）
 *
 * @param queue 队列指针
 * @param item 输出参数，接收队首元素副本（传入元素缓冲区指针的地址）
 *
 * @return true 成功，false 失败
 */
bool jx_queue_peek_threadsafe(const jx_queue_threadsafe_t* queue, void** item);

/**
 * @brief 查看队尾元素（不出队）
 *
 * @param queue 队列指针
 * @param item 输出参数，接收队尾元素副本
 *
 * @return true 成功，false 失败
 */
bool jx_queue_peek_rear_threadsafe(const jx_queue_threadsafe_t* queue, void** item);

/**
 * @brief 查看队列中指定位置的元素（不出队）
 *
 * @param queue 队列指针
 * @param index 逻辑索引（0 为队首，depth-1 为队尾）
 * @param item 输出参数，接收元素副本
 *
 * @return true 成功，false 失败
 */
bool jx_queue_lookup_threadsafe(const jx_queue_threadsafe_t* queue, size_t index,
                                void** item);

/**
 * @brief 元素入队（添加到队尾）
 *
 * @param queue 队列指针
 * @param item 要入队的元素指针
 *
 * @return true 成功，false 失败（队列已满或参数无效）
 *
 * @note 因已满拒收时累计溢出次数；参数无效不计入溢出
 */
bool jx_queue_enqueue_threadsafe(jx_queue_threadsafe_t* queue, const void* item);

/**
 * @brief 元素出队（从队首移除）
 *
 * @param queue 队列指针
 * @param item 输出参数，接收出队元素副本（可为 NULL，表示不保存）
 *
 * @return true 成功，false 失败
 */
bool jx_queue_dequeue_threadsafe(jx_queue_threadsafe_t* queue, void** item);

/**
 * @brief 获取因队列已满而拒收入队的累计次数
 *
 * @param queue 队列指针
 *
 * @return 溢出次数；queue 无效时为 0（自然回绕为 uint32_t）
 */
uint32_t jx_queue_get_overflow_count_threadsafe(const jx_queue_threadsafe_t* queue);

/**
 * @brief 将队列溢出次数清零
 *
 * @param queue 队列指针（可为 NULL）
 *
 * @note 不清空队列元素；jx_queue_reset_threadsafe 也不清本计数
 */
void jx_queue_reset_overflow_count_threadsafe(jx_queue_threadsafe_t* queue);

#ifdef __cplusplus
}
#endif

#endif /* JX_QUEUE_THREADSAFE_H */
