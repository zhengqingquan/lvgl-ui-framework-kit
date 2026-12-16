/**
 * @file jx_queue.c
 *
 * @brief 定长 FIFO 队列实现（环形缓冲区）
 *
 * @author zqingquan
 */

// 源文件对应的头文件
#include "jx_queue.h"

// 标准库
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief 队列内部实现（定长环形缓冲区，仅本文件可见）
 */
struct jx_queue
{
    void* data; /**< 元素存储区（capacity * elem_size 字节），未分配时为 NULL */
    size_t head; /**< 队首元素在 data 中的物理槽位下标 */
    size_t count; /**< 当前元素个数（0 表示空） */
    size_t capacity; /**< 最大可容纳元素个数（0 表示未分配缓冲区） */
    size_t elem_size; /**< 单个元素占用的字节数 */
    bool is_buffer_owner; /**< 为 true 时 jx_queue_destroy 负责释放 data */
    uint32_t overflow_count; /**< enqueue 因已满拒收的累计次数 */
};

/**
 * @brief 将逻辑下标转换为环形缓冲区中的物理下标
 *
 * @param queue         队列指针（须有效且 capacity > 0）
 * @param logical_index 逻辑下标（0 为队首，须小于 count）
 *
 * @return size_t       数据区内的物理槽位下标
 */
static size_t jx_queue_phys_index(const jx_queue_t* queue, size_t logical_index)
{
    return (queue->head + logical_index) % queue->capacity;
}

/**
 * @brief 获取指定逻辑位置元素的可写字节指针
 *
 * @param queue         队列指针（须有效且已分配 data）
 * @param logical_index 逻辑下标（0 为队首）
 *
 * @return unsigned char* 指向该元素首字节的指针
 */
static unsigned char* jx_queue_elem_ptr(jx_queue_t* queue, size_t logical_index)
{
    size_t phys = jx_queue_phys_index(queue, logical_index);

    return (unsigned char*)queue->data + phys * queue->elem_size;
}

/**
 * @brief 获取指定逻辑位置元素的只读字节指针
 *
 * @param queue         队列指针（须有效且已分配 data）
 * @param logical_index 逻辑下标（0 为队首）
 *
 * @return const unsigned char* 指向该元素首字节的只读指针
 */
static const unsigned char* jx_queue_elem_ptr_const(const jx_queue_t* queue,
                                                    size_t logical_index)
{
    size_t phys = jx_queue_phys_index(queue, logical_index);

    return (const unsigned char*)queue->data + phys * queue->elem_size;
}

const char* jx_queue_version(void)
{
    return JX_QUEUE_VERSION_STRING;
}

jx_queue_t* jx_queue_create(size_t capacity, size_t elem_size)
{
    jx_queue_t* queue;
    size_t nbytes;

    if (elem_size == 0U)
    {
        return NULL;
    }

    queue = (jx_queue_t*)malloc(sizeof(jx_queue_t));
    if (queue == NULL)
    {
        return NULL;
    }

    (void)memset(queue, 0, sizeof(jx_queue_t));
    queue->elem_size = elem_size;

    if (capacity == 0U)
    {
        return queue;
    }

    if (capacity > SIZE_MAX / elem_size)
    {
        free(queue);
        return NULL;
    }

    nbytes = capacity * elem_size;
    queue->data = malloc(nbytes);
    if (queue->data == NULL)
    {
        free(queue);
        return NULL;
    }

    queue->capacity = capacity;
    queue->is_buffer_owner = true;
    return queue;
}

void jx_queue_destroy(jx_queue_t* queue)
{
    if (queue == NULL)
    {
        return;
    }

    if (queue->is_buffer_owner && queue->data != NULL)
    {
        free(queue->data);
    }

    free(queue);
}

void jx_queue_reset(jx_queue_t* queue)
{
    if (queue != NULL)
    {
        queue->head = 0U;
        queue->count = 0U;
    }
}

bool jx_queue_is_empty(const jx_queue_t* queue)
{
    return queue == NULL || queue->data == NULL || queue->count == 0U;
}

size_t jx_queue_depth(const jx_queue_t* queue)
{
    if (queue == NULL || queue->data == NULL)
    {
        return 0U;
    }
    return queue->count;
}

bool jx_queue_is_full(const jx_queue_t* queue)
{
    if (queue == NULL || queue->data == NULL)
    {
        return true;
    }
    return queue->count >= queue->capacity;
}

bool jx_queue_peek(const jx_queue_t* queue, void** item)
{
    if (jx_queue_is_empty(queue) || item == NULL)
    {
        return false;
    }
    memcpy((void*)item, jx_queue_elem_ptr_const(queue, 0U), queue->elem_size);
    return true;
}

bool jx_queue_peek_rear(const jx_queue_t* queue, void** item)
{
    if (jx_queue_is_empty(queue) || item == NULL)
    {
        return false;
    }
    memcpy((void*)item,
           jx_queue_elem_ptr_const(queue, queue->count - 1U),
           queue->elem_size);
    return true;
}

bool jx_queue_lookup(const jx_queue_t* queue, size_t index, void** item)
{
    if (queue == NULL || queue->data == NULL || item == NULL || index >= queue->count)
    {
        return false;
    }
    memcpy((void*)item, jx_queue_elem_ptr_const(queue, index), queue->elem_size);
    return true;
}

bool jx_queue_enqueue(jx_queue_t* queue, const void* item)
{
    unsigned char* dst;

    if (queue == NULL || queue->data == NULL || item == NULL)
    {
        return false;
    }

    if (jx_queue_is_full(queue))
    {
        ++queue->overflow_count;
        return false;
    }

    dst = jx_queue_elem_ptr(queue, queue->count);
    memcpy(dst, item, queue->elem_size);
    ++queue->count;
    return true;
}

bool jx_queue_dequeue(jx_queue_t* queue, void** item)
{
    if (jx_queue_is_empty(queue))
    {
        return false;
    }

    if (item != NULL)
    {
        memcpy((void*)item, jx_queue_elem_ptr_const(queue, 0U),
               queue->elem_size);
    }

    queue->head = (queue->head + 1U) % queue->capacity;
    --queue->count;
    return true;
}

uint32_t jx_queue_get_overflow_count(const jx_queue_t* queue)
{
    if (queue == NULL)
    {
        return 0U;
    }
    return queue->overflow_count;
}

void jx_queue_reset_overflow_count(jx_queue_t* queue)
{
    if (queue != NULL)
    {
        queue->overflow_count = 0U;
    }
}
