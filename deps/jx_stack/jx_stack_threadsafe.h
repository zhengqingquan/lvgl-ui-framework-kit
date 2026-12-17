/**
 * @file jx_stack_threadsafe.h
 *
 * @brief 线程安全定长栈；包装 stack_t，创建时选定 jx_lock 类型或自定义 ops
 *
 * @author zqingquan
 */

#ifndef JX_STACK_THREADSAFE_H
#define JX_STACK_THREADSAFE_H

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

/** @name 线程安全栈模块版本（语义化版本号） */
/**@{*/
#define JX_STACK_THREADSAFE_VERSION_MAJOR 1 /**< 主版本号 */
#define JX_STACK_THREADSAFE_VERSION_MINOR 1 /**< 次版本号 */
#define JX_STACK_THREADSAFE_VERSION_PATCH 0 /**< 修订号 */
#define JX_STACK_THREADSAFE_VERSION_STRING "1.1.0" /**< 完整版本字符串 */
/**@}*/

typedef struct jx_stack_threadsafe jx_stack_threadsafe_t;

/**
 * @brief 获取线程安全栈模块版本字符串
 *
 * @return 版本字符串，指向静态存储，勿释放
 */
const char* jx_stack_threadsafe_version(void);

/**
 * @brief 创建线程安全栈（选用内置锁类型）
 *
 * @param capacity 栈容量，可为 0
 * @param elem_size 元素字节数，必须大于 0
 * @param lock_kind 内置锁类型（见 jx_lock_kind_t）
 *
 * @return 成功返回栈指针，失败返回 NULL
 */
jx_stack_threadsafe_t* jx_stack_create_threadsafe(size_t capacity, size_t elem_size,
                                                  jx_lock_kind_t lock_kind);

/**
 * @brief 创建线程安全栈（自定义锁 ops）
 *
 * @param capacity 栈容量
 * @param elem_size 元素字节数，必须大于 0
 * @param lock_ops 锁操作表；不可为 NULL；lock/unlock 成功须返回 0
 *
 * @return 成功返回栈指针，失败返回 NULL
 *
 * @note 运行期加锁/解锁失败时：写/查接口返回 false，depth/overflow 返回 0，
 *       is_empty/is_full 按保守值 true，void 接口直接返回
 */
jx_stack_threadsafe_t* jx_stack_create_threadsafe_with_ops(
    size_t capacity, size_t elem_size, const jx_lock_ops_t* lock_ops);

/**
 * @brief 销毁线程安全栈
 *
 * @param stack 栈指针（可为 NULL）
 *
 * @note 销毁时须无其他线程正在访问
 */
void jx_stack_destroy_threadsafe(jx_stack_threadsafe_t* stack);

/**
 * @brief 重置栈（清空元素，不清溢出计数）
 *
 * @param stack 栈指针
 */
void jx_stack_reset_threadsafe(jx_stack_threadsafe_t* stack);

/**
 * @brief 检查栈是否为空
 *
 * @param stack 栈指针
 *
 * @return 空或无效为 true
 */
bool jx_stack_is_empty_threadsafe(const jx_stack_threadsafe_t* stack);

/**
 * @brief 获取栈深度
 *
 * @param stack 栈指针
 *
 * @return 元素个数；无效为 0
 */
size_t jx_stack_depth_threadsafe(const jx_stack_threadsafe_t* stack);

/**
 * @brief 检查栈是否已满
 *
 * @param stack 栈指针
 *
 * @return 已满或无效为 true
 */
bool jx_stack_is_full_threadsafe(const jx_stack_threadsafe_t* stack);

/**
 * @brief 查看栈顶（不弹出）
 *
 * @param stack 栈指针
 * @param item 输出元素副本
 *
 * @return 成功 true
 */
bool jx_stack_peek_threadsafe(const jx_stack_threadsafe_t* stack, void** item);

/**
 * @brief 查看指定索引元素（0 为栈底）
 *
 * @param stack 栈指针
 * @param index 索引
 * @param item 输出元素副本
 *
 * @return 成功 true
 */
bool jx_stack_lookup_threadsafe(const jx_stack_threadsafe_t* stack, size_t index,
                                void** item);

/**
 * @brief 覆盖指定索引元素
 *
 * @param stack 栈指针
 * @param index 索引
 * @param item 新内容
 *
 * @return 成功 true
 */
bool jx_stack_replace_threadsafe(jx_stack_threadsafe_t* stack, size_t index,
                                 const void* item);

/**
 * @brief 压栈
 *
 * @param stack 栈指针
 * @param item 元素
 *
 * @return 成功 true；满拒收时累计溢出
 */
bool jx_stack_push_threadsafe(jx_stack_threadsafe_t* stack, const void* item);

/**
 * @brief 弹栈
 *
 * @param stack 栈指针
 * @param item 输出；可为 NULL
 *
 * @return 成功 true
 */
bool jx_stack_pop_threadsafe(jx_stack_threadsafe_t* stack, void** item);

/**
 * @brief 将指定索引元素移到栈顶
 *
 * @param stack 栈指针
 * @param index 索引（不能为栈底 0，除非已在顶）
 *
 * @return 成功 true
 */
bool jx_stack_move_to_top_threadsafe(jx_stack_threadsafe_t* stack, size_t index);

/**
 * @brief 获取满栈拒收压入的累计次数
 *
 * @param stack 栈指针
 *
 * @return 溢出次数
 */
uint32_t jx_stack_get_overflow_count_threadsafe(const jx_stack_threadsafe_t* stack);

/**
 * @brief 清零溢出计数
 *
 * @param stack 栈指针（可为 NULL）
 */
void jx_stack_reset_overflow_count_threadsafe(jx_stack_threadsafe_t* stack);

#ifdef __cplusplus
}
#endif

#endif /* JX_STACK_THREADSAFE_H */
