/**
 * @file demo_wins.c
 * @brief Demo 窗口统一登记入口
 */

#include "demo_wins.h"

void demo_wins_register_all(void)
{
	demo_win_home_register();
	demo_win_settings_register();
	demo_win_confirm_register();
	demo_win_about_register();
}
