#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "driver/twai.h"

bool can_init(void);
bool can_init_bitrate(uint32_t bitrate_kbps);
bool can_init_listen_only(uint32_t bitrate_kbps);
void can_deinit(void);
bool can_send(uint32_t id, const uint8_t *data, uint8_t len);
bool can_receive(twai_message_t *msg, uint32_t timeout_ms);
