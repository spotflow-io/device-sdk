#include "metrics/system/spotflow_metrics_system_cpu.h"

#include "metrics/system/spotflow_metrics_system.h"
#include "metrics/spotflow_metrics_backend.h"
#include "metrics/spotflow_metrics_types.h"
#include "spotflow.h"

#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static struct spotflow_metric_float* g_cpu_utilization_metric;

static uint32_t get_core0_idle_runtime(void);
static uint32_t get_runtime_counter(void);
static float get_cpu_utilization(void);

/**
 * @brief Initialize CPU metrics
 *
 * @return int
 */
int spotflow_metrics_system_cpu_init(void)
{
	int rc = spotflow_register_metric_float(SPOTFLOW_METRIC_NAME_CPU,
						SPOTFLOW_METRICS_SYSTEM_AGG_INTERVAL,
						&g_cpu_utilization_metric);
	if (rc < 0) {
		SPOTFLOW_LOG("Failed to register CPU utilization metric: %d", rc);
		return rc;
	}

	SPOTFLOW_LOG("Registered CPU utilization metric");
	return 1;
}

/**
 * @brief Collect and report CPU metrics
 *
 */
void spotflow_metrics_system_cpu_collect(void)
{
	if (!g_cpu_utilization_metric) {
		SPOTFLOW_LOG("CPU metric not registered");
		return;
	}

	float utilization_0 = get_cpu_utilization();
	int rc = spotflow_report_metric_float(g_cpu_utilization_metric, utilization_0);
	if (rc < 0) {
		SPOTFLOW_LOG("Failed to report CPU utilization: %d", rc);
	}

	SPOTFLOW_DEBUG("CPU utilization: %.1f%%", utilization_0);
}

static uint32_t get_core0_idle_runtime(void)
{
#if defined(CONFIG_FREERTOS_SMP)
	/* The SMP kernel's generic idle counter sums all cores. */
	return ulTaskGetRunTimeCounter(xTaskGetIdleTaskHandleForCore(0));
#else
	/* The collection task is pinned to core 0. */
	return ulTaskGetIdleRunTimeCounter();
#endif /* CONFIG_FREERTOS_SMP */
}

static uint32_t get_runtime_counter(void)
{
#ifdef portALT_GET_RUN_TIME_COUNTER_VALUE
	uint32_t runtime;
	portALT_GET_RUN_TIME_COUNTER_VALUE(runtime);
	return runtime;
#else
	return portGET_RUN_TIME_COUNTER_VALUE();
#endif /* portALT_GET_RUN_TIME_COUNTER_VALUE */
}

static float get_cpu_utilization(void)
{
	uint32_t idle_start = get_core0_idle_runtime();
	uint32_t total_start = get_runtime_counter();

	vTaskDelay(pdMS_TO_TICKS(1000));

	uint32_t idle_delta = get_core0_idle_runtime() - idle_start;
	uint32_t total_delta = get_runtime_counter() - total_start;
	return 100.0f - (idle_delta * 100.0f) / total_delta;
}
