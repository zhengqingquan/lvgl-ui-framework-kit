/**
 * @file app_ui_win_registry_list.c
 * @brief Demo 窗口登记表
 */

#include "app_ui_win_registry/app_ui_win_registry.h"

#include "demo_wins.h"

app_ui_win_registry_t g_app_ui_win_registry_list[APP_UI_WIN_ID_COUNT] = {
	{ APP_UI_WIN_ID_HOME, demo_win_home_register, NULL },
	{ APP_UI_WIN_ID_SETTINGS, demo_win_settings_register, NULL },
	{ APP_UI_WIN_ID_CONFIRM, demo_win_confirm_register, NULL },
	{ APP_UI_WIN_ID_ABOUT, demo_win_about_register, NULL },
};
