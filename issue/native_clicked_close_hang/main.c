/**
 * @file main.c
 * @brief 纯 LVGL 8.3 复现：CLICKED 内删活动屏再切屏是否假死（不链接 kit）
 *
 * 使用 lvgl_simulator_v8.3 的 LVGL + SDL，不改模拟器源码。
 */

#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>

#include "lvgl/lvgl.h"
#include "lv_drivers/sdl/sdl.h"

static lv_obj_t *s_scr_a;
static lv_obj_t *s_scr_b;
static FILE *s_log;

static void log_line(const char *msg)
{
	uint32_t t = lv_tick_get();

	fprintf(stderr, "[native t=%lu] %s\n", (unsigned long)t, msg);
	fflush(stderr);
	if (s_log != NULL) {
		fprintf(s_log, "[native t=%lu] %s\n", (unsigned long)t, msg);
		fflush(s_log);
	}
}

static void make_title(lv_obj_t *parent, const char *text)
{
	lv_obj_t *lbl = lv_label_create(parent);

	lv_label_set_text(lbl, text);
	lv_obj_align(lbl, LV_ALIGN_TOP_MID, 0, 8);
}

static lv_obj_t *make_btn(lv_obj_t *parent, const char *caption, lv_coord_t y,
			  lv_event_cb_t cb)
{
	lv_obj_t *btn = lv_btn_create(parent);
	lv_obj_t *lbl;

	lv_obj_set_size(btn, 300, 40);
	lv_obj_align(btn, LV_ALIGN_TOP_MID, 0, y);
	lbl = lv_label_create(btn);
	lv_label_set_text(lbl, caption);
	lv_obj_center(lbl);
	lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, NULL);
	return btn;
}

/* 与 kit 修复前相同的危险顺序：先 del 活动屏，再 scr_load */
static void on_bad_del_then_load(lv_event_t *e)
{
	(void)e;
	log_line("BAD CLICKED: del act then scr_load ENTER");
	log_line("BAD -> lv_obj_del(scr_a) ...");
	lv_obj_del(s_scr_a);
	s_scr_a = NULL;
	log_line("BAD <- lv_obj_del done");
	log_line("BAD -> lv_scr_load(scr_b) ...");
	lv_scr_load(s_scr_b);
	log_line("BAD <- lv_scr_load done (if missing => hung in native LVGL)");
	log_line("BAD CLICKED LEAVE");
}

/* 安全顺序：先切屏，再删旧屏 */
static void on_ok_load_then_del(lv_event_t *e)
{
	lv_obj_t *old = s_scr_a;

	(void)e;
	log_line("OK CLICKED: scr_load then del ENTER");
	log_line("OK -> lv_scr_load(scr_b) ...");
	lv_scr_load(s_scr_b);
	log_line("OK <- lv_scr_load done");
	log_line("OK -> lv_obj_del(old) ...");
	lv_obj_del(old);
	s_scr_a = NULL;
	log_line("OK <- lv_obj_del done");
	log_line("OK CLICKED LEAVE");
}

static void on_back_to_a(lv_event_t *e)
{
	(void)e;
	/* 仅演示用：B 上重建 A（简化，进程可重启） */
	log_line("B: recreate A and load");
	s_scr_a = lv_obj_create(NULL);
	lv_obj_clear_flag(s_scr_a, LV_OBJ_FLAG_SCROLLABLE);
	make_title(s_scr_a, "Screen A (native LVGL, no kit)");
	make_btn(s_scr_a, "BAD: del then load", 80, on_bad_del_then_load);
	make_btn(s_scr_a, "OK: load then del", 140, on_ok_load_then_del);
	lv_scr_load(s_scr_a);
}

static void ui_create(void)
{
	s_scr_a = lv_obj_create(NULL);
	lv_obj_clear_flag(s_scr_a, LV_OBJ_FLAG_SCROLLABLE);
	make_title(s_scr_a, "Screen A (native LVGL, no kit)");
	make_btn(s_scr_a, "BAD: del then load", 80, on_bad_del_then_load);
	make_btn(s_scr_a, "OK: load then del", 140, on_ok_load_then_del);

	s_scr_b = lv_obj_create(NULL);
	lv_obj_clear_flag(s_scr_b, LV_OBJ_FLAG_SCROLLABLE);
	make_title(s_scr_b, "Screen B — arrived OK");
	make_btn(s_scr_b, "Recreate A", 100, on_back_to_a);

	lv_scr_load(s_scr_a);
}

static void hal_init(void)
{
	static lv_disp_draw_buf_t disp_buf;
	static lv_color_t buf1[SDL_HOR_RES * 40];
	static lv_disp_drv_t disp_drv;
	static lv_indev_drv_t indev_mouse;
	lv_disp_t *disp;
	lv_theme_t *th;

	sdl_init();

	{
		SDL_Window *win = SDL_GetWindowFromID(1);

		if (win != NULL)
			SDL_SetWindowTitle(win, "native_lvgl_clicked_close");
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

	lv_indev_drv_init(&indev_mouse);
	indev_mouse.type = LV_INDEV_TYPE_POINTER;
	indev_mouse.read_cb = sdl_mouse_read;
	(void)lv_indev_drv_register(&indev_mouse);
}

int main(int argc, char **argv)
{
	unsigned seq = 0;
	uint32_t last_hb = 0;

	(void)argc;
	(void)argv;

	s_log = fopen("native_hang_trace.log", "w");
	if (s_log != NULL)
		setvbuf(s_log, NULL, _IONBF, 0);

	lv_init();
	hal_init();
	ui_create();

	log_line("running — click BAD to reproduce; OK is control");
	last_hb = lv_tick_get();

	for (;;) {
		lv_timer_handler();
		seq++;
		if (lv_tick_elaps(last_hb) >= 1000U) {
			char buf[64];

			snprintf(buf, sizeof(buf), "heartbeat seq=%u", seq);
			log_line(buf);
			last_hb = lv_tick_get();
		}
		usleep(5 * 1000);
	}

	return 0;
}
