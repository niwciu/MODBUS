"""Validate the documented integration from a separate CMake project and exercise configuration failures."""
from pathlib import Path
import shlex
import shutil
import subprocess
import tempfile

from check_matrix import EXAMPLES, ROOT, TEMPLATES, check_image, command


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
    reject(master, f"-DMODBUS_MASTER_DRIVER_DIR={TEMPLATES}/STM32G474RE/master_usart1", error="driver MCU")
    fixed = tmp / "fixed"
    shutil.copytree(TEMPLATES / "ATmega328P/master", fixed)
    with (fixed / "driver.cmake").open("a") as file:
        file.write("\nset(DRIVER_PAIRS IRQ_SW DMA_HW)\n")
    reject(EXAMPLES / "ATmega328P_MODBUS_MASTER", f"-DMODBUS_MASTER_DRIVER_DIR={fixed}", error="exactly one pair")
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


def check_avr_export(tmp):
    project = EXAMPLES / "ATmega328P_MODBUS_MASTER"
    port = tmp / "avr"
    out = tmp / "avr-build"
    command("cmake", f"-DPORT={TEMPLATES}/ATmega328P/master", f"-DDEST={port}", "-P", TEMPLATES / "copy_port.cmake")
    with (port / "modbus_avr_baud.h").open("a") as file:
        file.write("\n// Local baud settings\n")
    second = tmp / "avr-second"
    command("cmake", f"-DPORT={port}", f"-DDEST={second}", "-P", TEMPLATES / "copy_port.cmake")
    if (second / "modbus_avr_baud.h").read_bytes() != (port / "modbus_avr_baud.h").read_bytes():
        raise RuntimeError("Local AVR header overwritten")
    port = second
    command("cmake", "-S", project, "-B", out, "-G", "Ninja", f"-DMODBUS_MASTER_DRIVER_DIR={port}", "-DCMAKE_BUILD_TYPE=Debug")
    command("cmake", "--build", out)
    check_image(out, {"MASTER": port}, {"MASTER": "IRQ_SW"}, True)


def check_export(tmp):
    project = EXAMPLES / "STM32G070RB_MODBUS_MASTER"
    source = tmp / "restricted"
    port = tmp / "exported"
    shutil.copytree(project / "Drivers/modbus_master", source)
    manifest = source / "driver.cmake"
    manifest.write_text(manifest.read_text().replace("IRQ_SW IRQ_HW DMA_SW DMA_HW", "DMA_HW"))
    command("cmake", f"-DPORT={source}", f"-DDEST={port}", "-P", TEMPLATES / "copy_port.cmake")
    # Place the NVIC setup and vector together. The call from init pulls this archive member into the ELF.
    core = port / "modbus_driver_interface.c"
    code = core.read_text()
    start = code.index("static void USART_set_and_enable_interrupts(void)\n{")
    end = code.index("static void TIMER_init", start)
    setup = code[start:end].replace("static void", "void")
    code = code[:start] + code[end:]
    core.write_text(code.replace("static void USART_set_and_enable_interrupts", "void USART_set_and_enable_interrupts").replace("void MODBUS_USART_IRQHandler(void)", "void handle_usart_interrupt(void)"))
    (port / "irq.c").write_text('#include "modbus_driver_private.h"\nvoid handle_usart_interrupt(void);\n' + setup + 'void MODBUS_USART_IRQHandler(void) { handle_usart_interrupt(); }\n')
    with (port / "driver.cmake").open("a") as file:
        file.write('\nlist(APPEND DRIVER_CORE "${CMAKE_CURRENT_LIST_DIR}/irq.c")\n')
    second = tmp / "second"
    command("cmake", f"-DPORT={port}", f"-DDEST={second}", "-P", TEMPLATES / "copy_port.cmake")
    for file in port.iterdir():
        if file.read_bytes() != (second / file.name).read_bytes():
            raise RuntimeError(f"Re-export changed {file}")
    port = second
    out = tmp / "restricted-build"
    flag = f"-DMODBUS_MASTER_DRIVER_DIR={port}"
    reject(project, flag, "-DMODBUS_MASTER_TX_MODE=IRQ", error="unsupported pair")
    command("cmake", "-S", project, "-B", out, "-G", "Ninja", flag, "-DCMAKE_BUILD_TYPE=Debug")
    command("cmake", "--build", out)
    check_image(out, {"MASTER": port}, {"MASTER": "DMA_HW"}, False)


