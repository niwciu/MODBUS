# Changelog

## v0.1.0 · Candidate prepared 2027-01-01

First planned release of the static C library for Modbus RTU Master, Slave and Bridge. STM32G070, STM32G474 and ATmega328P examples are build-tested. Physical HIL testing is pending. See [GitHub Releases](https://github.com/niwciu/MODBUS/releases) for publication status.

Existing applications should check the initialization result, rename `fun_conde` to `fun_code` and review the change from 20 to 1000 ms. See [migration](migration.md).

- Added CMake role, TX and DE selection, per-port manifests and combination tests.
- Added a MkDocs integration guide, Polish and English integration paths and hardware checklist.
- Added documentation checks and separate Pages and Release dry runs.
- Updated RTU validation, RX handling, timeout, example addresses, AVR memory settings and firmware checks.
