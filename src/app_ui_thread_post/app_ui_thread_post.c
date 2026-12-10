/**
 * @file app_ui_thread_post.c
 *
 * @brief 跨线程 UI 回调队列：worker 只入队，主循环 process 再碰 LVGL
 */

#include "app_ui_thread_post/app_ui_thread_post.h"

#include <errno.h>
#include <stddef.h>
#include <stdlib.h>

#include <pthread.h>

#define APP_UI_THREAD_POST_QUEUE_CAP 64U

typedef struct app_ui_thread_post_item {
	app_ui_thread_cb_t cb;
	void *user_data;
} app_ui_thread_post_item_t;

static pthread_mutex_t s_mu = PTHREAD_MUTEX_INITIALIZER;
static app_ui_thread_post_item_t s_q[APP_UI_THREAD_POST_QUEUE_CAP];
static unsigned s_head;
static unsigned s_count;

static int app_ui_thread_post_queue_has_locked(app_ui_thread_cb_t cb, void *user_data)
{
	unsigned i;
	unsigned idx;

	for (i = 0; i < s_count; i++) {
		idx = (s_head + i) % APP_UI_THREAD_POST_QUEUE_CAP;
		if (s_q[idx].cb == cb && s_q[idx].user_data == user_data)
			return 1;
	}
	return 0;
}

int app_ui_thread_post(app_ui_thread_cb_t cb, void *user_data)
{
	unsigned tail;

	if (cb == NULL)
		return -EINVAL;

	pthread_mutex_lock(&s_mu);
	if (app_ui_thread_post_queue_has_locked(cb, user_data)) {
		pthread_mutex_unlock(&s_mu);
		return 0;
	}
	if (s_count >= APP_UI_THREAD_POST_QUEUE_CAP) {
		pthread_mutex_unlock(&s_mu);
		return -EBUSY;
	}
	tail = (s_head + s_count) % APP_UI_THREAD_POST_QUEUE_CAP;
	s_q[tail].cb = cb;
	s_q[tail].user_data = user_data;
	s_count++;
	pthread_mutex_unlock(&s_mu);
	return 0;
}

int app_ui_thread_post_heap(app_ui_thread_cb_t cb, void *user_data)
{
	int ret;

	ret = app_ui_thread_post(cb, user_data);
	if (ret != 0 && user_data != NULL)
		free(user_data);
	return ret;
}

unsigned app_ui_thread_process(void)
{
	unsigned n = 0;
	app_ui_thread_post_item_t item;

	for (;;) {
		pthread_mutex_lock(&s_mu);
		if (s_count == 0U) {
			pthread_mutex_unlock(&s_mu);
			break;
		}
		item = s_q[s_head];
		s_head = (s_head + 1U) % APP_UI_THREAD_POST_QUEUE_CAP;
		s_count--;
		pthread_mutex_unlock(&s_mu);

		if (item.cb != NULL)
			item.cb(item.user_data);
		n++;
	}
	return n;
}
