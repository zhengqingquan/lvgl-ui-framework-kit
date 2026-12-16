/**
 * @file demo_hal.c
 * @brief SDL 显示/指针 + 键盘边沿 → app_ui_keys_feed
 */

#include "demo_hal.h"

#include <stdbool.h>
#include <stdint.h>

#include <SDL2/SDL.h>

#include "lvgl/lvgl.h"
#include "lv_drivers/sdl/sdl.h"

#include "app_ui_keys/app_ui_keys.h"

static uint32_t s_last_key;
static bool s_last_pressed;

static void demo_keypad_read(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
	sdl_keyboard_read(drv, data);

	/* 边沿触发：按下瞬间 feed 到框架按键路由 */
	if (data->state == LV_INDEV_STATE_PRESSED) {
		if (!s_last_pressed || data->key != s_last_key) {
			if (data->key != 0)
				app_ui_keys_feed(data->key);
		}
		s_last_pressed = true;
		s_last_key = data->key;
	} else {
		s_last_pressed = false;
		s_last_key = 0;
	}

	/* 按键改由 app_ui_keys → 窗口 on_event 处理，避免与 LVGL group 重复 */
	data->state = LV_INDEV_STATE_RELEASED;
	data->key = 0;
}

void demo_hal_init(void)
{
	static lv_disp_draw_buf_t disp_buf;
	static lv_color_t buf1[SDL_HOR_RES * 40];
	static lv_disp_drv_t disp_drv;
	static lv_indev_drv_t indev_mouse;
	static lv_indev_drv_t indev_key;
	lv_disp_t *disp;
	lv_theme_t *th;
	lv_group_t *g;

	sdl_init();

	/* 与原版 lvgl_simulator 窗口区分：本进程是独立 demo，不改模拟器源码 */
	{
		SDL_Window *win = SDL_GetWindowFromID(1);

		if (win != NULL)
			SDL_SetWindowTitle(win, "lvgl_ui_fw_demo");
	}

	lv_disp_draw_buf_init(&disp_buf, buf1, NULL, SDL_HOR_RES * 40);

	lv_disp_drv_init(&disp_drv);
	disp_drv.draw_buf = &disp_buf;
	disp_drv.flush_cb = sdl_display_flush;
	disp_drv.hor_res = SDL_HOR_RES;
	disp_drv.ver_res = SDL_VER_RES;
	disp = lv_disp_drv_register(&disp_drv);

	th = lv_theme_default_init(disp, lv_palette_main(LV_PALETTE_BLUE),
				   lv_palette_main(LV_PALETTE_GREY), true,
				   LV_FONT_DEFAULT);
	lv_disp_set_theme(disp, th);

	g = lv_group_create();
	lv_group_set_default(g);

	lv_indev_drv_init(&indev_mouse);
	indev_mouse.type = LV_INDEV_TYPE_POINTER;
	indev_mouse.read_cb = sdl_mouse_read;
	(void)lv_indev_drv_register(&indev_mouse);

	lv_indev_drv_init(&indev_key);
	indev_key.type = LV_INDEV_TYPE_KEYPAD;
	indev_key.read_cb = demo_keypad_read;
	(void)lv_indev_drv_register(&indev_key);
}
