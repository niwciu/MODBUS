"""Build example and hardware test firmware, then check the linked interrupt handlers."""

from pathlib import Path
import re
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
EXAMPLES = ROOT / "examples"
LIB = ROOT / "lib/modbus"


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True)


def symbols(elf, compiler):
    output = subprocess.check_output([compiler + "-nm", elf], text=True)
    return set(re.findall(r"^\w+ T (\w+)$", output, re.MULTILINE))


def check_avr(elf):
    size = subprocess.check_output(["avr-size", elf], text=True)
    _, data, bss, *_ = size.splitlines()[1].split()
    available = 2048 - int(data) - int(bss)
    print(f"{elf.name}: {available} bytes available for stack and heap", flush=True)
    # Keep an explicit SRAM reserve for ISR nesting and toolchain differences.
    if available < 320:
        raise RuntimeError(f"Insufficient SRAM margin in {elf}")
    required = {"__vector_11", "__vector_18", "__vector_19", "__vector_20"}
    if "MASTER" in elf.name:
        required.add("__vector_7")
    return required - symbols(elf, "avr")


def check_arm(project, elf):
    required = set()
    for config in project.rglob("*driver_config.h"):
        if config.parent.name in ("Inc", "STM32G0_Drivers"):
            required.update(
                re.findall(
                    r"^#define MODBUS_\w+_IRQHandler\s+(\w+)",
                    config.read_text(),
                    re.MULTILINE,
                )
            )
    if "SLAVE" not in project.name:
        required.add("SysTick_Handler")
        core = next(project.rglob("core_init.c"), None)
        if core is None:
            core = next((project / path for path in (project / "CMakeLists.txt").read_text().split() if path.endswith("core_init.c")))
        if "SysTick_CTRL_TICKINT_Msk" not in core.read_text():
            raise RuntimeError(f"SysTick interrupt disabled in {core}")
    if not any(name.startswith("TIM") for name in required):
        raise RuntimeError(f"No handlers in {project}")
    return required - symbols(elf, "arm-none-eabi")


def build(project, mode):
    if project.name.endswith("_MASTER"):
        config = (project / "Core/Inc/main.h").read_text()
        if not re.search(r"#define SLAVE_ADDRES_EXAMPLE_NODE\s+0x01\b", config):
            raise RuntimeError(f"Master and example slave addresses differ in {project}")
    out = project / mode
    run("cmake", "-S", project, "-B", out, "-GNinja", f"-DCMAKE_BUILD_TYPE={mode}")
    run("cmake", "--build", out)
    (elf,) = out.glob("*.elf")
    missing = check_avr(elf) if project.name.startswith("AT") else check_arm(project, elf)
    if missing:
        raise RuntimeError(f"{elf.name} missing strong IRQ handlers: {missing}")


def link_template(tmp, project, role, driver, compiler, flags):
    """Use the example entry point but substitute the selected driver and configuration."""
    core = project / "Core"
    internal = LIB / (role + "_internall")
    sources = [
        core / "Src/main.c",
        EXAMPLES / f"src/main_app_{role}.c",
        LIB / f"modbus_{role}.c",
        *internal.glob("*.c"),
        *(LIB / "common").glob("*.c"),
    ]
    if role == "slave":
        sources.append(core / "Src/LED_driver.c")
    else:
        sources.append(core / "Src/modbus_master_data_interface.c")
    if compiler == "arm-none-eabi":
        sources.extend([core / "Src/core_init.c", next((core / "Startup").glob("*.s"))])
        syscalls = EXAMPLES / "STM32G070RB_MODBUS_SLAVE/Core/Src"
        sources.extend([syscalls / "syscalls.c", syscalls / "sysmem.c"])
        flags = [*flags, "--specs=nosys.specs", f"-T{project}/linker.ld"]
    elf = tmp / (project.name + ".elf")
    run(
        compiler + "-gcc",
        *flags,
        "-Os",
        "-ffunction-sections",
        "-fdata-sections",
        "-Wl,--gc-sections",
        f"-I{core}/Inc",
        "-Iexamples/src",
        f"-I{LIB}",
        f"-I{LIB}/common",
        f"-I{internal}",
        *sources,
        driver,
        "-o",
        elf,
    )
    if compiler == "avr":
        missing = check_avr(elf)
    else:
        handlers = {name for name in symbols(driver, compiler) if name.endswith("_IRQHandler")}
        missing = handlers - symbols(elf, compiler)
    if missing:
        raise RuntimeError(f"Unlinked template handlers: {missing}")


