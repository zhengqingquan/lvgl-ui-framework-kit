/**
 * @file jx_stack_threadsafe.c
 *
 * @brief 线程安全定长栈实现（jx_lock 包装 stack_t）
 *
 * @author zqingquan
 */

// 源文件对应的头文件
#include "jx_stack_threadsafe.h"

// 标准库
#include <stdlib.h>

// 项目其他头文件
#include "jx_stack.h"

/**
 * @brief 线程安全栈内部实现
 */
struct jx_stack_threadsafe
{
    stack_t* inner; /**< 底层单线程栈 */
    const jx_lock_ops_t* lock_ops; /**< 本栈选用的锁 ops */
    void* lock; /**< 按 lock_ops->lock_size 分配的锁对象 */
};

/**
 * @brief 对本栈加锁
 *
 * @param stack 栈
 *
 * @return 成功 0，失败非 0
 */
static int threadsafe_lock(jx_stack_threadsafe_t* stack)
{
    return stack->lock_ops->lock(stack->lock);
}

/**
 * @brief 对本栈解锁
 *
 * @param stack 栈
 *
 * @return 成功 0，失败非 0
 */
static int threadsafe_unlock(jx_stack_threadsafe_t* stack)
{
    return stack->lock_ops->unlock(stack->lock);
}

/**
 * @brief const 路径加锁
 *
 * @param stack 栈
 *
 * @return 成功 0，失败非 0
 */
static int threadsafe_lock_const(const jx_stack_threadsafe_t* stack)
{
    return stack->lock_ops->lock(stack->lock);
}

/**
 * @brief const 路径解锁
 *
 * @param stack 栈
 *
 * @return 成功 0，失败非 0
 */
static int threadsafe_unlock_const(const jx_stack_threadsafe_t* stack)
{
    return stack->lock_ops->unlock(stack->lock);
}

const char* jx_stack_threadsafe_version(void)
{
    return JX_STACK_THREADSAFE_VERSION_STRING;
}

jx_stack_threadsafe_t* jx_stack_create_threadsafe_with_ops(
    size_t capacity, size_t elem_size, const jx_lock_ops_t* lock_ops)
{
    jx_stack_threadsafe_t* stack;

    if (lock_ops == NULL || lock_ops->lock_size == 0U || lock_ops->init == NULL
        || lock_ops->destroy == NULL || lock_ops->lock == NULL
        || lock_ops->unlock == NULL)
    {
        return NULL;
    }

    stack = (jx_stack_threadsafe_t*)malloc(sizeof(jx_stack_threadsafe_t));
    if (stack == NULL)
    {
        return NULL;
    }

    stack->lock_ops = lock_ops;
    stack->inner = NULL;
    stack->lock = malloc(lock_ops->lock_size);
    if (stack->lock == NULL)
    {
        free(stack);
        return NULL;
    }

    if (lock_ops->init(stack->lock) != 0)
    {
        free(stack->lock);
        free(stack);
        return NULL;
    }

    stack->inner = stack_create(capacity, elem_size);
    if (stack->inner == NULL)
    {
        lock_ops->destroy(stack->lock);
        free(stack->lock);
        free(stack);
        return NULL;
    }

    return stack;
}

jx_stack_threadsafe_t* jx_stack_create_threadsafe(size_t capacity, size_t elem_size,
                                                  jx_lock_kind_t lock_kind)
{
    const jx_lock_ops_t* ops;

    ops = jx_lock_ops_by_kind(lock_kind);
    if (ops == NULL)
    {
        return NULL;
    }

    return jx_stack_create_threadsafe_with_ops(capacity, elem_size, ops);
}

void jx_stack_destroy_threadsafe(jx_stack_threadsafe_t* stack)
{
    if (stack == NULL)
    {
        return;
    }

    if (stack->inner != NULL)
    {
        stack_destroy(stack->inner);
        stack->inner = NULL;
    }

    if (stack->lock_ops != NULL && stack->lock != NULL)
    {
        stack->lock_ops->destroy(stack->lock);
    }
    free(stack->lock);
    free(stack);
}

void jx_stack_reset_threadsafe(jx_stack_threadsafe_t* stack)
{
    if (stack == NULL)
    {
        return;
    }

    if (threadsafe_lock(stack) != 0)
    {
        return;
    }

    stack_reset(stack->inner);
    (void)threadsafe_unlock(stack);
}

