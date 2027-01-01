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

The following module shows the entire foreground request/response cycle. Connect its 1 ms tick to SysTick or TIMER2_COMPA_vect.
```c
--8<-- "snippets/master.inc"
```
Compile this module into the executable instead of its existing master response handlers. After board setup call `start_master()`; continue only on `MODBUS_INIT_OK`. Call `request_sample()` once per application sample interval, only when `master_sample_pending()` is false and the previous result has been consumed. `master_app_poll()` runs every foreground loop; `master_app_1ms_tick()` runs exactly once per ms (do not duplicate the demo tick). Call the three `master_take_*` functions in the foreground with output pointers. A successful sample is 2001; the error functions return one stored event and clear it. This small example permits one outstanding FC03 request only.

| Queue result | Action |
|---|---|
| `MODBUS_MASTER_REQUEST_SENDED_TO_QUEUE` | Await a read/error callback, not success on the wire |
| `MODBUS_MASTER_FREE_QUEUE_EMPTY_ERROR` | Defer next request; keep servicing the manager |
| `MODBUS_MASTER_LIB_PDU_REQ_ERROR` | Check arguments, address and data count |
| `MODBUS_MASTER_LIB_RTU_SEND_ERROR` | Diagnose the driver/RTU path before retrying |

The communication error callback distinguishes CRC/frame errors from timeout using `resp_read_error`; the exception callback reports a valid protocol error from the remote slave. Disconnect the peer and observe timeout; from the PC separately send an out-of-range register request and observe a protocol exception. Never retry a write blindly.

The demo queues a coil read and write together. To write the fresh value schedule the write only after the read callback.

## Bridge

<div class="bus"><span>ID 1 ↓ · FC01 / FC03</span><b>→</b><span>bridge_coil_data / bridge_hreg_data</span><b>→</b><span>ID 1</span></div>
Use two independent drivers. Configure the downstream device as ID 1. In main_app_bridge initialize slave, register arrays, initialize master, then service both roles and polling. Check both init results in your application. SysTick calls main_app_bridge_1ms_tick once per ms.
```c
@@callbacks@@
```
Change register 0 downstream. After a successful refresh read it upstream. On stale data check ID, quantity and both UARTs. Add a validity flag and timestamp for disconnects. Upstream writes have no automatic forwarding.