def check_drivers(tmp):
    for project in EXAMPLES.glob("STM*MODBUS_MASTER"):
        cmsis = project / "Drivers/CMSIS"
        includes = [f"-I{cmsis}/Include", f"-I{cmsis}/Device", f"-I{LIB}"]
        for role in ("MASTER", "SLAVE"):
            core = EXAMPLES / project.name.replace("MASTER", role) / "Core"
            run(
                "gcc",
                "-O2",
                "-ffunction-sections",
                "-Wl,--gc-sections",
                "-Wno-pointer-to-int-cast",
                "-Wno-int-to-pointer-cast",
                *includes,
                f"-I{core}/Inc",
                f"-I{core}/Src",
                "test/driver/STM32_RTU_test.c",
                "-o",
                tmp / "driver",
            )
            run(tmp / "driver")
        bridge = EXAMPLES / project.name.replace("MASTER", "BRIDGE") / "Core"
        run(
            "gcc",
            "-O2",
            "-Wno-pointer-to-int-cast",
            "-Wno-int-to-pointer-cast",
            *includes,
            f"-I{bridge}/Inc",
            "-Iexamples/src",
            "-Itest/modbus",
            f"-I{LIB}/common",
            f"-I{LIB}/slave_internall",
            f"-I{LIB}/master_internall",
            *LIB.rglob("*.c"),
            "examples/src/main_app_bridge.c",
            bridge / "Src/modbus_master_data_interface.c",
            "test/modbus/mock_master_driver_interface.c",
            "test/modbus/mock_slave_driver_interface.c",
            "test/driver/bridge_test.c",
            "-Wl,--wrap=update_modbus_master_manager",
            "-o",
            tmp / "bridge",
        )
        run(tmp / "bridge")
        cpu = "cortex-m0plus" if "070" in project.name else "cortex-m4"
        folder = "STM32G070R" if "070" in project.name else "STM32G474RE"
        templates = EXAMPLES / "modbus driver templates" / folder
        for config in templates.glob("*.h"):
            role = config.name.split("_")[1]
            (tmp / f"modbus_{role}_driver_config.h").write_text(config.read_text())
            run(
                "arm-none-eabi-gcc",
                "-mthumb",
                f"-mcpu={cpu}",
                "-Wall",
                "-Wextra",
                "-Werror",
                *includes,
                f"-I{tmp}",
                "-c",
                templates / f"modbus_{role}_driver_interface.c",
                "-o",
                tmp / "driver.o",
            )
            link_template(
                tmp,
                EXAMPLES / project.name.replace("MASTER", role.upper()),
                role,
                tmp / "driver.o",
                "arm-none-eabi",
                ["-mthumb", f"-mcpu={cpu}", *includes],
            )
            print(f"Linked {config.name} for {folder}", flush=True)
    for driver in (EXAMPLES / "modbus driver templates/ATmega328P").glob("*.c"):
        run(
            "avr-gcc",
            "-mmcu=atmega328p",
            "-fshort-enums",
            "-fpack-struct",
            "-Os",
            "-Wall",
            "-Wextra",
            "-Werror",
            f"-I{LIB}",
            "-c",
            driver,
            "-o",
            tmp / "driver.o",
        )

        role = driver.name.split("_")[1]
        link_template(
            tmp,
            EXAMPLES / ("ATmega328P_MODBUS_" + role.upper()),
            role,
            tmp / "driver.o",
            "avr",
            [
                "-mmcu=atmega328p",
                "-DF_CPU=16000000UL",
                "-fshort-enums",
                "-fpack-struct",
            ],
        )
        print(f"Linked {driver.name} for ATmega328P", flush=True)


if __name__ == "__main__":
    slave = (EXAMPLES / "src/main_app_slave.c").read_text()
    if not re.search(r"Slave_ID\s*=\s*0x01;", slave):
        raise RuntimeError("Unexpected example slave address")
    with tempfile.TemporaryDirectory() as directory:
        check_drivers(Path(directory))
    for mode in sys.argv[1:] or ["Debug", "Release"]:
        for root in (EXAMPLES, ROOT / "test/hw_test"):
            for project in sorted(root.glob("*MODBUS*")):
                build(project, mode)
