#include "frame_event.h"
#include <stddef.h>

void (*before_frame_flag_read)(void);
void (*after_frame_flag_read)(void);

modbus_status_flag_t read_frame_flag(volatile modbus_status_flag_t *flag)
{
    if (NULL != before_frame_flag_read)
    {
        before_frame_flag_read();
    }
    modbus_status_flag_t result = *flag;
    if (NULL != after_frame_flag_read)
    {
        after_frame_flag_read();
    }
    return result;
}
