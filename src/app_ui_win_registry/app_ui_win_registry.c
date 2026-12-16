/**
 * @file app_ui_win_registry.c
 *
 * @brief 窗口登记实现（内部按 win_id 下标存 ops）
 */

// 源文件对应的头文件
#include "app_ui_win_registry/app_ui_win_registry.h"

// 标准库
#include <stddef.h>
#include <string.h>

// 第三方库头文件
#include "lvgl/lvgl.h"

/** 按下标 = win_id 存放已登记 ops；未登记为 NULL */
static const app_ui_win_registry_ops_t * s_ops_by_id[APP_UI_WIN_ID_COUNT];

void app_ui_win_registry_reset(void)
{
	LV_LOG_USER("win registry reset, entry_count=%u", (unsigned)APP_UI_WIN_ID_COUNT);

	for (unsigned i = 0; i < (unsigned)APP_UI_WIN_ID_COUNT; ++i) {
		s_ops_by_id[i] = NULL;
	}
}

bool app_ui_win_registry_register(app_ui_win_id_t win_id, const app_ui_win_registry_ops_t * ops)
{
	if (ops == NULL) {
		LV_LOG_WARN("win register failed: ops is NULL");
		return false;
	}

	if ((unsigned)win_id >= (unsigned)APP_UI_WIN_ID_COUNT) {
		LV_LOG_WARN("win register failed: invalid win_id=%u", (unsigned)win_id);
		return false;
	}

	if (s_ops_by_id[win_id] != NULL) {
		const char * existing = app_ui_win_registry_ops_get_name(s_ops_by_id[win_id]);

		LV_LOG_WARN("win register failed: win_id=%u already registered (name=%s)",
			    (unsigned)win_id, existing != NULL ? existing : "(null)");
		return false;
	}

	s_ops_by_id[win_id] = ops;

	{
		const char * name = app_ui_win_registry_ops_get_name(ops);

		LV_LOG_USER("win registered: win_id=%u name=%s boot_create=%d",
			    (unsigned)win_id,
			    name != NULL ? name : "(null)",
			    ops->win_create_at_boot ? 1 : 0);
	}
	return true;
}

const app_ui_win_registry_ops_t * app_ui_win_registry_find_ops_by_id(app_ui_win_id_t win_id)
{
	if ((unsigned)win_id >= (unsigned)APP_UI_WIN_ID_COUNT) {
		LV_LOG_WARN("find ops by id failed: invalid win_id=%u", (unsigned)win_id);
		return NULL;
	}

	return s_ops_by_id[win_id];
}

const char * app_ui_win_registry_ops_get_name(const app_ui_win_registry_ops_t * ops)
{
	if (ops == NULL)
		return NULL;
	return ops->win_name;
}

const char * app_ui_win_registry_get_name(app_ui_win_id_t win_id)
{
	if ((unsigned)win_id >= (unsigned)APP_UI_WIN_ID_COUNT)
		return NULL;

	return app_ui_win_registry_ops_get_name(s_ops_by_id[win_id]);
}

const app_ui_win_registry_ops_t * app_ui_win_registry_find_ops_by_name(const char * name)
{
	if (name == NULL) {
		LV_LOG_WARN("find ops by name failed: name is NULL");
		return NULL;
	}

	for (unsigned i = 0; i < (unsigned)APP_UI_WIN_ID_COUNT; ++i) {
		const char * n = app_ui_win_registry_ops_get_name(s_ops_by_id[i]);

		if (n != NULL && strcmp(n, name) == 0) {
			LV_LOG_USER("find ops by name ok: name=%s win_id=%u", name, i);
			return s_ops_by_id[i];
		}
	}

	LV_LOG_WARN("find ops by name failed: name=%s not found", name);
	return NULL;
}
