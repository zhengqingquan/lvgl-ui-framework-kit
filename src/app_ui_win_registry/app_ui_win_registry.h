/**
 * @file app_ui_win_registry.h
 *
 * @brief 窗口登记：ops 回调与按 id/name 查找
 */

#ifndef APP_UI_WIN_REGISTRY_H
#define APP_UI_WIN_REGISTRY_H

// 标准库
#include <stdbool.h>

// 项目其他头文件
#include "app_ui_win_registry/app_ui_win_registry_list.h"
#include "app_ui_event/app_ui_event.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 单层回调与元数据（on_create 仅首次压栈；on_activate 每次成为栈顶）
 */
typedef struct app_ui_win_registry_ops
{
    void (*on_create)(void* user_data); /**< 首次压栈；user_data 来自 show_win */
    void (*on_activate)(void); /**< 成为栈顶（新建、提升或关闭露出） */
    void (*on_deactivate)(void); /**< 失去栈顶 */
    void (*on_destroy)(void); /**< 从栈移除前销毁 */
    bool (*on_event)(const app_ui_event_t* e); /**< 返回 true 表示已处理（top_down 时停止传播） */
    const char* win_name; /**< 逻辑名称，用于按名查找 */
    bool win_create_at_boot; /**< 是否在启动时作为根窗口创建 */
    void* win_boot_user_data; /**< 启动创建时传给 on_create 的数据 */
} app_ui_win_registry_ops_t;

/**
 * @brief 按 win_id 登记 ops（宿主在 init 中显式调用）
 *
 * @param win_id 层 ID（须 < APP_UI_WIN_ID_COUNT）
 * @param ops 非 NULL；各回调均可为 NULL
 *
 * @return 成功 true；id 非法、ops 为 NULL、或该 id 已登记则 false（不覆盖）
 */
bool app_ui_win_registry_register(app_ui_win_id_t win_id, const app_ui_win_registry_ops_t* ops);

/**
 * @brief 重置登记表，清空所有 ops（之后可再次 register 同一 id）
 */
void app_ui_win_registry_reset(void);

/**
 * @brief 按 win_id 查找已登记的 ops
 *
 * @param win_id 层 ID
 *
 * @return 已登记 ops；未知或未登记为 NULL
 */
const app_ui_win_registry_ops_t* app_ui_win_registry_find_ops_by_id(app_ui_win_id_t win_id);

/**
 * @brief 按 win_name 查找 ops
 *
 * @param name 逻辑名称；NULL 时返回 NULL
 *
 * @return 匹配的 ops；未找到为 NULL
 */
const app_ui_win_registry_ops_t* app_ui_win_registry_find_ops_by_name(const char* name);

/**
 * @brief 取已登记窗口的逻辑名
 *
 * @param win_id 层 ID
 *
 * @return ops->win_name；未登记或未设名为 NULL
 */
const char* app_ui_win_registry_get_name(app_ui_win_id_t win_id);

/**
 * @brief 从 ops 取逻辑名（不查表）
 *
 * @param ops 可为 NULL
 *
 * @return ops->win_name；ops 或名为 NULL 时返回 NULL
 */
const char* app_ui_win_registry_ops_get_name(const app_ui_win_registry_ops_t* ops);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_WIN_REGISTRY_H */
