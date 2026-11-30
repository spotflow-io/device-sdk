#include "logging/spotflow_log_backend.h"

#include "logging/spotflow_log_cbor.h"
#include "spotflow.h"

#include <errno.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
	SPOTFLOW_LOG_PREFIX_NONE,
	SPOTFLOW_LOG_PREFIX_V1_TIME_INT,
	SPOTFLOW_LOG_PREFIX_V1_TIME_UINT,
	SPOTFLOW_LOG_PREFIX_V1_TIME_ULONG,
	SPOTFLOW_LOG_PREFIX_V1_TIME_STRING,
} spotflow_log_prefix_t;

static atomic_size_t sequence;

static const char* skip_color_prefix(const char* fmt);
static size_t log_length_without_color_reset(const char* text, size_t len);

int spotflow_log_backend(const char* fmt, va_list args)
{
	if (!fmt) {
		SPOTFLOW_LOG("Missing log format");
		return -EINVAL;
	}

	struct message_metadata metadata = {
		.sequence_number = atomic_fetch_add_explicit(&sequence, 1, memory_order_relaxed),
	};

	const char* body_fmt = fmt;
	const char* prefix_end = NULL;
	spotflow_log_prefix_t esp_prefix = SPOTFLOW_LOG_PREFIX_NONE;
	const char* prefix = skip_color_prefix(fmt);

	/*
	 * ESP-IDF Log V1 embeds the level as a literal char after any ANSI color prefix.
	 * Supported prefixes: ^[EWIDV] \(%(d|i|u|lu|s)\) %s: .*
	 * Args start with timestamp and tag/source; severity is not a va_arg.
	 */
	if (*prefix && strchr("EWIDV", *prefix) && strncmp(prefix + 1, " (", 2) == 0) {
		if (strncmp(prefix + 3, "%d) %s:", 7) == 0 ||
		    strncmp(prefix + 3, "%i) %s:", 7) == 0) {
			esp_prefix = SPOTFLOW_LOG_PREFIX_V1_TIME_INT;
			prefix_end = prefix + 10;
		} else if (strncmp(prefix + 3, "%u) %s:", 7) == 0) {
			esp_prefix = SPOTFLOW_LOG_PREFIX_V1_TIME_UINT;
			prefix_end = prefix + 10;
		} else if (strncmp(prefix + 3, "%lu) %s:", 8) == 0) {
			esp_prefix = SPOTFLOW_LOG_PREFIX_V1_TIME_ULONG;
			prefix_end = prefix + 11;
		} else if (strncmp(prefix + 3, "%s) %s:", 7) == 0) {
			esp_prefix = SPOTFLOW_LOG_PREFIX_V1_TIME_STRING;
			prefix_end = prefix + 10;
		}
	}

	va_list args_after_prefix;
	va_copy(args_after_prefix, args);
	if (esp_prefix != SPOTFLOW_LOG_PREFIX_NONE) {
		switch (esp_prefix) {
		case SPOTFLOW_LOG_PREFIX_V1_TIME_INT:
			metadata.uptime_ms = va_arg(args_after_prefix, int);
			break;
		case SPOTFLOW_LOG_PREFIX_V1_TIME_UINT:
			metadata.uptime_ms = va_arg(args_after_prefix, unsigned int);
			break;
		case SPOTFLOW_LOG_PREFIX_V1_TIME_ULONG:
			metadata.uptime_ms = va_arg(args_after_prefix, unsigned long);
			break;
		case SPOTFLOW_LOG_PREFIX_V1_TIME_STRING:
			va_arg(args_after_prefix, const char*);
			break;
		case SPOTFLOW_LOG_PREFIX_NONE:
			/* Unreachable: the outer guard excludes NONE; kept for -Wswitch. */
			break;
		}
		metadata.source = va_arg(args_after_prefix, const char*);

		metadata.severity = spotflow_log_cbor_convert_char_log_lvl(*prefix);
		body_fmt = prefix_end;
		if (*body_fmt == ' ') {
			body_fmt++;
		}
	}

	// Keep args_after_prefix available for formatting the body after measuring it.
	va_list args_len;
	va_copy(args_len, args_after_prefix);
	int len = vsnprintf(NULL, 0, body_fmt, args_len);
	va_end(args_len);

	if (len < 0 || len >= CONFIG_SPOTFLOW_LOG_BUFFER_SIZE) {
		va_end(args_after_prefix);
		return 0;
	}

	size_t buffer_size = (size_t)len + 1;
	char* buffer = malloc(buffer_size);
	if (!buffer) {
		va_end(args_after_prefix);
		return 0;
	}

	len = vsnprintf(buffer, buffer_size, body_fmt, args_after_prefix);
	va_end(args_after_prefix);

	if (len < 0 || (size_t)len >= buffer_size) {
		free(buffer);
		return 0;
	}

	size_t template_len = log_length_without_color_reset(body_fmt, strlen(body_fmt));
	size_t body_len = log_length_without_color_reset(buffer, (size_t)len);
	spotflow_log_cbor_send(body_fmt, template_len, buffer, body_len, &metadata);

	free(buffer);
	// Forward the original format and arguments to the ESP-IDF log output.
	if (original_vprintf) {
		return original_vprintf(fmt, args);
	}
	return len;
}

/**
 * @brief Set the value at low level such that device doesn't generate the logs
 *
 * @param level
 */
void spotflow_log_backend_try_set_runtime_filter(uint8_t level)
{
#if CONFIG_SPOTFLOW_LOG_BACKEND_SET_RUNTIME_FILTERING

	esp_log_level_set("*", level); // Set log level for the provided tag

#endif /* CONFIG_SPOTFLOW_LOG_BACKEND_SET_RUNTIME_FILTERING */
}

static const char* skip_color_prefix(const char* fmt)
{
	if (strncmp(fmt, "\033[", 2) != 0) {
		return fmt;
	}

	const char* color_end = fmt + 2 + strspn(fmt + 2, "0123456789;");
	return *color_end == 'm' ? color_end + 1 : fmt;
}

static size_t log_length_without_color_reset(const char* text, size_t len)
{
	static const char reset[] = "\033[0m";
	const size_t reset_len = sizeof(reset) - 1;
	size_t end = len;
	if (end > 0 && text[end - 1] == '\n') {
		end--;
	}
	if (end >= reset_len && memcmp(text + end - reset_len, reset, reset_len) == 0) {
		return end - reset_len;
	}
	return len;
}
