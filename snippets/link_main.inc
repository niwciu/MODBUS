#include "modbus_slave.h"

int main(void)
{
    return modbus_slave_init(RTU, 115200, NONE, 1);
}
