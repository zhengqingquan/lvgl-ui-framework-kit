#ifndef DEMO_UI_COMMON_H
#define DEMO_UI_COMMON_H

#include "lvgl/lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

void demo_ui_bind_chrome(lv_obj_t *banner, lv_obj_t *stack_lbl);
void demo_ui_unbind_chrome(lv_obj_t *banner, lv_obj_t *stack_lbl);

lv_obj_t *demo_ui_make_title(lv_obj_t *parent, const char *title);
lv_obj_t *demo_ui_make_banner(lv_obj_t *parent);
lv_obj_t *demo_ui_make_stack_label(lv_obj_t *parent);
lv_obj_t *demo_ui_make_btn(lv_obj_t *parent, const char *caption, lv_coord_t y,
			   lv_event_cb_t cb, void *user_data);

#ifdef __cplusplus
}
#endif

#endif /* DEMO_UI_COMMON_H */
