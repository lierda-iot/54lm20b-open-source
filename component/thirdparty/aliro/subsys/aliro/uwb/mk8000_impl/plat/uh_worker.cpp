/*
 * Copyright (c) 2025 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: LicenseRef-Nordic-5-Clause
 */

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

extern "C" {
#include "easy_intf.h"
#include "uh_port.h"
}

LOG_MODULE_REGISTER(uh_worker, CONFIG_UWB_MK8000_LOG_LEVEL);

#define WORKER_STACK_SIZE 4096
#define WORKER_PRIORITY 5

static K_THREAD_STACK_DEFINE(worker_stack, WORKER_STACK_SIZE);
static struct k_thread worker_thread;
static struct k_sem worker_sem;
static volatile bool worker_running = false;

void uh_sched_me(void)
{
	if (worker_running) {
		k_sem_give(&worker_sem);
	}
}

static void worker_thread_fn(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	LOG_INF("UCI Host worker thread started");

	while (worker_running) {
		/* Wait for scheduling signal or timeout */
		if (k_sem_take(&worker_sem, K_MSEC(100)) == 0) {
			/* Process UCI Host events */
			uh_easy_loop();
		} else {
			/* Periodic processing */
			uh_easy_loop();
		}
	}

	LOG_INF("UCI Host worker thread stopped");
}

void uh_worker_start(void)
{
	if (worker_running) {
		return;
	}

	k_sem_init(&worker_sem, 0, 10);
	worker_running = true;

	k_thread_create(&worker_thread, worker_stack, WORKER_STACK_SIZE,
			worker_thread_fn, NULL, NULL, NULL,
			WORKER_PRIORITY, 0, K_NO_WAIT);

	k_thread_name_set(&worker_thread, "uh_worker");
	LOG_INF("UCI Host worker started");
}

void uh_worker_stop(void)
{
	if (!worker_running) {
		return;
	}

	worker_running = false;
	k_sem_give(&worker_sem);
	k_thread_join(&worker_thread, K_FOREVER);
	LOG_INF("UCI Host worker stopped");
}
