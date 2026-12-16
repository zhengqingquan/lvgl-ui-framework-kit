/**
 * @file jx_stack.c
 *
 * @brief 定长 LIFO 栈实现
 *
 * @author zqingquan
 */

// 源文件对应的头文件
#include "jx_stack.h"

// 标准库
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// 移动元素到栈顶时的临时缓冲区最大元素大小限制（防止栈溢出）
#ifndef STACK_RAISE_MAX_ELEM_SIZE
#define STACK_RAISE_MAX_ELEM_SIZE 4096u
#endif

/**
 * @brief 栈结构体定义（不透明类型，对外部隐藏实现细节）
 */
struct stack
{
    void* data; /**< 栈数据存储区的指针（动态分配的数组） */
    size_t depth; /**< 当前栈中的元素个数（栈深度） */
    size_t capacity; /**< 栈的最大容量（最多可存储元素个数） */
    size_t elem_size; /**< 每个元素的大小（字节数） */
    bool is_buffer_owner; /**< 是否拥有数据缓冲区所有权（决定销毁时是否释放） */
    uint32_t overflow_count; /**< push 因已满拒收的累计次数 */
};

/**
 * @brief 获取栈中指定索引位置的元素指针（可修改版本）
 *
 * @param stack 栈指针
 * @param index 元素索引（0 表示栈底，depth-1 表示栈顶）
 *
 * @return unsigned char* 元素的内存地址（字节指针，便于指针运算）
 *
 * @note 此函数不进行边界检查，调用前需确保参数有效
 */
static unsigned char* stack_elem_ptr(stack_t* stack, size_t index)
{
    return (unsigned char*)stack->data + index * stack->elem_size;
}

/**
 * @brief 获取栈中指定索引位置的元素指针（只读版本）
 *
 * @param stack 栈指针（常量）
 * @param index 元素索引（0 表示栈底，depth-1 表示栈顶）
 *
 * @return const unsigned char* 元素的内存地址（只读）
 *
 * @note 此函数不进行边界检查，调用前需确保参数有效
 */
static const unsigned char* stack_elem_ptr_const(const stack_t* stack, size_t index)
{
    return (const unsigned char*)stack->data + index * stack->elem_size;
}

const char* jx_stack_version(void)
{
    return JX_STACK_VERSION_STRING;
}

stack_t* stack_create(size_t capacity, size_t elem_size)
{
    stack_t* stack;
    size_t nbytes;

    // 元素大小不能为0
    if (elem_size == 0U)
    {
        return NULL;
    }

    // 分配栈结构体内存
    stack = (stack_t*)malloc(sizeof(stack_t));
    if (stack == NULL)
    {
        return NULL;
    }

    // 初始化栈结构体为零值
    (void)memset(stack, 0, sizeof(stack_t));
    // 设置元素大小
    stack->elem_size = elem_size;

    // 如果容量为0，只返回栈结构体（不分配数据缓冲区）
    if (capacity == 0U)
    {
        return stack;
    }

    // 检查容量是否会导致整数溢出
    if (capacity > SIZE_MAX / elem_size)
    {
        free(stack);
        return NULL;
    }

    // 分配数据缓冲区
    nbytes = capacity * elem_size;
    stack->data = malloc(nbytes);
    if (stack->data == NULL)
    {
        free(stack);
        return NULL;
    }

    stack->capacity = capacity;
    stack->is_buffer_owner = true; // 标记为拥有缓冲区所有权
    return stack;
}

void stack_destroy(stack_t* stack)
{
    if (stack == NULL)
    {
        return;
    }

    // 如果栈拥有缓冲区所有权，则释放数据缓冲区
    if (stack->is_buffer_owner && stack->data != NULL)
    {
        free(stack->data);
    }

    // 释放栈结构体
    free(stack);
}

void stack_reset(stack_t* stack)
{
    if (stack != NULL)
    {
        stack->depth = 0U;
    }
}

bool stack_is_empty(const stack_t* stack)
{
    return stack == NULL || stack->data == NULL || stack->depth == 0U;
}

size_t stack_depth(const stack_t* stack)
{
    if (stack == NULL || stack->data == NULL)
    {
        return 0U;
    }
    return stack->depth;
}

bool stack_is_full(const stack_t* stack)
{
    if (stack == NULL || stack->data == NULL)
    {
        return true;
    }
    return stack->depth >= stack->capacity;
}

bool stack_peek(const stack_t* stack, void** item)
{
    if (stack == NULL || stack->data == NULL || stack->depth == 0U || item == NULL)
    {
        return false;
    }
    memcpy((void*)item, stack_elem_ptr_const(stack, stack->depth - 1U), stack->elem_size);
    return true;
}

bool stack_lookup(const stack_t* stack, size_t index, void** item)
{
    if (stack == NULL || stack->data == NULL || item == NULL || index >= stack->depth)
    {
        return false;
    }
    memcpy((void*)item, stack_elem_ptr_const(stack, index), stack->elem_size);
    return true;
}

bool stack_replace(stack_t* stack, size_t index, const void* item)
{
    if (stack == NULL || stack->data == NULL || item == NULL || index >= stack->depth)
    {
        return false;
    }
    memcpy(stack_elem_ptr(stack, index), item, stack->elem_size);
    return true;
}

bool stack_push(stack_t* stack, const void* item)
{
    unsigned char* dst;

    if (stack == NULL || stack->data == NULL || item == NULL)
    {
        return false;
    }

    if (stack_is_full(stack))
    {
        ++stack->overflow_count;
        return false;
    }

    dst = stack_elem_ptr(stack, stack->depth);
    memcpy(dst, item, stack->elem_size);
    ++stack->depth;
    return true;
}

bool stack_pop(stack_t* stack, void** item)
{
    if (stack == NULL || stack->data == NULL || stack->depth == 0U)
    {
        return false;
    }

    --stack->depth;
    if (item != NULL)
    {
        memcpy((void*)item, stack_elem_ptr_const(stack, stack->depth), stack->elem_size);
    }
    return true;
}

bool stack_move_to_top(stack_t* stack, size_t index)
{
    size_t d;
    size_t es;
    unsigned char* base;

    if (stack == NULL || stack->data == NULL)
    {
        return false;
    }

    d = stack->depth;
    es = stack->elem_size;
    if (d < 2U || index == 0U || index >= d || es > STACK_RAISE_MAX_ELEM_SIZE)
    {
        return false;
    }

    if (index == d - 1U)
    {
        return true;
    }

    base = stack_elem_ptr(stack, 0);

    {
        unsigned char saved[STACK_RAISE_MAX_ELEM_SIZE];

        memcpy(saved, base + index * es, es);
        memmove(base + index * es, base + (index + 1U) * es, (d - 1U - index) * es);
        memcpy(base + (d - 1U) * es, saved, es);
    }

    return true;
}

uint32_t stack_get_overflow_count(const stack_t* stack)
{
    if (stack == NULL)
    {
        return 0U;
    }
    return stack->overflow_count;
}

void stack_reset_overflow_count(stack_t* stack)
{
    if (stack != NULL)
    {
        stack->overflow_count = 0U;
    }
}
