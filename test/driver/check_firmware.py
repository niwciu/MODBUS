"""Build example and hardware test firmware, then check the linked interrupt handlers."""

from pathlib import Path
import re
import subprocess
import sys
import tempfile

from check_matrix import check_vectors, check_archive, DEFAULTS, PAIRS, TEMPLATES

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
        if config.parent.name in ("modbus_master", "modbus_slave"):
            board, role = project.name.split("_MODBUS_")
            choice = DEFAULTS[board][role]
            if role == "BRIDGE":
                choice = choice[int(config.parent.name == "modbus_slave")]
            for kind, handler in re.findall(r"^#define MODBUS_(\w+)_IRQHandler\s+(\w+)", config.read_text(), re.M):
                if kind != "DMA" or choice.startswith("DMA"):
                    required.add(handler)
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
    if project.parent == EXAMPLES:
        board, role = project.name.split("_MODBUS_")
        options = dict(re.findall(r"^(MODBUS_\w+):STRING=(.*)$", (out / "CMakeCache.txt").read_text(), re.M))
        expected = {"MODBUS_ROLE": role}
        roles = ("MASTER", "SLAVE") if role == "BRIDGE" else (role,)
        pairs = DEFAULTS[board][role] if role == "BRIDGE" else (DEFAULTS[board][role],)
        for r, pair in zip(roles, pairs):
            expected[f"MODBUS_{r}_TX_MODE"], expected[f"MODBUS_{r}_DE_MODE"] = pair.split("_")
        if options != expected:
            raise RuntimeError(f"Unexpected defaults: {options}, expected {expected}")
    run("cmake", "--build", out)
    (elf,) = out.glob("*.elf")
    missing = check_avr(elf) if project.name.startswith("AT") else check_arm(project, elf)
    if project.parent == EXAMPLES:
        compiler = "avr" if board.startswith("AT") else "arm-none-eabi"
        if compiler != "avr":
            ports = {r: project / "Drivers" / ("modbus_" + r.lower()) for r in roles}
            check_vectors(elf, project, ports, dict(zip(roles, pairs)))
        check_archive(elf, compiler, dict(zip(roles, pairs)), symbols(elf, compiler))
    if missing:
        raise RuntimeError(f"{elf.name} missing strong IRQ handlers: {missing}")


def check_drivers(tmp):
    for project in EXAMPLES.glob("STM*MODBUS_MASTER"):
        cmsis = project / "Drivers/CMSIS"
        includes = [f"-I{cmsis}/Include", f"-I{cmsis}/Device", f"-I{LIB}"]
        for role in ("MASTER", "SLAVE"):
            port = EXAMPLES / project.name.replace("MASTER", role) / "Drivers" / ("modbus_" + role.lower())
            for pair in PAIRS:
                tx, de = pair.lower().split("_")
                run(
                    "gcc", "-O2", "-ffunction-sections", "-Wl,--gc-sections", "-no-pie",
                    "-fsanitize=address,undefined", "-fno-sanitize-recover=all",
                    "-Wno-pointer-to-int-cast", "-Wno-int-to-pointer-cast",
                    *includes, f"-I{port}", f"-I{TEMPLATES / 'STM32'}",
                    f'-DTX_SOURCE="modbus_tx_{tx}.c"', f'-DDE_SOURCE="modbus_de_{de}.c"',
                    f"-DTEST_{tx.upper()}", f"-DTEST_{de.upper()}",
                    "test/driver/STM32_RTU_test.c", "-o", tmp / "driver",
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
