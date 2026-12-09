#include "spotflow_metrics_system.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_HEAP
#include "spotflow_metrics_system_heap.h"
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK
#include "spotflow_metrics_system_network.h"
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_CPU
#include "spotflow_metrics_system_cpu.h"
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_CONNECTION
#include "spotflow_metrics_system_connection.h"
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_STACK
#include "spotflow_metrics_system_stack.h"
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_RESET_CAUSE
#include "spotflow_reset_helper.h"
#endif

LOG_MODULE_DECLARE(spotflow_metrics, CONFIG_SPOTFLOW_METRICS_PROCESSING_LOG_LEVEL);

static struct k_work_delayable g_collection_work;

#if defined(CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK) && \
	CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL > 0
static struct k_work_delayable g_network_collection_work;
#endif

/*
 * Initialization state (use atomic for thread safety):
 * 0 = not initialized
 * 1 = initialization in progress
 * 2 = fully initialized
 */
static atomic_t g_system_metrics_init_state = ATOMIC_INIT(0);

static void collection_timer_handler(struct k_work* work);

#if defined(CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK) && \
	CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL > 0
static void network_collection_handler(struct k_work* work);
#endif

int spotflow_metrics_system_init(void)
{
	if (atomic_get(&g_system_metrics_init_state) == 2) {
		return 0;
	}

	if (!atomic_cas(&g_system_metrics_init_state, 0, 1)) {
		while (atomic_get(&g_system_metrics_init_state) != 2) {
			k_yield();
		}
		return 0;
	}

	LOG_DBG("Initializing system metrics auto-collection");

	int registered_count = 0;

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_HEAP
	{
		int rc = spotflow_metrics_system_heap_init();
		if (rc < 0) {
			return rc;
		}
		registered_count += rc;
	}
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK
	{
		int rc = spotflow_metrics_system_network_init();
		if (rc < 0) {
			return rc;
		}
		registered_count += rc;
	}
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_CPU
	{
		int rc = spotflow_metrics_system_cpu_init();
		if (rc < 0) {
			return rc;
		}
		registered_count += rc;
	}
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_CONNECTION
	{
		int rc = spotflow_metrics_system_connection_init();
		if (rc < 0) {
			return rc;
		}
		registered_count += rc;
	}
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_STACK
	{
		int rc = spotflow_metrics_system_stack_init();
		if (rc < 0) {
			return rc;
		}
		registered_count += rc;
	}
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_RESET_CAUSE
	spotflow_report_reboot_reason();
#endif

	k_work_init_delayable(&g_collection_work, collection_timer_handler);
	k_work_schedule(&g_collection_work,
			K_SECONDS(CONFIG_SPOTFLOW_METRICS_SYSTEM_COLLECTION_INTERVAL));

#if defined(CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK) && \
	CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL > 0
	k_work_init_delayable(&g_network_collection_work, network_collection_handler);
	k_work_schedule(&g_network_collection_work,
			K_SECONDS(CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL));
#endif

	atomic_set(&g_system_metrics_init_state, 2);

	LOG_INF("System metrics initialized: %d metrics registered, collection=%ds, "
		"aggregation=%ds",
		registered_count, CONFIG_SPOTFLOW_METRICS_SYSTEM_COLLECTION_INTERVAL,
		CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL);

	return 0;
}

void spotflow_metrics_system_report_connection_state(bool connected)
{
#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_CONNECTION
	if (atomic_get(&g_system_metrics_init_state) != 2) {
		return;
	}
	spotflow_metrics_system_connection_report(connected);
#endif
}

static void collection_timer_handler(struct k_work* work)
{
	LOG_DBG("Collecting system metrics...");

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_HEAP
	spotflow_metrics_system_heap_collect();
#endif

#if defined(CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK) && \
	CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL == 0
	spotflow_metrics_system_network_collect();
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_CPU
	spotflow_metrics_system_cpu_collect();
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_STACK
	spotflow_metrics_system_stack_collect();
#endif

	k_work_schedule(&g_collection_work,
			K_SECONDS(CONFIG_SPOTFLOW_METRICS_SYSTEM_COLLECTION_INTERVAL));
}

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_STACK
int spotflow_metrics_system_enable_thread_stack(struct k_thread* thread)
{
	return spotflow_metrics_system_stack_enable_thread(thread);
}
#endif

#if defined(CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK) && \
	CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL > 0
static void network_collection_handler(struct k_work* work)
{
	spotflow_metrics_system_network_collect();
	k_work_schedule(k_work_delayable_from_work(work),
			K_SECONDS(CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL));
}
#endif
