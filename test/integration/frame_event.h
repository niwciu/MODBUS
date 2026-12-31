#pragma once

#include "modbus_type.h"

extern void (*before_frame_flag_read)(void);
extern void (*after_frame_flag_read)(void);
modbus_status_flag_t read_frame_flag(volatile modbus_status_flag_t *flag);
