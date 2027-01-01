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

## Historical Doxygen HTML

There are three tracked scripts in `doc/MODBUS_lib_doc/html`. Keep the complete MIT notices already embedded in `dynsections.js` and `menudata.js` (Dimitri van Heesch). The bundled `jquery.js` matches [Doxygen 1.10.0](https://github.com/doxygen/doxygen/blob/ebc57c6dd303a980bd19dd74b8b61c8f3f5180ca/templates/html/jquery.js) byte for byte (SHA-256 `cabf3b44e84335927ed33dcb7e2b0420d5da0d113b8bcbbb5bffa047e2a5a6fc`). Its short headers identify six components. See the [upstream build notes](https://github.com/doxygen/doxygen/blob/ebc57c6dd303a980bd19dd74b8b61c8f3f5180ca/deps/jquery/README) for the jQuery UI subset, modified PowerTip and Touch Punch fix.

| Component | Official source text | Local copy |
|---|---|---|
| jQuery 3.6.0 | [LICENSE.txt](https://github.com/jquery/jquery/blob/0cc1ad64ab0f482c13d6edd2a5226f309dd00006/LICENSE.txt) | [MIT](LICENSES/jquery.txt) |
| jQuery UI 1.13.2 | [LICENSE.txt](https://github.com/jquery/jquery-ui/blob/d6c028cc2e214a4f9f3a787313ef03a17a33a008/LICENSE.txt) | [MIT](LICENSES/jquery-ui.txt) |
| scrollTo 2.1.2 | [LICENSE](https://github.com/flesler/jquery.scrollTo/blob/d33ae4515be21a76bb7907c94dd8a0ca0de7e49b/LICENSE) | [MIT](LICENSES/jquery.scrollTo.txt) |
| PowerTip 1.3.1 | [LICENSE.txt](https://github.com/stevenbenner/jquery-powertip/blob/90225c403c8246a0f154f0c0d6a02326d9cd3f4a/LICENSE.txt) | [MIT](LICENSES/jquery-powertip.txt) |
| SmartMenus 1.1.0 | [LICENSE-MIT](https://github.com/vadikom/smartmenus/blob/9a73dd16049c8ac0b000d0c7b23b47defed61015/LICENSE-MIT) | [MIT](LICENSES/smartmenus.txt) |

[jQuery UI Touch Punch 0.2.3](http://touchpunch.furf.com/) © 2011–2014 Dave Furfero. The [upstream README](https://github.com/furf/jquery-ui-touch-punch/blob/4bc009145202d9c7483ba85f3a236a8f3470354d/README.md) offers MIT or GPL v2 and requests attribution and a link. That snapshot identifies 0.2.3 in bower.json and has no standalone license file. Preserve its dual-license header. Include this register and license texts when copying the historical site separately.

## STM32CubeIDE project output

Under `examples` and `test/hw_test`, the G070RB projects contain 19 files attributed to STM32CubeIDE with STMicroelectronics notices.

| File | Copies | Copyright years |
|---|---:|---|
| `linker.ld` | 5 | 2023 |
| `Core/Startup/startup_stm32g070rbtx.s` | 4 | 2023 |
| `Core/Src/syscalls.c` | 4 | 2020–2022 |
| `Core/Src/sysmem.c` | 4 | 2022 |
| Bench `Core/Src/main.c` | 2 | 2022 |

The project owner confirmed that STM32CubeIDE generated all 19 files in the owner's own projects. They were not copied from an ST firmware package. The IDE version is unknown. Neither copyright years nor CMSIS versions establish which generator terms applied.

The project distributes these generated files under its [MIT license](LICENSE) and retains all original STMicroelectronics copyright notices. This treatment relies on the confirmed origin and [ST community guidance of 19 April 2022](https://community.st.com/stm32cubeide-mcus-28/sources-from-st-licensed-as-is-what-does-it-mean-17807) on selecting a license for project output. The guidance is not a version-specific license certificate. The AS-IS fallback in the headers describes warranty, not permission to redistribute.

SLA0048 concerns the software package itself. Neither Rev 4 (2018) nor the [agreement documented for STM32CubeIDE 2.3.0](https://dev.st.com/stm32cube-docs/stm32cubeide/2.3.0/en/docs/markup/SLAA48/SLA0048_STM32CubeIDE.html) identifies the version used here or automatically licenses an entire generated project. The separate terms for bundled components above still apply.
