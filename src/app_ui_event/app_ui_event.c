/**
 * @file app_ui_event.c
 *
 * @brief 应用窗口事件辅助函数
 */

// 源文件对应的头文件
#include "app_ui_event/app_ui_event.h"

bool app_ui_event_is_lv_key(const app_ui_event_t* e)
{
    if (e == NULL || e->evt_kind != APP_UI_EVENT_KIND_LV)
    {
        return false;
    }

    return (e->evt_code & ~LV_EVENT_PREPROCESS) == (uint32_t)LV_EVENT_KEY;
}

void app_ui_event_release_param(app_ui_event_t* e)
{
    app_ui_event_param_release_fn release_fn;

    if (e == NULL || e->release_fn == NULL)
    {
        return;
    }

    release_fn = e->release_fn;
    e->release_fn = NULL;
    release_fn(e->evt_param, (size_t)e->evt_param_len, e->release_user_data);
}
