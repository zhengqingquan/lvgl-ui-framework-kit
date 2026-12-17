/**
 * @file jx_queue_threadsafe.c
 *
 * @brief 线程安全定长 FIFO 队列实现（jx_lock 包装 jx_queue_t）
 *
 * @author zqingquan
 */

// 源文件对应的头文件
#include "jx_queue_threadsafe.h"

// 标准库
#include <stdlib.h>

// 项目其他头文件
#include "jx_queue.h"

/**
 * @brief 线程安全队列内部实现
 */
struct jx_queue_threadsafe
{
    jx_queue_t* inner; /**< 底层单线程队列 */
    const jx_lock_ops_t* lock_ops; /**< 本队列选用的锁 ops */
    void* lock; /**< 按 lock_ops->lock_size 分配的锁对象 */
};

/**
 * @brief 对本队列加锁（queue / lock_ops / lock 已有效）
 *
 * @param queue 队列
 *
 * @return 成功 0，失败非 0
 */
static int threadsafe_lock(jx_queue_threadsafe_t* queue)
{
    return queue->lock_ops->lock(queue->lock);
}

/**
 * @brief 对本队列解锁
 *
 * @param queue 队列
 *
 * @return 成功 0，失败非 0
 */
static int threadsafe_unlock(jx_queue_threadsafe_t* queue)
{
    return queue->lock_ops->unlock(queue->lock);
}

/**
 * @brief const 路径加锁（仅用于读路径；底层锁对象本身非 const）
 *
 * @param queue 队列
 *
 * @return 成功 0，失败非 0
 */
static int threadsafe_lock_const(const jx_queue_threadsafe_t* queue)
{
    return queue->lock_ops->lock(queue->lock);
}

/**
 * @brief const 路径解锁
 *
 * @param queue 队列
 *
 * @return 成功 0，失败非 0
 */
static int threadsafe_unlock_const(const jx_queue_threadsafe_t* queue)
{
    return queue->lock_ops->unlock(queue->lock);
}

const char* jx_queue_threadsafe_version(void)
{
    return JX_QUEUE_THREADSAFE_VERSION_STRING;
}

jx_queue_threadsafe_t* jx_queue_create_threadsafe_with_ops(
    size_t capacity, size_t elem_size, const jx_lock_ops_t* lock_ops)
{
    jx_queue_threadsafe_t* queue;

    if (lock_ops == NULL || lock_ops->lock_size == 0U || lock_ops->init == NULL
        || lock_ops->destroy == NULL || lock_ops->lock == NULL
        || lock_ops->unlock == NULL)
    {
        return NULL;
    }

    queue = (jx_queue_threadsafe_t*)malloc(sizeof(jx_queue_threadsafe_t));
    if (queue == NULL)
    {
        return NULL;
    }

    queue->lock_ops = lock_ops;
    queue->inner = NULL;
    queue->lock = malloc(lock_ops->lock_size);
    if (queue->lock == NULL)
    {
        free(queue);
        return NULL;
    }

    if (lock_ops->init(queue->lock) != 0)
    {
        free(queue->lock);
        free(queue);
        return NULL;
    }

    queue->inner = jx_queue_create(capacity, elem_size);
    if (queue->inner == NULL)
    {
        lock_ops->destroy(queue->lock);
        free(queue->lock);
        free(queue);
        return NULL;
    }

    return queue;
}

jx_queue_threadsafe_t* jx_queue_create_threadsafe(size_t capacity, size_t elem_size,
                                                  jx_lock_kind_t lock_kind)
{
    const jx_lock_ops_t* ops;

    ops = jx_lock_ops_by_kind(lock_kind);
    if (ops == NULL)
    {
        return NULL;
    }

    return jx_queue_create_threadsafe_with_ops(capacity, elem_size, ops);
}

void jx_queue_destroy_threadsafe(jx_queue_threadsafe_t* queue)
{
    if (queue == NULL)
    {
        return;
    }

    if (queue->inner != NULL)
    {
        jx_queue_destroy(queue->inner);
        queue->inner = NULL;
    }

    if (queue->lock_ops != NULL && queue->lock != NULL)
    {
        queue->lock_ops->destroy(queue->lock);
    }
    free(queue->lock);
    free(queue);
}

