# Third-party materials

The [project license](LICENSE) covers the MODBUS code. The Release dry run packages only `lib/modbus` and `LICENSE`. GitHub's automatic repository archives also contain the following materials. Keep their original file headers and the applicable license texts when redistributing them.

## Verified source matches

Paths under `Drivers/CMSIS` apply to both `examples` and `test/hw_test`. Comparisons ignore CRLF versus LF. These are matching upstream snapshots, not claims about the original download dates.

| Local files | Official source and original license | Local license |
|---|---|---|
| 97 files in `Include` (24 distinct names) | [Arm CMSIS_5 5.6.0, CMSIS/Core/Include](https://github.com/ARM-software/CMSIS_5/tree/b5f0603d6a584d1724d952fd8b0737458b90d62b/CMSIS/Core/Include), LICENSE.txt | [Apache-2.0](LICENSES/Arm-CMSIS.txt) |
| 10 G0 files in `Device` | [ST cmsis-device-g0 v1.4.3, Include](https://github.com/STMicroelectronics/cmsis-device-g0/tree/3a23e1224417f3f2d00300ecd620495e363f2094/Include), LICENSE.md | [Apache-2.0](LICENSES/ST-G0.md) |
| 9 G4 files in `Device` | [ST cmsis-device-g4 v1.2.3, Include](https://github.com/STMicroelectronics/cmsis-device-g4/tree/318b2055d41b6daf503073dcfb5b392ca907ceb4/Include), License.md | [Apache-2.0](LICENSES/ST-G4.md) |
| Seven C and header files in `test/unity/core` and `test/unity/fixture` | [ThrowTheSwitch Unity, src and extras/fixture/src](https://github.com/ThrowTheSwitch/Unity/tree/c6dc96f3872f947ea7f70188440c1282ca696ff5), docs/license.txt | [MIT](LICENSES/Unity.txt) |

All five local copies of `stm32g070xx.h` comment out the include of `system_stm32g0xx.h`. The other CMSIS headers match upstream. Unity adapts include paths and blank lines. The Unity license retains the upstream literal `<year>`. No separate NOTICE was found for these components at the linked revisions.

## Scope still to verify before distributing the full tree

- The G070RB projects carry 19 STM32CubeIDE-generated files with ST headers. These are five `linker.ld` files, four each of `Core/Src/syscalls.c`, `Core/Src/sysmem.c` and `Core/Startup/startup_stm32g070rbtx.s`, and two bench `Core/Src/main.c` files. Their headers refer to an accompanying license. Obtain the original project distribution and applicable generator terms from the project owner. The CMSIS license above does not establish terms for these files.
- The historical Doxygen 1.10.0 output in `doc/MODBUS_lib_doc/html` includes JavaScript with separate notices, including jQuery 3.6.0 and plugins in `jquery.js`. Retain those notices and verify the bundled texts before redistributing this generated output.
