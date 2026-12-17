/**
 * @file jx_lock.c
 *
 * @brief jx_lock 实现：内置 pthread_mutex 与 ops_by_kind
 *
 * @author zqingquan
 */

// 源文件对应的头文件
#include "jx_lock.h"

// 操作系统/系统头文件
#include <pthread.h>

/**
 * @brief 初始化 pthread 互斥锁
 *
 * @param lock 指向 pthread_mutex_t 的存储
 *
 * @return 成功 0，失败非 0
 */
static int jx_lock_pthread_init(void* lock)
{
    if (lock == NULL)
    {
        return -1;
    }

    return pthread_mutex_init((pthread_mutex_t*)lock, NULL);
}

/**
 * @brief 销毁 pthread 互斥锁
 *
 * @param lock 指向 pthread_mutex_t 的存储
 */
static void jx_lock_pthread_destroy(void* lock)
{
    if (lock == NULL)
    {
        return;
    }

    (void)pthread_mutex_destroy((pthread_mutex_t*)lock);
}

/**
 * @brief 加锁
 *
 * @param lock 指向 pthread_mutex_t 的存储
 */
static void jx_lock_pthread_lock(void* lock)
{
    (void)pthread_mutex_lock((pthread_mutex_t*)lock);
}

/**
 * @brief 解锁
 *
 * @param lock 指向 pthread_mutex_t 的存储
 */
static void jx_lock_pthread_unlock(void* lock)
{
    (void)pthread_mutex_unlock((pthread_mutex_t*)lock);
}

const jx_lock_ops_t jx_lock_ops_pthread = {
    .lock_size = sizeof(pthread_mutex_t),
    .init = jx_lock_pthread_init,
    .destroy = jx_lock_pthread_destroy,
    .lock = jx_lock_pthread_lock,
    .unlock = jx_lock_pthread_unlock,
};

const jx_lock_ops_t* jx_lock_ops_by_kind(jx_lock_kind_t kind)
{
    switch (kind)
    {
        case JX_LOCK_KIND_PTHREAD:
            return &jx_lock_ops_pthread;
        default:
            return NULL;
    }
}

const char* jx_lock_version(void)
{
    return JX_LOCK_VERSION_STRING;
}
