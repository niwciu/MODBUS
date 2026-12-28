"""Validate the documented integration from a separate CMake project and exercise configuration failures."""
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

from check_matrix import EXAMPLES, ROOT, TEMPLATES, command


def reject(project, *flags, error):
    with tempfile.TemporaryDirectory() as out:
        result = subprocess.run(["cmake", "-S", project, "-B", out, "-G", "Ninja", *flags], text=True, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if not result.returncode or error not in result.stdout:
            raise RuntimeError(f"Expected {error} for {flags}\n{result.stdout}")


def check_selection(tmp):
    lib = ROOT / "lib/modbus"
    for role in ("MASTER", "SLAVE", "BRIDGE"):
        out = tmp / role
        args = [] if role == "BRIDGE" else [f"-DMODBUS_ROLE={role}"]
        command("cmake", "-S", lib, "-B", out, "-G", "Ninja", *args)
        command("cmake", "--build", out)
        objects = command("ar", "t", out / "modbus_lib.a").splitlines()
        for r in ("MASTER", "SLAVE"):
            if (f"modbus_{r.lower()}.c.o" in objects) != (role in (r, "BRIDGE")):
                raise RuntimeError(f"Wrong objects in {role}: {objects}")
    reject(lib, "-DMODBUS_ROLE=NONE", error="MODBUS_ROLE=")
    reject(lib, "-DMODBUS_ROLE=SLAVE", "-DMODBUS_MASTER_TX_MODE=DMA", error="inactive MASTER")
    reject(lib, "-DMODBUS_ROLE=MASTER", "-DMODBUS_SLAVE_DE_MODE=SW", error="inactive SLAVE")
    reject(lib, "-DMODBUS_SLAVE_TX_MODE=IRQ", error="MODBUS_SLAVE_DRIVER_DIR")
    master = EXAMPLES / "STM32G070RB_MODBUS_MASTER"
    reject(master, "-DMODBUS_ROLE=SLAVE", error="requires MODBUS_ROLE")
    reject(master, "-DMODBUS_MASTER_TX_MODE=POLL", error="MODBUS_MASTER_TX_MODE=")
    reject(master, "-DMODBUS_MASTER_DE_MODE=", error="MODBUS_MASTER_DE_MODE=")
    reject(master, f"-DMODBUS_MASTER_DRIVER_DIR={tmp}", error="driver.cmake")
    reject(master, f"-DMODBUS_MASTER_DRIVER_DIR={TEMPLATES}/STM32G070R/slave_usart2", error="DRIVER_ROLE=MASTER")
    avr = EXAMPLES / "ATmega328P_MODBUS_SLAVE"
    reject(avr, "-DMODBUS_SLAVE_TX_MODE=DMA", error="unsupported pair")
    reject(avr, "-DMODBUS_SLAVE_DE_MODE=HW", error="unsupported pair")
    bridge = EXAMPLES / "STM32G070RB_MODBUS_BRIDGE"
    for master_port, slave_port, conflict in [
        ("usart1", "usart1", "USART1"),
        ("usart3", "usart4", "USART3_USART4_LPUART1_IRQHandler"),
        ("usart1", "usart2", "DMA1_Channel2_3_IRQHandler"),
    ]:
        reject(bridge, f"-DMODBUS_MASTER_DRIVER_DIR={TEMPLATES}/STM32G070R/master_{master_port}",
               f"-DMODBUS_SLAVE_DRIVER_DIR={TEMPLATES}/STM32G070R/slave_{slave_port}",
               "-DMODBUS_MASTER_TX_MODE=DMA", "-DMODBUS_SLAVE_TX_MODE=DMA", error=conflict)
    for line in (ROOT / "snippets/bridge.inc").read_text().splitlines():
        command(*shlex.split(line.replace("out/bridge", str(tmp / "mixed"))))


def external(tmp):
    board = EXAMPLES / "STM32G474RE_MODBUS_SLAVE"
    project = tmp / "external application"
    shutil.copytree(ROOT / "lib/modbus", project / "lib/modbus")
    port = project / "Drivers/modbus_slave"
    copy = shlex.split((ROOT / "snippets/copy_port.inc").read_text())
    copy[2] = f"-DDEST={port}"
    command(*copy)
    reject_copy = subprocess.run(copy, cwd=ROOT, capture_output=True)
    if not reject_copy.returncode:
        raise RuntimeError("Existing port overwritten")
    (project / "main.c").write_text('#include "modbus_slave.h"\nint main(void) { return modbus_slave_init(RTU, 115200, NONE, 1); }\n')
    cmake = f"""cmake_minimum_required(VERSION 3.20)
project(application C)
add_executable(firmware main.c)
target_include_directories(firmware PRIVATE "{board}/Drivers/CMSIS/Device" "{board}/Drivers/CMSIS/Include")
target_compile_options(firmware PRIVATE -mcpu=cortex-m4 -mthumb -Wall -Werror)
target_link_options(firmware PRIVATE -mcpu=cortex-m4 -mthumb --specs=nosys.specs -nostartfiles -Wl,-e,main)
"""
    (project / "CMakeLists.txt").write_text(cmake + (ROOT / "snippets/link.inc").read_text())
    toolchain = f"-DCMAKE_TOOLCHAIN_FILE={EXAMPLES}/config/STM32/Toolchain-arm-gcc.cmake"
    out = tmp / "external-build"
    status = command("cmake", "-S", project, "-B", out, "-G", "Ninja", toolchain)
    if "MODBUS_SLAVE_TX_MODE = IRQ" not in status or "MODBUS_SLAVE_DE_MODE = SW" not in status:
        raise RuntimeError(status)
    command("cmake", "--build", out)
    symbols = command("arm-none-eabi-nm", out / "firmware")
    if "get_slave_RTU_driver_interface" not in symbols or "modbus_master_init" in symbols:
        raise RuntimeError("Wrong external application role")
    # The static library also accepts manifests from the parent CMake project.
    cmake_file = project / "CMakeLists.txt"
    direct = cmake_file.read_text()
    cmake_file.write_text(cmake + """
set(MODBUS_ROLE SLAVE CACHE STRING "Library role")
set(MODBUS_SLAVE_DRIVER_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/modbus_slave")
add_subdirectory(lib/modbus)
target_include_directories(modbus_lib PRIVATE $<TARGET_PROPERTY:firmware,INCLUDE_DIRECTORIES>)
target_compile_options(modbus_lib PRIVATE -mcpu=cortex-m4 -mthumb)
target_link_libraries(firmware PRIVATE modbus_lib)
""")
    static = tmp / "static-build"
    command("cmake", "-S", project, "-B", static, "-G", "Ninja", toolchain)
    command("cmake", "--build", static)
    if "get_slave_RTU_driver_interface" not in command("arm-none-eabi-nm", static / "firmware"):
        raise RuntimeError("Missing static driver")
    cmake_file.write_text(direct)
    manifest = port / "driver.cmake"
    original = manifest.read_text()
    for change, error in [
        ("set(DRIVER_PAIRS IRQ_SW DMA_HW)", "unsupported pair"),
        ("set(DRIVER_PAIRS IRQ_SW DMA_BAD)", "Invalid DRIVER_PAIRS"),
        ("set(DRIVER_DEFAULT BAD)", "Unsupported DRIVER_DEFAULT"),
        ("set(DRIVER_TX_DMA)", "missing module"),
        ("set(DRIVER_INCLUDES /nonexistent/include)", "missing include"),
        ("set(DRIVER_CORE)", "DRIVER_CORE"),
        ("set(DRIVER_RESOURCES_DMA DMA1_Channel2 DMA1_Channel2)", "resource conflict"),
    ]:
        manifest.write_text(original + change + "\n")
        reject(project, toolchain, "-DMODBUS_SLAVE_TX_MODE=DMA", error=error)
    manifest.write_text(original)
    (port / "modbus_tx_dma.c").unlink()
    reject(project, toolchain, error="missing driver file")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        check_selection(Path(tmp))
        external(Path(tmp))
    print("Role, driver, resource conflict and external integration checks passed")
