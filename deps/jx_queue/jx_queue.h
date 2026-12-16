/**
 * @file jx_queue.h
 *
 * @brief 不透明定长队列句柄；内部布局对外隐藏，仅通过 jx_queue_* API 访问
 *
 * @author zqingquan
 */

#ifndef JX_QUEUE_H
#define JX_QUEUE_H

// 标准库
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @name 队列模块版本（语义化版本号） */
/**@{*/
#define JX_QUEUE_VERSION_MAJOR 1 /**< 主版本号 */
#define JX_QUEUE_VERSION_MINOR 1 /**< 次版本号 */
#define JX_QUEUE_VERSION_PATCH 0 /**< 修订号 */
#define JX_QUEUE_VERSION_STRING "1.1.0" /**< 完整版本字符串 */
/**@}*/

typedef struct jx_queue jx_queue_t;

/**
 * @brief 获取队列模块版本字符串
 *
 * @return const char* 版本字符串（如 "1.0.0"），指向静态存储，勿释放
 */
const char* jx_queue_version(void);

/**
 * @brief 创建队列对象
 *
 * @param capacity  队列容量（最多可存储元素个数），可为0
 * @param elem_size 每个元素的大小（字节数），必须大于0
 *
 * @return jx_queue_t* 成功返回队列指针，失败返回NULL
 *
 * @note 如果 capacity == 0，则只创建队列结构体，不分配数据缓冲区
 * @note 数据缓冲区使用堆内存分配，调用者需使用 jx_queue_destroy 释放
 */
jx_queue_t* jx_queue_create(size_t capacity, size_t elem_size);

/**
 * @brief 销毁队列对象，释放所有相关内存
 *
 * @param queue 要销毁的队列指针（可以为NULL）
 */
void jx_queue_destroy(jx_queue_t* queue);

/**
 * @brief 重置队列（清空所有元素）
 *
 * @param queue 队列指针
 */
void jx_queue_reset(jx_queue_t* queue);

/**
 * @brief 检查队列是否为空
 *
 * @param queue 队列指针
 *
 * @return true 队列为空（或队列无效），false 非空
 */
bool jx_queue_is_empty(const jx_queue_t* queue);

/**
 * @brief 获取队列当前元素个数
 *
 * @param queue 队列指针
 *
 * @return size_t 元素个数，队列无效时返回0
 */
size_t jx_queue_depth(const jx_queue_t* queue);

/**
 * @brief 检查队列是否已满
 *
 * @param queue 队列指针
 *
 * @return true 队列已满（或队列无效），false 未满
 */
bool jx_queue_is_full(const jx_queue_t* queue);

/**
 * @brief 查看队首元素（不出队）
 *
 * @param queue 队列指针
 * @param item  输出参数，接收队首元素副本（传入元素缓冲区指针的地址）
 *
 * @return true 成功，false 失败
 */
bool jx_queue_peek(const jx_queue_t* queue, void** item);

/**
 * @brief 查看队尾元素（不出队）
 *
 * @param queue 队列指针
 * @param item  输出参数，接收队尾元素副本
 *
 * @return true 成功，false 失败
 */
bool jx_queue_peek_rear(const jx_queue_t* queue, void** item);

/**
 * @brief 查看队列中指定位置的元素（不出队）
 *
 * @param queue 队列指针
 * @param index 逻辑索引（0 为队首，depth-1 为队尾）
 * @param item  输出参数，接收元素副本
 *
 * @return true 成功，false 失败
 */
bool jx_queue_lookup(const jx_queue_t* queue, size_t index, void** item);

/**
 * @brief 元素入队（添加到队尾）
 *
 * @param queue 队列指针
 * @param item  要入队的元素指针
 *
 * @return true 成功，false 失败（队列已满或参数无效）
 *
 * @note 因已满拒收时累计溢出次数；参数无效不计入溢出
 */
bool jx_queue_enqueue(jx_queue_t* queue, const void* item);

/**
 * @brief 元素出队（从队首移除）
 *
 * @param queue 队列指针
 * @param item  输出参数，接收出队元素副本（可为NULL，表示不保存）
 *
 * @return true 成功，false 失败
 */
bool jx_queue_dequeue(jx_queue_t* queue, void** item);

/**
 * @brief 获取因队列已满而拒收入队的累计次数
 *
 * @param queue 队列指针
 *
 * @return 溢出次数；queue 无效时为 0（自然回绕为 uint32_t）
 */
uint32_t jx_queue_get_overflow_count(const jx_queue_t* queue);

/**
 * @brief 将队列溢出次数清零
 *
 * @param queue 队列指针（可为 NULL）
 *
 * @note 不清空队列元素；jx_queue_reset 也不清本计数
 */
void jx_queue_reset_overflow_count(jx_queue_t* queue);

#endif /* JX_QUEUE_H */
