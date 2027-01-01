# MODBUS · From board to application

![MODBUS embedded C library for Master, Slave and Bridge](assets/modbus_banner.png)

[v0.1.0 candidate](changelog.md) · [Migration](migration.md)

Read a known value first. Keep the example running while replacing one layer at a time. Already have a compatible driver? Start at step 3.

<div class="path"><a href="run/"><small>01</small>Run an example</a><a href="port/"><small>02</small>Port the driver</a><a href="link/"><small>03</small>Link your project</a><a href="roles/"><small>04</small>Connect the application</a></div>

## Who owns the data?

<div class="bus"><span>UART / ISR</span><b>→</b><span>RTU · CRC</span><b>→</b><span>PDU · FC03</span><b>→</b><span>hreg_data[0]</span></div>

The driver collects bytes. RTU delimits the frame and checks integrity. The function code selects the operation on application storage. Inspect each boundary when the value differs.

[API](api.md) · [EN / PL · File checklist](inventory.md) · [Unity](testing.md)
