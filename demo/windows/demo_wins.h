#ifndef DEMO_WINS_H
#define DEMO_WINS_H

#ifdef __cplusplus
extern "C" {
#endif

void demo_win_home_register(void);
void demo_win_settings_register(void);
void demo_win_confirm_register(void);
void demo_win_about_register(void);

/** 登记 demo 全部窗口；新增窗口时在此追加 */
void demo_wins_register_all(void);

/** 各窗共用：刷新栈深/状态文案（仅在已创建时更新） */
void demo_ui_notify_stack_changed(void);
void demo_ui_set_banner(const char *text);

#ifdef __cplusplus
}
#endif

#endif /* DEMO_WINS_H */
