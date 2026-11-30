#include "metrics/system/spotflow_metrics_system.h"
#include "metrics/system/spotflow_metrics_system_connection.h"
#include "spotflow.h"
#include "net/spotflow_mqtt.h"

#include <errno.h>
#include <stdatomic.h>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_HEAP
#include "metrics/system/spotflow_metrics_system_heap.h"
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK
#include "metrics/system/spotflow_metrics_system_network.h"
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_CPU
#include "metrics/system/spotflow_metrics_system_cpu.h"
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_CONNECTION
#include "metrics/system/spotflow_metrics_system_connection.h"
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_STACK
#include "metrics/system/spotflow_metrics_system_stack.h"
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_RESET_CAUSE
#include "metrics/system/spotflow_reset_helper.h"
#endif

static esp_timer_handle_t g_collection_timer = NULL;

#if defined(CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK) && \
	CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL > 0
static esp_timer_handle_t g_network_collection_timer;
#endif

static void collection_timer_handler(void* arg);

static void spotflow_metrics_collection_task(void* arg);

#if defined(CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK) && \
	CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL > 0
static void schedule_network_collection(void);
static void network_collection_timer_handler(void* arg);
static void network_collection_task(void* arg);
#endif

int spotflow_metrics_system_init(void)
{
	SPOTFLOW_DEBUG("Initializing system metrics auto-collection");

	int registered_count = 0;
	int rc;

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_HEAP
	rc = spotflow_metrics_system_heap_init();
	if (rc < 0) {
		return rc;
	}
	registered_count += rc;
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK
	rc = spotflow_metrics_system_network_init();
	if (rc < 0) {
		return rc;
	}
	registered_count += rc;
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_CPU
	rc = spotflow_metrics_system_cpu_init();
	if (rc < 0) {
		return rc;
	}
	registered_count += rc;
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_CONNECTION
	rc = spotflow_metrics_system_connection_init();
	if (rc < 0) {
		return rc;
	}
	registered_count += rc;
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_STACK
	rc = spotflow_metrics_system_stack_init();
	if (rc < 0) {
		return rc;
	}
	registered_count += rc;
#endif

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_RESET_CAUSE
	spotflow_report_reboot_reason();
#endif

	/* Create ESP-IDF one-shot timer */
	const esp_timer_create_args_t timer_args = { .callback = &collection_timer_handler,
						     .name = "system_metrics_timer" };
	ESP_ERROR_CHECK(esp_timer_create(&timer_args, &g_collection_timer));
	/* Immediate first run */
	ESP_ERROR_CHECK(esp_timer_start_once(g_collection_timer, 0));

#if defined(CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK) && \
	CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL > 0
	const esp_timer_create_args_t network_timer_args = {
		.callback = network_collection_timer_handler, .name = "network_metrics_timer"
	};
	ESP_ERROR_CHECK(esp_timer_create(&network_timer_args, &g_network_collection_timer));
	schedule_network_collection();
#endif

	SPOTFLOW_LOG(
	    "System metrics initialized: %d metrics registered, collection=%ds, aggregation=%ds",
	    registered_count, CONFIG_SPOTFLOW_METRICS_SYSTEM_COLLECTION_INTERVAL,
	    CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL);

	return 0;
}

static void collection_timer_handler(void* arg)
{
#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_CPU
	/* Keep both CPU utilization samples on core 0 across the sampling delay. */
	const BaseType_t core_id = 0;
#else
	const BaseType_t core_id = tskNO_AFFINITY;
#endif /* CONFIG_SPOTFLOW_METRICS_SYSTEM_CPU */

	BaseType_t ret =
		xTaskCreatePinnedToCore(spotflow_metrics_collection_task, "spotflow_metrics_task",
					4096, NULL, tskIDLE_PRIORITY + 1, NULL, core_id);

	if (ret != pdPASS) {
		SPOTFLOW_LOG("Failed to create metrics task");

		/* Retry later even if task creation failed */
		ESP_ERROR_CHECK(esp_timer_start_once(
		    g_collection_timer,
		    CONFIG_SPOTFLOW_METRICS_SYSTEM_COLLECTION_INTERVAL * 1000000ULL));
	}
}

void spotflow_metrics_system_report_connection_state(bool connected)
{
#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_CONNECTION
	spotflow_metrics_system_connection_report(connected);
#endif
}

static void spotflow_metrics_collection_task(void* arg)
{
	SPOTFLOW_LOG("Collecting system metrics...");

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

	spotflow_mqtt_notify_action(SPOTFLOW_MQTT_NOTIFY_METRICS);
	/* Restart the timer */
	ESP_ERROR_CHECK(esp_timer_start_once(
	    g_collection_timer, CONFIG_SPOTFLOW_METRICS_SYSTEM_COLLECTION_INTERVAL * 1000000ULL));

	/* Destroy task */
	vTaskDelete(NULL);
}

#ifdef CONFIG_SPOTFLOW_METRICS_SYSTEM_STACK
int spotflow_metrics_system_enable_thread_stack(TaskHandle_t task)
{
	return spotflow_metrics_system_stack_enable_thread(task);
}
#endif

#if defined(CONFIG_SPOTFLOW_METRICS_SYSTEM_NETWORK) && \
	CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL > 0
static void schedule_network_collection(void)
{
	ESP_ERROR_CHECK(esp_timer_start_once(g_network_collection_timer,
					     CONFIG_SPOTFLOW_METRICS_SYSTEM_AGGREGATION_INTERVAL *
						     1000000ULL));
}

static void network_collection_timer_handler(void* arg)
{
	if (xTaskCreate(network_collection_task, "spotflow_net", 4096, NULL, tskIDLE_PRIORITY + 1,
			NULL) != pdPASS) {
		SPOTFLOW_LOG("Failed to create network metrics task");
		schedule_network_collection();
	}
}

static void network_collection_task(void* arg)
{
	spotflow_metrics_system_network_collect();
	schedule_network_collection();
	vTaskDelete(NULL);
}
#endif
