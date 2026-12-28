# 04 · Connect the application

After [linking](link.md), choose one application below. Stop on initialization failure.

## Slave

In your application module call `start_slave()` after board setup. On success run `check_modbus_request()` in every loop iteration.
```c
--8<-- "snippets/slave.inc"
```
Expand the map using the loop in `register_modbus_data`. Update EXAMPLE_DATA_QTY and initializers together. Coil 21 drives the demo LED. Keep room for that address. Optional event hooks observe requests and replies.
```c
@@register@@
```

## Master

Initialize with `modbus_master_init(RTU, 115200, NONE)`. After MODBUS_INIT_OK call `request_sample()` once. Run `update_modbus_master_manager()` in the loop. Use the shared tick from SysTick or TIMER2_COMPA_vect when retaining the demo. Otherwise call `update_modbus_master_timout_timer()` once per ms.
```c
--8<-- "snippets/master.inc"
```
Compile the handler in the executable. Expect sample_ready and 2001 after the reply. Clear the flag after consuming the sample. Queue acceptance only starts the transaction. On queue exhaustion defer work. Inspect PDU arguments or driver failures before retrying. Handle exceptions, timeout and communication errors separately.

The demo queues a coil read and write together. To write the fresh value schedule the write only after the read callback.

## Bridge

<div class="bus"><span>ID 1 ↓ · FC01 / FC03</span><b>→</b><span>bridge_coil_data / bridge_hreg_data</span><b>→</b><span>ID 1</span></div>
Use two independent drivers. Configure the downstream device as ID 1. In main_app_bridge initialize slave, register arrays, initialize master, then service both roles and polling. Check both init results in your application. SysTick calls main_app_bridge_1ms_tick once per ms.
```c
@@callbacks@@
```
Change register 0 downstream. After a successful refresh read it upstream. On stale data check ID, quantity and both UARTs. Add a validity flag and timestamp for disconnects. Upstream writes have no automatic forwarding.