void jx_queue_reset_threadsafe(jx_queue_threadsafe_t* queue)
{
    if (queue == NULL)
    {
        return;
    }

    if (threadsafe_lock(queue) != 0)
    {
        return;
    }

    jx_queue_reset(queue->inner);
    (void)threadsafe_unlock(queue);
}

bool jx_queue_is_empty_threadsafe(const jx_queue_threadsafe_t* queue)
{
    bool empty;

    if (queue == NULL)
    {
        return true;
    }

    if (threadsafe_lock_const(queue) != 0)
    {
        return true;
    }

    empty = jx_queue_is_empty(queue->inner);
    if (threadsafe_unlock_const(queue) != 0)
    {
        return true;
    }

    return empty;
}

size_t jx_queue_depth_threadsafe(const jx_queue_threadsafe_t* queue)
{
    size_t depth;

    if (queue == NULL)
    {
        return 0U;
    }

    if (threadsafe_lock_const(queue) != 0)
    {
        return 0U;
    }

    depth = jx_queue_depth(queue->inner);
    if (threadsafe_unlock_const(queue) != 0)
    {
        return 0U;
    }

    return depth;
}

bool jx_queue_is_full_threadsafe(const jx_queue_threadsafe_t* queue)
{
    bool full;

    if (queue == NULL)
    {
        return true;
    }

    if (threadsafe_lock_const(queue) != 0)
    {
        return true;
    }

    full = jx_queue_is_full(queue->inner);
    if (threadsafe_unlock_const(queue) != 0)
    {
        return true;
    }

    return full;
}

bool jx_queue_peek_threadsafe(const jx_queue_threadsafe_t* queue, void** item)
{
    bool ok;

    if (queue == NULL)
    {
        return false;
    }

    if (threadsafe_lock_const(queue) != 0)
    {
        return false;
    }

    ok = jx_queue_peek(queue->inner, item);
    if (threadsafe_unlock_const(queue) != 0)
    {
        return false;
    }

    return ok;
}

bool jx_queue_peek_rear_threadsafe(const jx_queue_threadsafe_t* queue, void** item)
{
    bool ok;

    if (queue == NULL)
    {
        return false;
    }

    if (threadsafe_lock_const(queue) != 0)
    {
        return false;
    }

    ok = jx_queue_peek_rear(queue->inner, item);
    if (threadsafe_unlock_const(queue) != 0)
    {
        return false;
    }

    return ok;
}

bool jx_queue_lookup_threadsafe(const jx_queue_threadsafe_t* queue, size_t index,
                                void** item)
{
    bool ok;

    if (queue == NULL)
    {
        return false;
    }

    if (threadsafe_lock_const(queue) != 0)
    {
        return false;
    }

    ok = jx_queue_lookup(queue->inner, index, item);
    if (threadsafe_unlock_const(queue) != 0)
    {
        return false;
    }

    return ok;
}

bool jx_queue_enqueue_threadsafe(jx_queue_threadsafe_t* queue, const void* item)
{
    bool ok;

    if (queue == NULL)
    {
        return false;
    }

    if (threadsafe_lock(queue) != 0)
    {
        return false;
    }

    ok = jx_queue_enqueue(queue->inner, item);
    if (threadsafe_unlock(queue) != 0)
    {
        return false;
    }

    return ok;
}

bool jx_queue_dequeue_threadsafe(jx_queue_threadsafe_t* queue, void** item)
{
    bool ok;

    if (queue == NULL)
    {
        return false;
    }

    if (threadsafe_lock(queue) != 0)
    {
        return false;
    }

    ok = jx_queue_dequeue(queue->inner, item);
    if (threadsafe_unlock(queue) != 0)
    {
        return false;
    }

    return ok;
}

uint32_t jx_queue_get_overflow_count_threadsafe(const jx_queue_threadsafe_t* queue)
{
    uint32_t n;

    if (queue == NULL)
    {
        return 0U;
    }

    if (threadsafe_lock_const(queue) != 0)
    {
        return 0U;
    }

    n = jx_queue_get_overflow_count(queue->inner);
    if (threadsafe_unlock_const(queue) != 0)
    {
        return 0U;
    }

    return n;
}

void jx_queue_reset_overflow_count_threadsafe(jx_queue_threadsafe_t* queue)
{
    if (queue == NULL)
    {
        return;
    }

    if (threadsafe_lock(queue) != 0)
    {
        return;
    }

    jx_queue_reset_overflow_count(queue->inner);
    (void)threadsafe_unlock(queue);
}
