/**
 * @file jx_stack.h
 *
 * @brief 不透明定长栈句柄；内部布局对外隐藏，仅通过 stack_* API 访问
 *
 * @author zqingquan
 */

#ifndef JX_STACK_H
#define JX_STACK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @name 栈模块版本（语义化版本号） */
/**@{*/
#define JX_STACK_VERSION_MAJOR 1 /**< 主版本号 */
#define JX_STACK_VERSION_MINOR 3 /**< 次版本号 */
#define JX_STACK_VERSION_PATCH 0 /**< 修订号 */
#define JX_STACK_VERSION_STRING "1.3.0" /**< 完整版本字符串 */
/**@}*/

typedef struct stack stack_t;

/**
 * @brief 获取栈模块版本字符串
 *
 * @return const char* 版本字符串（如 "1.0.0"），指向静态存储，勿释放
 */
const char* jx_stack_version(void);

/**
 * @brief 创建栈对象
 *
 * @param capacity  栈的容量（最多可存储元素个数），可为0
 * @param elem_size 每个元素的大小（字节数），必须大于0
 *
 * @return stack_t* 成功返回栈指针，失败返回NULL
 *
 * @note 如果 capacity == 0，则只创建栈结构体，不分配数据缓冲区
 * @note 数据缓冲区使用堆内存分配，调用者需使用 stack_destroy 释放
 */
stack_t* stack_create(size_t capacity, size_t elem_size);

/**
 * @brief 销毁栈对象，释放所有相关内存
 *
 * @param stack 要销毁的栈指针（可以为NULL）
 *
 * @note 如果 is_buffer_owner 为 true，则释放数据缓冲区
 * @note 最后释放栈结构体本身
 */
void stack_destroy(stack_t* stack);

/**
 * @brief 重置栈（清空所有元素）
 *
 * @param stack 栈指针
 *
 * @note 只重置深度计数器，不实际释放数据缓冲区内存
 * @note 重置后栈可重新使用，无需重新分配内存
 */
void stack_reset(stack_t* stack);

/**
 * @brief 检查栈是否为空
 *
 * @param stack 栈指针
 *
 * @return true 栈为空（或栈无效），false 栈非空
 */
bool stack_is_empty(const stack_t* stack);

/**
 * @brief 获取栈的当前深度（元素个数）
 *
 * @param stack 栈指针
 *
 * @return size_t 栈中的元素个数，栈无效时返回0
 */
size_t stack_depth(const stack_t* stack);

/**
 * @brief 检查栈是否已满
 *
 * @param stack 栈指针
 *
 * @return true 栈已满（或栈无效），false 未满
 */
bool stack_is_full(const stack_t* stack);

/**
 * @brief 查看栈顶元素（不弹出）
 *
 * @param stack 栈指针
 * @param item  输出参数，存储栈顶元素指针
 *
 * @return true 成功获取，false 失败
 *
 * @note item 中存储的是元素本身的副本（memcpy），而非指向栈内元素的指针
 */
bool stack_peek(const stack_t* stack, void** item);

/**
 * @brief 查看栈中指定位置的元素（不弹出）
 *
 * @param stack 栈指针
 * @param index 元素索引（0 为栈底）
 * @param item  输出参数，存储元素指针
 *
 * @return true 成功获取，false 失败
 *
 * @note item 中存储的是元素本身的副本（memcpy），而非指向栈内元素的指针
 */
bool stack_lookup(const stack_t* stack, size_t index, void** item);

/**
 * @brief 用新内容覆盖栈中指定位置的元素（不改变深度与顺序）
 *
 * @param stack 栈指针
 * @param index 元素索引（0 为栈底）
 * @param item  新元素内容
 *
 * @return true 成功，false 失败（栈无效 / 越界 / item 为 NULL）
 */
bool stack_replace(stack_t* stack, size_t index, const void* item);

/**
 * @brief 压入元素到栈顶
 *
 * @param stack 栈指针
 * @param item  要压入的元素指针
 *
 * @return true 压入成功，false 失败（栈已满或参数无效）
 *
 * @note 通过 memcpy 将元素内容复制到栈中，而非存储指针
 * @note 因已满拒收时累计溢出次数；参数无效不计入溢出
 */
bool stack_push(stack_t* stack, const void* item);

/**
 * @brief 弹出栈顶元素
 *
 * @param stack 栈指针
 * @param item  输出参数，存储弹出的元素指针（可为NULL，表示不保存）
 *
 * @return true 弹出成功，false 失败
 *
 * @note 如果 item 不为 NULL，则通过 memcpy 将弹出的元素复制到 item
 */
bool stack_pop(stack_t* stack, void** item);

/**
 * @brief 将栈中指定索引的元素移动到栈顶
 *
 * @param stack 栈指针
 * @param index 要移动的元素索引（0 为栈底，不能移动栈底元素）
 *
 * @return true 移动成功，false 失败
 *
 * @details 移动逻辑：将 index 位置的元素取出，index 之后的元素向前移动一位，
 *          然后将取出元素放到栈顶。
 *
 * @par 示例
 *  栈初始：[A, B, C, D]（索引 0 为栈底，3 为栈顶）
 *  调用 stack_move_to_top(stack, 1) 后 -> [A, C, D, B]
 *
 * @note 要求元素大小不能超过 STACK_RAISE_MAX_ELEM_SIZE（使用栈上临时缓冲区）
 * @note 如果 index 已经在栈顶，直接返回成功
 */
bool stack_move_to_top(stack_t* stack, size_t index);

/**
 * @brief 获取因栈已满而拒收压入的累计次数
 *
 * @param stack 栈指针
 *
 * @return 溢出次数；stack 无效时为 0（自然回绕为 uint32_t）
 */
uint32_t stack_get_overflow_count(const stack_t* stack);

/**
 * @brief 将栈溢出次数清零
 *
 * @param stack 栈指针（可为 NULL）
 *
 * @note 不清空栈元素；stack_reset 也不清本计数
 */
void stack_reset_overflow_count(stack_t* stack);

#endif /* JX_STACK_H */