def add_private_hal(port, role, other):
    hal = port / "hal"
    hal.mkdir()
    (hal / "board.h").write_text(f"void {role}_clock(void);\n")
    (hal / "board.c").write_text(f"void {role}_clock(void) {{}}\n")
    with (port / "driver.cmake").open("a") as file:
        file.write(f"""
add_library({role}_hal STATIC "${{CMAKE_CURRENT_LIST_DIR}}/hal/board.c")
target_include_directories({role}_hal PUBLIC "${{CMAKE_CURRENT_LIST_DIR}}/hal")
target_compile_definitions({role}_hal PUBLIC {role}_HAL)
target_compile_options({role}_hal PUBLIC -D{role}_OPT)
add_library({role}_debug INTERFACE)
add_library({role}_release INTERFACE)
target_compile_definitions({role}_debug INTERFACE {role}_DEBUG)
target_compile_definitions({role}_release INTERFACE {role}_RELEASE)
set(DRIVER_LIBRARIES general {role}_hal debug {role}_debug optimized {role}_release)
""")
    core = port / "modbus_driver_interface.c"
    guard = f"""#include <board.h>
#if defined({other}_HAL) || defined({other}_OPT) || !defined({role}_HAL) || !defined({role}_OPT)
#error Private HAL options leaked or missing
#endif
#if defined({other}_DEBUG) || defined({other}_RELEASE) || defined({role}_DEBUG) == defined({role}_RELEASE)
#error Wrong configuration dependency
#endif
"""
    core.write_text(guard + core.read_text().replace("    USART_GPIO_init();", f"    {role}_clock();\n    USART_GPIO_init();"))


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
    shutil.copytree(board / "Drivers/CMSIS", project / "Drivers/CMSIS")
    command(*[arg.replace("SLAVE", "MASTER").replace("modbus_slave", "modbus_master") for arg in copy])
    add_private_hal(port, "slave", "master")
    add_private_hal(project / "Drivers/modbus_master", "master", "slave")
    snippet = (ROOT / "snippets/link.inc").read_text()
    cmake_file = project / "CMakeLists.txt"
    toolchain = f"-DCMAKE_TOOLCHAIN_FILE={EXAMPLES}/config/STM32/Toolchain-arm-gcc.cmake"
    for role in ("MASTER", "BRIDGE", "SLAVE"):
        source = '#include "modbus_master.h"\n#include "modbus_slave.h"\nint main(void) { return 0'
        cmake = snippet.replace("MODBUS_ROLE SLAVE", "MODBUS_ROLE " + role)
        if role != "SLAVE":
            source += " + modbus_master_init(RTU, 115200, NONE)"
            slave = next(line for line in snippet.splitlines() if line.startswith("set(MODBUS_SLAVE_DRIVER_DIR"))
            master = slave.replace("SLAVE", "MASTER").replace("slave", "master")
            cmake = cmake.replace(slave, master if role == "MASTER" else master + "\n" + slave)
        if role != "MASTER":
            source += " + modbus_slave_init(RTU, 115200, NONE, 1)"
        if role == "SLAVE":
            shutil.copyfile(ROOT / "snippets/link_main.inc", project / "main.c")
        else:
            (project / "main.c").write_text(source + "; }\n")
        cmake_file.write_text(cmake)
        if role == "BRIDGE":
            for mode in ("Debug", "Release"):
                build = tmp / mode.lower()
                command("cmake", "-S", project, "-B", build, "-G", "Ninja", toolchain, f"-DCMAKE_BUILD_TYPE={mode}")
                command("cmake", "--build", build)
                commands = command("ninja", "-C", build, "-t", "commands")
                for name in ("master", "slave"):
                    if f"-D{name}_{mode.upper()}" not in commands:
                        raise RuntimeError(f"Wrong HAL for {mode}")
        out = tmp / ("external-" + role)
        status = command("cmake", "-S", project, "-B", out, "-G", "Ninja", toolchain)
        command("cmake", "--build", out)
        symbols = command("arm-none-eabi-nm", out / "firmware")
        for r in ("MASTER", "SLAVE"):
            active = role in (r, "BRIDGE")
            if (f" T get_{r.lower()}_RTU_driver_interface" in symbols) != active:
                raise RuntimeError(f"Wrong external application role: {role}")
            if (f" T {r.lower()}_clock" in symbols) != active:
                raise RuntimeError(f"Wrong HAL linked for {role}")
            tx = "DMA" if r == "MASTER" else "IRQ"
            if active and (f"MODBUS_{r}_TX_MODE = {tx}" not in status or f"MODBUS_{r}_DE_MODE = HW" not in status):
                raise RuntimeError(status)
    manifest = port / "driver.cmake"
    original = manifest.read_text()
    for change, error in [
        ("set(DRIVER_PAIRS IRQ_HW DMA_SW)", "unsupported pair"),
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
        check_avr_export(Path(tmp))
        check_export(Path(tmp))
        external(Path(tmp))
    print("Role, driver, resource conflict and external integration checks passed")
