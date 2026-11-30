#ifndef SPOTFLOW_LOG_CBOR_H
#define SPOTFLOW_LOG_CBOR_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

struct message_metadata;

uint8_t* spotflow_log_cbor(const char* log_template, size_t template_len, const char* body,
			   size_t body_len, size_t* out_len, const struct message_metadata* metadata);
void spotflow_log_cbor_send(const char* log_template, size_t template_len, const char* body,
			    size_t body_len, const struct message_metadata* metadata);

uint32_t spotflow_cbor_convert_log_level_to_severity(uint8_t lvl);
uint8_t spotflow_cbor_convert_severity_to_log_level(uint32_t severity);
uint8_t spotflow_log_cbor_convert_char_log_lvl(const char lvl);

#ifdef __cplusplus
}
#endif

#endif
