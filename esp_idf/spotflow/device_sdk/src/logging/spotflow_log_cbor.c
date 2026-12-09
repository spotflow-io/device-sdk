#include "logging/spotflow_log_cbor.h"

#include "spotflow.h"
#include "configs/spotflow_config_options.h"
#include "logging/spotflow_log_backend.h"
#include "logging/spotflow_log_queue.h"
#include "net/spotflow_mqtt.h"

#include <stdlib.h>

#include "cbor.h"
#include "esp_log_level.h"

/* optimized property keys */
#define KEY_MESSAGE_TYPE 0x00
#define LOGS_MESSAGE_TYPE 0x00
#define KEY_BODY 0x01
#define KEY_BODY_TEMPLATE 0x02
/* (unused for now) */
#define KEY_BODY_TEMPLATE_VALUES 0x03
#define KEY_SEVERITY 0x04
#define KEY_LABELS 0x05
#define KEY_DEVICE_UPTIME_MS 0x06
#define KEY_SEQUENCE_NUMBER 0x0D

typedef enum {
	LOG_SEVERITY_ERROR = 0x3C, // Error
	LOG_SEVERITY_WARN = 0x32, // Warn
	LOG_SEVERITY_INFO = 0x28, // Info
	LOG_SEVERITY_DEBUG = 0x1E, // Debug
} LogSeverity;

uint8_t* spotflow_log_cbor(const char* log_template, size_t template_len, const char* body,
			   size_t body_len, size_t* out_len,
			   const struct message_metadata* metadata)
{
	if (!log_template || !body || !out_len || !metadata) {
		SPOTFLOW_LOG("Invalid log arguments for CBOR encoding");
		return NULL;
	}

	CborEncoder encoder;
	CborEncoder map_encoder;
	CborEncoder labels_encoder;

	uint8_t* buf = malloc(CONFIG_SPOTFLOW_CBOR_LOG_MAX_LEN);
	if (!buf) {
		SPOTFLOW_LOG("Failed to allocate CBOR buffer");
		return NULL;
	}

	int has_severity = metadata->severity != 0;
	int has_source = metadata->source && metadata->source[0] != '\0';
	if (body_len > 0 && body[body_len - 1] == '\n') {
		body_len--;
	}

	cbor_encoder_init(&encoder, buf, CONFIG_SPOTFLOW_CBOR_LOG_MAX_LEN, 0);
	cbor_encoder_create_map(&encoder, &map_encoder, 5 + has_severity + has_source);
	cbor_encode_uint(&map_encoder, KEY_MESSAGE_TYPE);
	cbor_encode_uint(&map_encoder, LOGS_MESSAGE_TYPE);

	cbor_encode_uint(&map_encoder, KEY_BODY);
	cbor_encode_text_string(&map_encoder, body, body_len);

	if (has_severity) {
		cbor_encode_uint(&map_encoder, KEY_SEVERITY);
		cbor_encode_uint(&map_encoder, metadata->severity);
	} else {
		SPOTFLOW_DEBUG("Log severity is 0, skipping severity field in CBOR");
	}

	cbor_encode_uint(&map_encoder, KEY_BODY_TEMPLATE);
	cbor_encode_text_string(&map_encoder, log_template, template_len);

	cbor_encode_uint(&map_encoder, KEY_SEQUENCE_NUMBER);
	cbor_encode_uint(&map_encoder, metadata->sequence_number);

	cbor_encode_uint(&map_encoder, KEY_DEVICE_UPTIME_MS);
	cbor_encode_uint(&map_encoder, metadata->uptime_ms);

	if (has_source) {
		cbor_encode_uint(&map_encoder, KEY_LABELS);
		cbor_encoder_create_map(&map_encoder, &labels_encoder, 1);
		cbor_encode_text_stringz(&labels_encoder, "source");
		cbor_encode_text_stringz(&labels_encoder, metadata->source);
		cbor_encoder_close_container(&map_encoder, &labels_encoder);
	} else {
		SPOTFLOW_DEBUG("Log source is empty, skipping source field in CBOR");
	}

	cbor_encoder_close_container(&encoder, &map_encoder);
	*out_len = cbor_encoder_get_buffer_size(&encoder, buf);
	return buf;
}

void spotflow_log_cbor_send(const char* log_template, size_t template_len, const char* body,
			    size_t body_len, const struct message_metadata* metadata)
{
	if (!log_template || !body || !metadata) {
		SPOTFLOW_LOG("Invalid log arguments for CBOR sending");
		return;
	}

	if (body_len == 0 || body_len >= CONFIG_SPOTFLOW_LOG_BUFFER_SIZE) {
		return;
	}

	uint8_t log_level = spotflow_cbor_convert_severity_to_log_level(metadata->severity);
	if (log_level > spotflow_config_get_sent_log_level()) {
		return;
	}

	size_t encoded_len;
	uint8_t* encoded = spotflow_log_cbor(log_template, template_len, body, body_len,
					     &encoded_len, metadata);
	if (!encoded) {
		return;
	}

	spotflow_queue_push(encoded, encoded_len);
	spotflow_mqtt_notify_action(SPOTFLOW_MQTT_NOTIFY_LOGS);
	free(encoded);
}

/**
 * @brief Convert log level to Cloud severity values
 *
 * @param lvl
 * @return uint32_t
 */
uint32_t spotflow_cbor_convert_log_level_to_severity(uint8_t lvl)
{
	switch (lvl) {
	case ESP_LOG_ERROR:
		return LOG_SEVERITY_ERROR;
	case ESP_LOG_WARN:
		return LOG_SEVERITY_WARN;
	case ESP_LOG_INFO:
		return LOG_SEVERITY_INFO;
	case ESP_LOG_DEBUG:
		return LOG_SEVERITY_DEBUG;
	default:
		return 0; /* unknown level */
	}
}

/**
 * @brief Convert cloud severity values to log level
 *
 * @param severity
 * @return uint8_t
 */
uint8_t spotflow_cbor_convert_severity_to_log_level(uint32_t severity)
{
	switch (severity) {
	case 70:
		return ESP_LOG_ERROR;
	case LOG_SEVERITY_ERROR:
		return ESP_LOG_ERROR;
	case LOG_SEVERITY_WARN:
		return ESP_LOG_WARN;
	case LOG_SEVERITY_INFO:
		return ESP_LOG_INFO;
	case LOG_SEVERITY_DEBUG:
		return ESP_LOG_DEBUG;
	default:
		return ESP_LOG_DEBUG;
	}
}

/**
 * @brief Convert the Char value we get from the log to ESP LOG LEVEL
 *
 * @param lvl
 * @return uint8_t
 */
uint8_t spotflow_log_cbor_convert_char_log_lvl(const char lvl)
{
	switch (lvl) {
	case 'E':
		return LOG_SEVERITY_ERROR;
		break; //Error
	case 'W':
		return LOG_SEVERITY_WARN;
		break; //Warning
	case 'I':
		return LOG_SEVERITY_INFO;
		break; //Info
	case 'D':
		return LOG_SEVERITY_DEBUG;
		break; //Debug
	case 'V':
		return LOG_SEVERITY_DEBUG;
		break; //Verbose right now set to debug
	default:
		return 0;
		break; //In case no log type set it to 0, unknown level
	}
}
