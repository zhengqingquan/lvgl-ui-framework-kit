/**
 * @file app_ui_win_registry_list.h
 *
 * @brief 窗口层 ID 枚举（示例/占位；产品工程请替换为自己的窗口表）
 */

#ifndef APP_UI_WIN_REGISTRY_LIST_H
#define APP_UI_WIN_REGISTRY_LIST_H

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 界面层 ID（示例；产品覆盖时保留 COUNT 后接 INVALID）
 */
enum app_ui_win_id
{
    APP_UI_WIN_ID_HOME = 0,
    APP_UI_WIN_ID_COUNT, /**< 合法窗口个数（不作 win_id 传参） */
    APP_UI_WIN_ID_INVALID, /**< 无效 / 栈空 / 越界 / 无目标 */
};

typedef enum app_ui_win_id app_ui_win_id_t;

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_WIN_REGISTRY_LIST_H */