bool jx_stack_is_empty_threadsafe(const jx_stack_threadsafe_t* stack)
{
    bool empty;

    if (stack == NULL)
    {
        return true;
    }

    if (threadsafe_lock_const(stack) != 0)
    {
        return true;
    }

    empty = stack_is_empty(stack->inner);
    if (threadsafe_unlock_const(stack) != 0)
    {
        return true;
    }

    return empty;
}

size_t jx_stack_depth_threadsafe(const jx_stack_threadsafe_t* stack)
{
    size_t depth;

    if (stack == NULL)
    {
        return 0U;
    }

    if (threadsafe_lock_const(stack) != 0)
    {
        return 0U;
    }

    depth = stack_depth(stack->inner);
    if (threadsafe_unlock_const(stack) != 0)
    {
        return 0U;
    }

    return depth;
}

bool jx_stack_is_full_threadsafe(const jx_stack_threadsafe_t* stack)
{
    bool full;

    if (stack == NULL)
    {
        return true;
    }

    if (threadsafe_lock_const(stack) != 0)
    {
        return true;
    }

    full = stack_is_full(stack->inner);
    if (threadsafe_unlock_const(stack) != 0)
    {
        return true;
    }

    return full;
}

bool jx_stack_peek_threadsafe(const jx_stack_threadsafe_t* stack, void** item)
{
    bool ok;

    if (stack == NULL)
    {
        return false;
    }

    if (threadsafe_lock_const(stack) != 0)
    {
        return false;
    }

    ok = stack_peek(stack->inner, item);
    if (threadsafe_unlock_const(stack) != 0)
    {
        return false;
    }

    return ok;
}

bool jx_stack_lookup_threadsafe(const jx_stack_threadsafe_t* stack, size_t index,
                                void** item)
{
    bool ok;

    if (stack == NULL)
    {
        return false;
    }

    if (threadsafe_lock_const(stack) != 0)
    {
        return false;
    }

    ok = stack_lookup(stack->inner, index, item);
    if (threadsafe_unlock_const(stack) != 0)
    {
        return false;
    }

    return ok;
}

bool jx_stack_replace_threadsafe(jx_stack_threadsafe_t* stack, size_t index,
                                 const void* item)
{
    bool ok;

    if (stack == NULL)
    {
        return false;
    }

    if (threadsafe_lock(stack) != 0)
    {
        return false;
    }

    ok = stack_replace(stack->inner, index, item);
    if (threadsafe_unlock(stack) != 0)
    {
        return false;
    }

    return ok;
}

bool jx_stack_push_threadsafe(jx_stack_threadsafe_t* stack, const void* item)
{
    bool ok;

    if (stack == NULL)
    {
        return false;
    }

    if (threadsafe_lock(stack) != 0)
    {
        return false;
    }

    ok = stack_push(stack->inner, item);
    if (threadsafe_unlock(stack) != 0)
    {
        return false;
    }

    return ok;
}

bool jx_stack_pop_threadsafe(jx_stack_threadsafe_t* stack, void** item)
{
    bool ok;

    if (stack == NULL)
    {
        return false;
    }

    if (threadsafe_lock(stack) != 0)
    {
        return false;
    }

    ok = stack_pop(stack->inner, item);
    if (threadsafe_unlock(stack) != 0)
    {
        return false;
    }

    return ok;
}

bool jx_stack_move_to_top_threadsafe(jx_stack_threadsafe_t* stack, size_t index)
{
    bool ok;

    if (stack == NULL)
    {
        return false;
    }

    if (threadsafe_lock(stack) != 0)
    {
        return false;
    }

    ok = stack_move_to_top(stack->inner, index);
    if (threadsafe_unlock(stack) != 0)
    {
        return false;
    }

    return ok;
}

uint32_t jx_stack_get_overflow_count_threadsafe(const jx_stack_threadsafe_t* stack)
{
    uint32_t n;

    if (stack == NULL)
    {
        return 0U;
    }

    if (threadsafe_lock_const(stack) != 0)
    {
        return 0U;
    }

    n = stack_get_overflow_count(stack->inner);
    if (threadsafe_unlock_const(stack) != 0)
    {
        return 0U;
    }

    return n;
}

void jx_stack_reset_overflow_count_threadsafe(jx_stack_threadsafe_t* stack)
{
    if (stack == NULL)
    {
        return;
    }

    if (threadsafe_lock(stack) != 0)
    {
        return;
    }

    stack_reset_overflow_count(stack->inner);
    (void)threadsafe_unlock(stack);
}
