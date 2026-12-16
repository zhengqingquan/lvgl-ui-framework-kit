/**
 * @file app_ui_keys.h
 *
 * @brief 应用层按键路由：feed 入队与各屏默认处理
 */

#ifndef APP_UI_KEYS_H
#define APP_UI_KEYS_H

// 标准库
#include <stdbool.h>
#include <stdint.h>

// 项目其他头文件
#include "app_ui_win_registry/app_ui_win_registry_list.h"
#include "app_ui_keys/app_ui_key_codes.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 按键模块初始化（宿主在 UI 启动时调用一次）
 */
void app_ui_keys_init(void);

/**
 * @brief 投递一次逻辑按键（经白名单过滤后入队分发）
 *
 * @param lv_key LVGL 键码
 */
void app_ui_keys_feed(uint32_t lv_key);

/**
 * @brief 将 lv_layer_top 重新加入 default group 并聚焦
 */
void app_ui_keys_route_refocus(void);

/**
 * @brief 应用层默认按键处理
 *
 * @param win_id 当前窗口 ID（ESC 用于关窗判断）
 * @param lv_key LVGL 按键码
 *
 * @return 已处理返回 true，否则 false
 */
bool app_ui_keys_default_handle(app_ui_win_id_t win_id, uint32_t lv_key);

/**
 * @brief 将 LVGL 按键码转为可读名称
 *
 * @param lv_key LVGL 按键码
 *
 * @return 按键名称字符串
 */
const char * app_ui_keys_key_name(uint32_t lv_key);

#ifdef __cplusplus
}
#endif

#endif /* APP_UI_KEYS_H */
