/**
 * @file ui_lv_async_post.c
 *
 * @brief 跨线程 UI 回调队列：worker 只入队，主循环 drain 再碰 LVGL
 */

#include "ui_lv_async_post/ui_lv_async_post.h"

#include <errno.h>
#include <stddef.h>
#include <stdlib.h>

#include <pthread.h>

#define UI_LV_ASYNC_QUEUE_CAP 64U

typedef struct ui_lv_async_item {
	ui_lv_async_cb_t cb;
	void *user_data;
} ui_lv_async_item_t;

static pthread_mutex_t s_mu = PTHREAD_MUTEX_INITIALIZER;
static ui_lv_async_item_t s_q[UI_LV_ASYNC_QUEUE_CAP];
static unsigned s_head;
static unsigned s_count;

static int ui_lv_async_queue_has_locked(ui_lv_async_cb_t cb, void *user_data)
{
	unsigned i;
	unsigned idx;

	for (i = 0; i < s_count; i++) {
		idx = (s_head + i) % UI_LV_ASYNC_QUEUE_CAP;
		if (s_q[idx].cb == cb && s_q[idx].user_data == user_data)
			return 1;
	}
	return 0;
}

int ui_lv_async_post(ui_lv_async_cb_t cb, void *user_data)
{
	unsigned tail;

	if (cb == NULL)
		return -EINVAL;

	pthread_mutex_lock(&s_mu);
	if (ui_lv_async_queue_has_locked(cb, user_data)) {
		pthread_mutex_unlock(&s_mu);
		return 0;
	}
	if (s_count >= UI_LV_ASYNC_QUEUE_CAP) {
		pthread_mutex_unlock(&s_mu);
		return -EBUSY;
	}
	tail = (s_head + s_count) % UI_LV_ASYNC_QUEUE_CAP;
	s_q[tail].cb = cb;
	s_q[tail].user_data = user_data;
	s_count++;
	pthread_mutex_unlock(&s_mu);
	return 0;
}

int ui_lv_async_post_heap(ui_lv_async_cb_t cb, void *user_data)
{
	int ret;

	ret = ui_lv_async_post(cb, user_data);
	if (ret != 0 && user_data != NULL)
		free(user_data);
	return ret;
}

unsigned ui_lv_async_drain(void)
{
	unsigned n = 0;
	ui_lv_async_item_t item;

	for (;;) {
		pthread_mutex_lock(&s_mu);
		if (s_count == 0U) {
			pthread_mutex_unlock(&s_mu);
			break;
		}
		item = s_q[s_head];
		s_head = (s_head + 1U) % UI_LV_ASYNC_QUEUE_CAP;
		s_count--;
		pthread_mutex_unlock(&s_mu);

		if (item.cb != NULL)
			item.cb(item.user_data);
		n++;
	}
	return n;
}
