/**
 * @file jx_lock.h
 *
 * @brief 可插拔互斥锁抽象：供 jx_queue / jx_stack 等 threadsafe 包装共用
 *
 * @author zqingquan
 */

#ifndef JX_LOCK_H
#define JX_LOCK_H

// 标准库
#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

/** @name jx_lock 模块版本（语义化版本号） */
/**@{*/
#define JX_LOCK_VERSION_MAJOR 2 /**< 主版本号 */
#define JX_LOCK_VERSION_MINOR 0 /**< 次版本号 */
#define JX_LOCK_VERSION_PATCH 0 /**< 修订号 */
#define JX_LOCK_VERSION_STRING "2.0.0" /**< 完整版本字符串 */
/**@}*/

/**
 * @brief 内置锁类型（创建 threadsafe 容器时选用）
 */
typedef enum jx_lock_kind
{
    JX_LOCK_KIND_PTHREAD_NORMAL = 0, /**< POSIX NORMAL pthread_mutex */
    JX_LOCK_KIND_PTHREAD_ERRORCHECK, /**< POSIX ERRORCHECK pthread_mutex */
    JX_LOCK_KIND_PTHREAD_RECURSIVE /**< POSIX RECURSIVE pthread_mutex */
} jx_lock_kind_t;

/**
 * @brief 一把锁的操作表；自定义 RTOS 锁可实现本结构并 create_with_ops
 *
 * init/lock/unlock 成功均返回 0，失败非 0；lock/unlock 须成对；
 * 非递归除非选用 RECURSIVE 或实现方另行保证。
 */
typedef struct jx_lock_ops
{
    size_t lock_size; /**< lock 对象字节数（create 时按此分配） */
    int (*init)(void* lock); /**< 初始化；成功 0 */
    void (*destroy)(void* lock); /**< 销毁；未 init 成功时勿调 */
    int (*lock)(void* lock); /**< 加锁；成功 0（ERRORCHECK 误用可返回非 0） */
    int (*unlock)(void* lock); /**< 解锁；成功 0 */
} jx_lock_ops_t;

/** POSIX NORMAL pthread_mutex，与 JX_LOCK_KIND_PTHREAD_NORMAL 对应 */
extern const jx_lock_ops_t jx_lock_ops_pthread_normal;

/** POSIX ERRORCHECK pthread_mutex，与 JX_LOCK_KIND_PTHREAD_ERRORCHECK 对应 */
extern const jx_lock_ops_t jx_lock_ops_pthread_errorcheck;

/** POSIX RECURSIVE pthread_mutex，与 JX_LOCK_KIND_PTHREAD_RECURSIVE 对应 */
extern const jx_lock_ops_t jx_lock_ops_pthread_recursive;

/**
 * @brief 按内置锁类型取 ops 表
 *
 * @param kind 锁类型
 *
 * @return 对应 ops；未知 kind 返回 NULL
 */
const jx_lock_ops_t* jx_lock_ops_by_kind(jx_lock_kind_t kind);

/**
 * @brief 获取 jx_lock 模块版本字符串
 *
 * @return 版本字符串，指向静态存储，勿释放
 */
const char* jx_lock_version(void);

#ifdef __cplusplus
}
#endif

#endif /* JX_LOCK_H */
