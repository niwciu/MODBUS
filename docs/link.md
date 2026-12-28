# 03 · Link your project

Reuse [the tested driver](port.md). Copy `lib/modbus` and LICENSE. Add these lines after your executable target `firmware` in CMakeLists.txt. Keep your board startup, clocks and linker.
```cmake
--8<-- "snippets/link.inc"
```
For two ports replace the single source with both role-specific driver files from the [inventory](inventory.md). In an IDE follow the selected example’s C_SRCS and INCLUDE_DIRS for the library only. Avoid compiling those C files twice.

Set [table sizes and timeout](api.md) in one configuration header. Perform a clean build. Check the linker map for one getter per selected role. For an unresolved getter check the driver source list. For duplicate main remove the demo entry point.

[Connect the application →](roles.md)
