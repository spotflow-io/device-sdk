#ifndef SPOTFLOW_LOG_BACKEND_H
#define SPOTFLOW_LOG_BACKEND_H

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

struct message_metadata {
	uint8_t severity;
	unsigned long uptime_ms;
	size_t sequence_number;
	const char* source;
};

/**
 * @brief Capture an ESP-IDF log and forward it to the original output if configured.
 *
 * @param fmt Log format string
 * @param args Arguments for the format string
 * @return Result of the original output, or the formatted body length if no output is configured.
 *         Returns 0 if the log is dropped and -EINVAL if fmt is NULL.
 * @note This callback must be reentrant because ESP-IDF can call it from multiple tasks at once.
 */
int spotflow_log_backend(const char* fmt, va_list args);
void spotflow_log_backend_try_set_runtime_filter(uint8_t level);

#ifdef __cplusplus
}
#endif

#endif /* SPOTFLOW_LOG_BACKEND_H */
