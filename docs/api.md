# API and configuration

Reinitialize only with an empty queue and no TX, RX, pending response, frame gap or error recovery in progress. Pause the role manager and its interrupts during the change. The application must enforce these conditions. Invalid arguments leave the configuration unchanged.

## Master

Call `modbus_master_init(RTU, baud, parity)`. Call
`update_modbus_master_manager()` repeatedly in the main loop and
`update_modbus_master_timout_timer()` every millisecond. The spelling
`timout` is part of the current API.

For example, `modbus_master_read_holding_reg(0, 1, 7)` requests one register
at address 0 from device 7. Check the returned `modbus_master_req_ret_t` before
queueing more work. Obtain the value through `modbus_master_hreg_read` and
handle exceptions through `modbus_master_hreg_exception`. Supply application
implementations of the weak hooks declared in `modbus_master_data_interface.h`.

| Function (hex) | Entry point after `modbus_master_` | Arguments in order |
|---|---|---|
| 01, 02 | `read_coils`, `read_discrete_inputs` | address, quantity, ID |
| 03, 04 | `read_holding_reg`, `read_input_reg` | address, quantity, ID |
| 05, 06 | `write_single_coil`, `write_single_reg` | address, ID, value |
| 0F, 10 | `write_multiple_coils`, `write_multiple_reg` | address, quantity, ID, data pointer |

FC0F/FC10 copy the supplied values into the request buffer synchronously before queueing. The caller's array must be valid during the call; unlike slave storage, it need not remain live after the call returns. These examples require a writable map covering both addresses.

```c
--8<-- "snippets/write.inc"
```

Await write confirmation via `modbus_master_coil_write` or `modbus_master_hreg_write`.

With the default setting the deadline is the 1000th 1 ms call to `update_modbus_master_timout_timer()` after TX completion (USART TC). The end of 3.5T must precede that tick. If both interrupts are pending, service order breaks the tie. Processing the last tick first means timeout. Delaying the manager does not extend the deadline. Accuracy depends on tick phase and regularity.

A master callback may enqueue a request. A recursive call to `update_modbus_master_manager()` returns without processing the frame twice. Run the manager from a single loop or task. The recursion guard does not synchronize threads.

## Slave

Run `check_modbus_request()` from one loop or task. A recursive call from a slave callback returns immediately. Each request triggers a single notification. The guard does not synchronize threads.

Call `modbus_slave_init(RTU, baud, parity, slave_ID)`. Register persistent
storage for each address, then poll `check_modbus_request()` in the loop.

```c
static modbus_reg_t temperature = 215;
register_app_data_to_modbus_slave_inreg_table(0, &temperature);
```

Read that input register with function 04. For the other tables replace
`inreg` with `hreg`, `coils` or `din`. Bit tables take `modbus_coil_disin_t *`.
Coordinate access if interrupts or other tasks also update the data.

## Address map

| Object | FC read | FC write | C type | Raw address / common display |
|---|---|---|---|---|
| Coil | 01 | 05, 0F | `modbus_coil_disin_t` | 21 / 00022 |
| Discrete input | 02 | — | `modbus_coil_disin_t` | 0 / 10001 |
| Input register | 04 | — | `modbus_reg_t` | 0 / 30001 |
| Holding register | 03 | 06, 10 | `modbus_reg_t` | 0 / 40001 |

Send the raw zero-based PDU address, not the displayed 4xxxx register number. Each map is independent; unregistered/out-of-range addresses report exception 02. Exception 01 means illegal function; exception 03 means illegal data value. For a specific device check its actual map and access permissions; do not assume any address is writable.

## Compile-time settings

Rebuild all translation units after editing `lib/modbus/modbus_config.h`.

| Setting | Default | Sizing check |
|---|---:|---|
| MODBUS_MASTER_MAX_MSG_QUEUE_ITEMS | 10 | Peak pending requests and RAM |
| MODBUS_MASTER_RESP_TIME_OUT_MS | 1000 | Measure device latency at the slowest baud |
| MODBUS_MASTER_REQ_REPEAT_ON_ANY_ERROR | 1 | Review repeated writes for side effects |
| MAIN_APP_COILS_QTY, MAIN_APP_DISCRET_INPUTS_QTY | 100 each | Mapped bit addresses |
| MAIN_APP_INPUT_REG_QTY, MAIN_APP_HOLDING_REG_QTY | 100 each | Mapped register addresses |

The table sizes above apply outside `UNIT_TEST`. Check the test configuration
separately before extrapolating memory usage.

[Exact declarations and configuration checklist](inventory.md) · [Application examples](roles.md)
