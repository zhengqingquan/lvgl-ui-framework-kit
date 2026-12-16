/**
 * @file app_ui_event.c
 *
 * @brief 应用窗口事件辅助函数
 */

// 源文件对应的头文件
#include "app_ui_event/app_ui_event.h"

bool app_ui_event_is_lv_key(const app_ui_event_t * e)
{
    if (e == NULL || e->evt_kind != APP_UI_EVENT_KIND_LV) {
        return false;
    }

    return (e->evt_code & ~LV_EVENT_PREPROCESS) == (uint32_t)LV_EVENT_KEY;
}
