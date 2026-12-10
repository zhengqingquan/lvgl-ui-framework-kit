/**
 * @file app_ui_win_registry_list.h
 *
 * @brief 窗口层 ID 枚举（示例/占位；产品工程请替换为自己的窗口表）
 */

#ifndef APP_APP_UI_WIN_REGISTRY_LIST_H
#define APP_APP_UI_WIN_REGISTRY_LIST_H

#ifdef __cplusplus
extern "C" {
#endif

/** 界面层 ID（框架示例：仅 Home；接入产品时扩展枚举并同步 registry_list.c） */
enum app_ui_win_id {
	APP_UI_WIN_ID_HOME = 0,
	APP_UI_WIN_ID_COUNT,
};

typedef enum app_ui_win_id app_ui_win_id_t;

#ifdef __cplusplus
}
#endif

#endif /* APP_APP_UI_WIN_REGISTRY_LIST_H */
