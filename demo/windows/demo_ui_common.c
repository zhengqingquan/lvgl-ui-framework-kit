/**
 * @file demo_ui_common.c
 * @brief 各窗共享的状态条、栈深与简易控件工厂
 */

#include "demo_ui_common.h"
#include "demo_wins.h"

#include <stdio.h>

#include "app_ui_win_manage/app_ui_win_manage.h"

static lv_obj_t *s_banner;
static lv_obj_t *s_stack_lbl;
static char s_banner_text[96] = "Ready: click buttons or use arrows/Enter/Esc";

static void demo_ui_refresh_stack_lbl(void)
{
	char buf[48];

	if (s_stack_lbl == NULL)
		return;

	{
		const char * top_name = app_ui_win_manage_get_top_win_name();

		snprintf(buf, sizeof(buf), "Stack: %u top=%s",
			 (unsigned)app_ui_win_manage_get_win_num(),
			 top_name != NULL ? top_name : "?");
	}
	lv_label_set_text(s_stack_lbl, buf);
}

void demo_ui_bind_chrome(lv_obj_t *banner, lv_obj_t *stack_lbl)
{
	s_banner = banner;
	s_stack_lbl = stack_lbl;
	if (s_banner != NULL)
		lv_label_set_text(s_banner, s_banner_text);
	demo_ui_refresh_stack_lbl();
}

void demo_ui_unbind_chrome(lv_obj_t *banner, lv_obj_t *stack_lbl)
{
	if (s_banner == banner)
		s_banner = NULL;
	if (s_stack_lbl == stack_lbl)
		s_stack_lbl = NULL;
}

void demo_ui_set_banner(const char *text)
{
	if (text == NULL)
		text = "";
	snprintf(s_banner_text, sizeof(s_banner_text), "%s", text);
	if (s_banner != NULL)
		lv_label_set_text(s_banner, s_banner_text);
}

void demo_ui_notify_stack_changed(void)
{
	demo_ui_refresh_stack_lbl();
}

lv_obj_t *demo_ui_make_title(lv_obj_t *parent, const char *title)
{
	lv_obj_t *lbl = lv_label_create(parent);

	lv_label_set_text(lbl, title);
	lv_obj_align(lbl, LV_ALIGN_TOP_MID, 0, 8);
	return lbl;
}

lv_obj_t *demo_ui_make_banner(lv_obj_t *parent)
{
	lv_obj_t *lbl = lv_label_create(parent);

	lv_label_set_long_mode(lbl, LV_LABEL_LONG_SCROLL_CIRCULAR);
	lv_obj_set_width(lbl, LV_PCT(92));
	lv_label_set_text(lbl, s_banner_text);
	lv_obj_align(lbl, LV_ALIGN_BOTTOM_MID, 0, -8);
	return lbl;
}

lv_obj_t *demo_ui_make_stack_label(lv_obj_t *parent)
{
	lv_obj_t *lbl = lv_label_create(parent);

	lv_obj_align(lbl, LV_ALIGN_TOP_LEFT, 12, 8);
	demo_ui_refresh_stack_lbl();
	/* temporary bind so first refresh works once parent activates */
	return lbl;
}

lv_obj_t *demo_ui_make_btn(lv_obj_t *parent, const char *caption, lv_coord_t y,
			   lv_event_cb_t cb, void *user_data)
{
	lv_obj_t *btn = lv_btn_create(parent);
	lv_obj_t *lbl;

	lv_obj_set_size(btn, 280, 36);
	lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, y);
	lbl = lv_label_create(btn);
	lv_label_set_text(lbl, caption);
	lv_obj_center(lbl);
	if (cb != NULL)
		lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user_data);
	{
		lv_group_t *g = lv_group_get_default();

		if (g != NULL)
			lv_group_add_obj(g, btn);
	}
	return btn;
}
