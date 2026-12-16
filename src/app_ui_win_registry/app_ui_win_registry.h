/**
 * @file app_ui_win_registry.h
 *
 * @brief 窗口 ops 登记表：按 win_id 登记，并提供 id / name / ops 互查
 */

#ifndef APP_UI_WIN_REGISTRY_H
#define APP_UI_WIN_REGISTRY_H

// 标准库
#include <stdbool.h>
#include <stddef.h>

// 项目其他头文件
#include "app_ui_win_registry/app_ui_win_registry_list.h"
#include "app_ui_event/app_ui_event.h"

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 单窗口生命周期回调与元数据（由层栈在压栈 / 切顶 / 出栈时调用）
 *
 * open_args 为当次回调可见的打开参数副本（show_win 入队时拷贝的内容）；无参时为 NULL。
 * 仅在当次回调执行期间有效，勿 free 栈项缓冲指针，勿跨回调缓存该指针。
 * 同一 win_id 再次 show 会覆写栈项内参数并再调 on_activate（不重跑 on_create）；窗口应能按新参刷新。
 * 深层资源释放由 show_win 当次传入的 release 回调托管，见 app_ui_win_manage_deferred.h。
 */
typedef struct app_ui_win_registry_ops
{
    app_ui_win_id_t win_id; /**< 登记键；须 < APP_UI_WIN_ID_COUNT */
    void (*on_create)(app_ui_win_id_t win_id, const void* open_args); /**< 首次压栈 */
    void (*on_activate)(app_ui_win_id_t win_id, const void* open_args); /**< 成为栈顶；含再次 show 换参 */
    void (*on_deactivate)(app_ui_win_id_t win_id, const void* open_args); /**< 失去栈顶 */
    void (*on_destroy)(app_ui_win_id_t win_id, const void* open_args); /**< 出栈销毁前 */
    bool (*on_event)(const app_ui_event_t* e); /**< true=已处理；勿释放 evt_param；top_down 遇 true 停止 */
    const char* win_name; /**< 逻辑名；允许重名；可为 NULL */
} app_ui_win_registry_ops_t;

/**
 * @brief 按 ops->win_id 写入登记表；已占用的 id 不会覆盖
 *
 * @param ops 非 NULL；win_id 须 < APP_UI_WIN_ID_COUNT；各回调与 win_name 均可为 NULL
 *
 * @return 成功 true；ops 非法、id 越界或该 id 已登记为 false
 */
bool app_ui_win_registry_register(const app_ui_win_registry_ops_t* ops);

/**
 * @brief 清空全部登记项；清空后同一 id 可再次 register
 */
void app_ui_win_registry_reset(void);

/**
 * @brief 按 win_id 取已登记的 ops
 *
 * @param win_id 窗口 ID
 *
 * @return 已登记 ops；越界或该 id 未登记为 NULL
 */
const app_ui_win_registry_ops_t* app_ui_win_registry_find_ops_by_id(app_ui_win_id_t win_id);

/**
 * @brief 指定 win_id 是否已登记
 *
 * @param win_id 窗口 ID
 *
 * @return 已登记 true；越界或未登记 false
 */
bool app_ui_win_registry_is_registered(app_ui_win_id_t win_id);

/**
 * @brief 按 win_id 取已登记窗口的逻辑名
 *
 * @param win_id 窗口 ID
 *
 * @return win_name；越界、未登记或登记时未设名为 NULL
 */
const char* app_ui_win_registry_get_name(app_ui_win_id_t win_id);

/**
 * @brief 按逻辑名收集全部匹配的 ops（含重名）
 *
 * 结果按 win_id 升序写出；不分配内存，写出的指针勿 free。
 * out_ops 为 NULL 或 capacity 为 0 时仅统计命中数。
 *
 * @param name 逻辑名；NULL 返回 0
 * @param out_ops 输出缓冲；可为 NULL（仅统计）
 * @param capacity 缓冲容量；可为 0（仅统计）
 *
 * @return 总命中数（可大于 capacity）；实际写入量为 min(命中数, capacity)
 */
size_t app_ui_win_registry_find_ops_by_name(const char* name,
                                            const app_ui_win_registry_ops_t** out_ops,
                                            size_t capacity);

/**
 * @brief 按逻辑名收集全部匹配的 win_id（含重名）
 *
 * 结果按 win_id 升序写出；不分配内存。
 * out_ids 为 NULL 或 capacity 为 0 时仅统计命中数。
 *
 * @param name 逻辑名；NULL 返回 0
 * @param out_ids 输出缓冲；可为 NULL（仅统计）
 * @param capacity 缓冲容量；可为 0（仅统计）
 *
 * @return 总命中数（可大于 capacity）；实际写入量为 min(命中数, capacity)
 */
size_t app_ui_win_registry_find_ids_by_name(const char* name, app_ui_win_id_t* out_ids,
                                            size_t capacity);

/**
 * @brief 从 ops 结构体读取 win_id（不查登记表）
 *
 * @param ops 可为 NULL
 *
 * @return ops->win_id；ops 为 NULL 或 id 越界为 APP_UI_WIN_ID_INVALID
 */
app_ui_win_id_t app_ui_win_registry_find_id_by_ops(const app_ui_win_registry_ops_t* ops);

/**
 * @brief 从 ops 结构体读取逻辑名（不查登记表）
 *
 * @param ops 可为 NULL
 *
 * @return ops->win_name；ops 为 NULL 或未设名为 NULL
 */
const char* app_ui_win_registry_ops_get_name(const app_ui_win_registry_ops_t* ops);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_WIN_REGISTRY_H */
