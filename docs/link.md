# 03 · Link your project

## Existing CMake target

Copy `lib/modbus`, LICENSE and the [exported port](port.md) into your project. After `add_executable(firmware ...)` set the target’s CMSIS include directories and CPU flags, then add these lines to CMakeLists.txt. Keep the board startup and linker script.

```cmake
--8<-- "snippets/link.inc"
```

`modbus_attach` adds sources to the existing target. Set configuration include paths before calling it. Alternatively use `add_subdirectory(lib/modbus)` and link `modbus_lib` once. This static library defaults to BRIDGE without drivers. Set `MODBUS_ROLE` and active driver directories before adding the subdirectory to include ports. Apply any custom configuration and device includes to the library target too.

## Ready-made project

Choose the example matching your role. Its main function fixes the role. This mixed G070RB build uses manual DE on master and hardware DE on slave.

```sh
--8<-- "snippets/bridge.inc"
```

`MODBUS_ROLE` accepts MASTER, SLAVE or BRIDGE. Each active role has its own `MODBUS_MASTER_DRIVER_DIR` or `MODBUS_SLAVE_DRIVER_DIR`. Point each directory at a folder containing `driver.cmake`. The four mode switches above accept IRQ or DMA for TX and SW or HW for DE. RX remains interrupt-driven. Check **Available options** and **Current configuration**. Choose a fresh build directory when changing roles or ports to avoid stale cache entries. Invalid combinations, inactive role options and resource collisions stop configuration.

BRIDGE includes both independent roles. Only the example application implements caching. A custom target chooses how to connect the two roles.

Set [table sizes and timeout](api.md) in one configuration header. Perform a clean build. Check the linker map for one getter per selected role. For an unresolved getter check the driver source list. For duplicate main remove the demo entry point.

[Connect the application →](roles.md)
