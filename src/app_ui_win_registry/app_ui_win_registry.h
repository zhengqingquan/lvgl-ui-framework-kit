/**
 * @file app_ui_win_registry.h
 *
 * @brief 窗口登记表：层回调与全局表查找
 */

#ifndef APP_APP_UI_WIN_REGISTRY_H
#define APP_APP_UI_WIN_REGISTRY_H

// 标准库
#include <stdbool.h>

// 项目其他头文件
#include "app_ui_win_registry/app_ui_win_registry_list.h"
#include "app_event/app_event.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 单层回调与元数据（on_create 仅首次压栈；on_activate 每次成为栈顶）
 */
typedef struct app_ui_win_registry_ops {
	void (*on_create)(void * user_data);		/**< 首次压栈；user_data 来自 show_win */
	void (*on_activate)(void);			/**< 成为栈顶（新建、提升或关闭露出） */
	void (*on_deactivate)(void);			/**< 失去栈顶 */
	void (*on_destroy)(void);			/**< 从栈移除前销毁 */
	bool (*on_event)(const app_ui_event_t * e);	/**< 返回 true 表示已处理（top_down 时停止传播） */
	const char * win_name;				/**< 逻辑名称，用于按名查找 */
	bool win_create_at_boot;			/**< 是否在启动时作为根窗口创建 */
	void * win_boot_user_data;			/**< 启动创建时传给 on_create 的数据 */
} app_ui_win_registry_ops_t;

/**
 * @brief 各界面登记入口；在 app_ui_win_register_all 期间调用 app_ui_win_register
 */
typedef void (*app_ui_win_register_callback)(void);

/**
 * @brief 登记表一行：层 ID、登记回调、登记完成后的 ops
 */
typedef struct app_ui_win_registry {
	app_ui_win_id_t id;				/**< 与 registry_list 表项一致的层 ID */
	app_ui_win_register_callback register_callback;	/**< 非 NULL 时参与 register_all */
	const app_ui_win_registry_ops_t * ops;		/**< register 写入；未登记为 NULL */
} app_ui_win_registry_t;

/**
 * @brief 内置登记表，长度 APP_UI_WIN_ID_COUNT；ops 可在运行时写入
 */
extern app_ui_win_registry_t g_app_ui_win_registry_list[APP_UI_WIN_ID_COUNT];

/**
 * @brief 将 ops 写入当前 register_all 正在处理的那一行
 *
 * @param ops 非 NULL，否则忽略；各回调均可为 NULL
 */
void app_ui_win_register(const app_ui_win_registry_ops_t * ops);

/**
 * @brief 按表顺序登记：先清空各行 ops，再调用非 NULL 的 register_callback
 */
void app_ui_win_register_all(void);

/**
 * @brief 重置登记表，清空所有 ops
 */
void app_ui_win_registry_reset(void);

/**
 * @brief 按 win_id 查找已登记的 ops
 *
 * @param win_id 层 ID
 *
 * @return 已登记 ops；未知或未登记为 NULL
 */
const app_ui_win_registry_ops_t * app_ui_win_registry_find_ops_by_id(app_ui_win_id_t win_id);

/**
 * @brief 按 win_name 查找 ops
 *
 * @param name 逻辑名称；NULL 时返回 NULL
 *
 * @return 匹配的 ops；未找到为 NULL
 */
const app_ui_win_registry_ops_t * app_ui_win_registry_find_ops_by_name(const char * name);

#ifdef __cplusplus
}
#endif

#endif /* APP_APP_UI_WIN_REGISTRY_H */
