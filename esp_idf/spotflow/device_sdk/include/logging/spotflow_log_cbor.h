#ifndef SPOTFLOW_LOG_CBOR_H
#define SPOTFLOW_LOG_CBOR_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct message_metadata;

/**
 * @brief Encode a log message as CBOR.
 *
 * @param log_template Template bytes
 * @param template_len Number of template bytes to encode
 * @param body Formatted message bytes
 * @param body_len Number of body bytes before removing a trailing newline, if present
 * @param out_len Receives the encoded message length in bytes on success
 * @param metadata Log message metadata
 * @return Allocated CBOR buffer that the caller must free, or NULL on invalid arguments or
 *         allocation failure.
 */
uint8_t* spotflow_log_cbor(const char* log_template, size_t template_len, const char* body,
			   size_t body_len, size_t* out_len,
			   const struct message_metadata* metadata);

/**
 * @brief Encode and queue a log message if it meets the upload filters.
 *
 * @param log_template Template bytes
 * @param template_len Number of template bytes to encode
 * @param body Formatted message bytes
 * @param body_len Number of body bytes before removing a trailing newline, if present
 * @param metadata Log message metadata
 */
void spotflow_log_cbor_send(const char* log_template, size_t template_len, const char* body,
			    size_t body_len, const struct message_metadata* metadata);

uint32_t spotflow_cbor_convert_log_level_to_severity(uint8_t lvl);
uint8_t spotflow_cbor_convert_severity_to_log_level(uint32_t severity);
uint8_t spotflow_log_cbor_convert_char_log_lvl(const char lvl);

#ifdef __cplusplus
}
#endif

#endif /* SPOTFLOW_LOG_CBOR_H */
