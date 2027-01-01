# 03 · Link your project

## Existing CMake target

Copy `lib/modbus`, LICENSE, the G474RE example’s `Drivers/CMSIS` and the [exported port](port.md) into your project. This `CMakeLists.txt` checks linking for STM32G474RE with the ARM GCC toolchain.

```cmake
--8<-- "snippets/link.inc"
```

Use this `main.c` for the link check. Before running on hardware replace the test options `-nostartfiles -Wl,-e,main` with board startup and a linker script. Add hardware initialization and the application loop.

```c
--8<-- "snippets/link_main.inc"
```

Set the role, port directories, CMSIS paths, definitions and shared CPU flags before `add_subdirectory`. The library selects sources from the manifests and builds `modbus_lib.a`. Link it once. Keep application callbacks and board code in the executable. Without port settings the standalone library defaults to the BRIDGE core.

## Ready-made project

Choose the example matching your role. Its main function fixes the role. This mixed G070RB build uses manual DE on master and hardware DE on slave.

```sh
--8<-- "snippets/bridge.inc"
```

`MODBUS_ROLE` accepts MASTER, SLAVE or BRIDGE. Each active role has its own `MODBUS_MASTER_DRIVER_DIR` or `MODBUS_SLAVE_DRIVER_DIR`. Point each directory at a folder containing `driver.cmake`. The four mode switches above accept IRQ or DMA for TX and SW or HW for DE. RX remains interrupt-driven. Check **Available options** and **Current configuration**. Choose a fresh build directory when changing roles or ports to avoid stale cache entries. Invalid combinations, inactive role options and resource collisions stop configuration.

BRIDGE includes both independent roles. Only the example application implements caching. A custom target chooses how to connect the two roles.

Set [table sizes and timeout](api.md) in one configuration header. Perform a clean build. Check the linker map for one getter per selected role. For an unresolved getter check the active port directory and its `driver.cmake` manifest. For duplicate main remove the demo entry point.

[Connect the application →](roles.md)
