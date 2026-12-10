/**
 * @file app_ui_win_registry_list.c
 *
 * @brief 示例窗口登记表（无业务屏；产品侧替换为真实 register_callback）
 */

#include "app_ui_win_registry/app_ui_win_registry.h"

#include <stddef.h>

app_ui_win_registry_t g_app_ui_win_registry_list[APP_UI_WIN_ID_COUNT] = {
	{ APP_UI_WIN_ID_HOME, NULL, NULL },
};
