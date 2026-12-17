/**
 * @file jx_lock.c
 *
 * @brief jx_lock 实现：内置 pthread NORMAL/ERRORCHECK/RECURSIVE 与 ops_by_kind
 *
 * @author zqingquan
 */

// 源文件对应的头文件
#include "jx_lock.h"

// 操作系统/系统头文件
#include <pthread.h>

/**
 * @brief 按指定类型初始化 pthread 互斥锁
 *
 * @param lock 指向 pthread_mutex_t 的存储
 * @param type PTHREAD_MUTEX_* 类型
 *
 * @return 成功 0，失败非 0
 */
static int jx_lock_pthread_init_typed(void* lock, int type)
{
    pthread_mutexattr_t attr;
    int ret;

    if (lock == NULL)
    {
        return -1;
    }

    ret = pthread_mutexattr_init(&attr);
    if (ret != 0)
    {
        return ret;
    }

    ret = pthread_mutexattr_settype(&attr, type);
    if (ret != 0)
    {
        (void)pthread_mutexattr_destroy(&attr);
        return ret;
    }

    ret = pthread_mutex_init((pthread_mutex_t*)lock, &attr);
    (void)pthread_mutexattr_destroy(&attr);
    return ret;
}

/**
 * @brief 初始化 NORMAL pthread 互斥锁
 *
 * @param lock 指向 pthread_mutex_t 的存储
 *
 * @return 成功 0，失败非 0
 */
static int jx_lock_pthread_normal_init(void* lock)
{
    return jx_lock_pthread_init_typed(lock, PTHREAD_MUTEX_NORMAL);
}

/**
 * @brief 初始化 ERRORCHECK pthread 互斥锁
 *
 * @param lock 指向 pthread_mutex_t 的存储
 *
 * @return 成功 0，失败非 0
 */
static int jx_lock_pthread_errorcheck_init(void* lock)
{
    return jx_lock_pthread_init_typed(lock, PTHREAD_MUTEX_ERRORCHECK);
}

/**
 * @brief 初始化 RECURSIVE pthread 互斥锁
 *
 * @param lock 指向 pthread_mutex_t 的存储
 *
 * @return 成功 0，失败非 0
 */
static int jx_lock_pthread_recursive_init(void* lock)
{
    return jx_lock_pthread_init_typed(lock, PTHREAD_MUTEX_RECURSIVE);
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
 *
 * @return 成功 0，失败为 pthread 错误码；lock 为 NULL 时返回 -1
 */
static int jx_lock_pthread_lock(void* lock)
{
    if (lock == NULL)
    {
        return -1;
    }

    return pthread_mutex_lock((pthread_mutex_t*)lock);
}

/**
 * @brief 解锁
 *
 * @param lock 指向 pthread_mutex_t 的存储
 *
 * @return 成功 0，失败为 pthread 错误码；lock 为 NULL 时返回 -1
 */
static int jx_lock_pthread_unlock(void* lock)
{
    if (lock == NULL)
    {
        return -1;
    }

    return pthread_mutex_unlock((pthread_mutex_t*)lock);
}

const jx_lock_ops_t jx_lock_ops_pthread_normal = {
    .lock_size = sizeof(pthread_mutex_t),
    .init = jx_lock_pthread_normal_init,
    .destroy = jx_lock_pthread_destroy,
    .lock = jx_lock_pthread_lock,
    .unlock = jx_lock_pthread_unlock,
};

const jx_lock_ops_t jx_lock_ops_pthread_errorcheck = {
    .lock_size = sizeof(pthread_mutex_t),
    .init = jx_lock_pthread_errorcheck_init,
    .destroy = jx_lock_pthread_destroy,
    .lock = jx_lock_pthread_lock,
    .unlock = jx_lock_pthread_unlock,
};

const jx_lock_ops_t jx_lock_ops_pthread_recursive = {
    .lock_size = sizeof(pthread_mutex_t),
    .init = jx_lock_pthread_recursive_init,
    .destroy = jx_lock_pthread_destroy,
    .lock = jx_lock_pthread_lock,
    .unlock = jx_lock_pthread_unlock,
};

const jx_lock_ops_t* jx_lock_ops_by_kind(jx_lock_kind_t kind)
{
    switch (kind)
    {
        case JX_LOCK_KIND_PTHREAD_NORMAL:
            return &jx_lock_ops_pthread_normal;
        case JX_LOCK_KIND_PTHREAD_ERRORCHECK:
            return &jx_lock_ops_pthread_errorcheck;
        case JX_LOCK_KIND_PTHREAD_RECURSIVE:
            return &jx_lock_ops_pthread_recursive;
        default:
            return NULL;
    }
}

const char* jx_lock_version(void)
{
    return JX_LOCK_VERSION_STRING;
}
