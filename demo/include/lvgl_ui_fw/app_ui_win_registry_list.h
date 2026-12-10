/**
 * @file app_ui_win_registry_list.h
 * @brief Demo 窗口层 ID（覆盖 kit 示例表）
 */

#ifndef APP_APP_UI_WIN_REGISTRY_LIST_H
#define APP_APP_UI_WIN_REGISTRY_LIST_H

#ifdef __cplusplus
extern "C" {
#endif

enum app_ui_win_id {
	APP_UI_WIN_ID_HOME = 0,
	APP_UI_WIN_ID_SETTINGS,
	APP_UI_WIN_ID_CONFIRM,
	APP_UI_WIN_ID_ABOUT,
	APP_UI_WIN_ID_COUNT,
};

typedef enum app_ui_win_id app_ui_win_id_t;

#ifdef __cplusplus
}
#endif

#endif /* APP_APP_UI_WIN_REGISTRY_LIST_H */
