from pathlib import Path
from itertools import product
from functools import lru_cache
import subprocess
import re
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
EXAMPLES = ROOT / "examples"
TEMPLATES = EXAMPLES / "modbus driver templates"
PAIRS = ("IRQ_SW", "IRQ_HW", "DMA_SW", "DMA_HW")
DEFAULTS = {
    "STM32G070RB": {"MASTER": "DMA_HW", "SLAVE": "IRQ_HW", "BRIDGE": ("DMA_HW", "IRQ_HW")},
    "STM32G474RE": {"MASTER": "DMA_HW", "SLAVE": "IRQ_HW", "BRIDGE": ("DMA_HW", "DMA_HW")},
    "ATmega328P": {"MASTER": "IRQ_SW", "SLAVE": "IRQ_SW"},
}


def command(*args):
    result = subprocess.run(args, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if result.returncode:
        raise RuntimeError(f"{args}\n{result.stdout[-4000:]}")
    return result.stdout


@lru_cache(maxsize=None)
def check_port(port):
    config = (port / "modbus_driver_config.h").read_text()
    manifest = (port / "driver.cmake").read_text()
    macros = dict(re.findall(r"^#define MODBUS_(\w+)\s+\(?([\w]+)", config, re.M))
    usart = macros["USART"]
    # DMAMUX TX requests from ST LL DMAMUX definitions, G0 and G4.
    requests = {"USART1": 51, "USART2": 53, "USART3": 55, "USART4": 57} if "stm32g070xx.h" in config else {
        "USART1": 25, "USART2": 27, "USART3": 29, "UART4": 31, "UART5": 33,
    }
    channel = int(macros["DMA_CHANNEL"][-1])
    if int(macros["USART_TX_RESOURCE"]) != requests[usart] or macros["DMAMUX_CHANNEL"] != f"DMAMUX1_Channel{channel - 1}":
        raise RuntimeError(f"Wrong DMAMUX request or channel in {port}")

    def pin(signal):
        letter = macros[f"USART_{signal}_PORT"][-1]
        number = macros[f"USART_{signal}_MODE_Msk"].split("MODE")[-1]
        return f"P{letter}{number}"

    resources = {
        "": [usart, macros["USART_IRQHandler"], macros["TIMER"], macros["TIMER_IRQHandler"], pin("TX"), pin("RX")],
        "_DMA": [macros[k] for k in ("DMA_CHANNEL", "DMAMUX_CHANNEL", "DMA_IRQHandler")],
        "_HW": [pin("HW_DE")],
        "_SW": [pin("DE")],
    }
    for key, items in resources.items():
        if f"set(DRIVER_RESOURCES{key} {' '.join(items)})" not in manifest:
            raise RuntimeError(f"Manifest and hardware header disagree in {port}: {items}")
    return {key: macros[key + "_IRQHandler"] for key in ("USART", "TIMER", "DMA")}


def check_archive(elf, compiler, pairs, symbols):
    out = elf.parent
    members = command(compiler + "-ar", "t", out / "modbus/modbus_lib.a").splitlines()
    linker_map = elf.with_suffix(".map").read_text()
    graph = command("ninja", "-C", out, "-t", "commands", elf.name)
    link = graph.splitlines()[-1]
    if link.count("modbus/modbus_lib.a") != 1 or "whole-archive" in link or "--gc-sections" not in link:
        raise RuntimeError(link)
    expected = ["modbus_driver_interface.c.obj"] * len(pairs)
    if compiler == "avr":
        flags = ("-mmcu=atmega328p", "-DF_CPU=16000000UL", "-fshort-enums")
    else:
        flags = ("-mcpu=cortex-m0plus", "-DSTM32G070xx") if "070" in elf.name else ("-mcpu=cortex-m4", "-DSTM32G474xx")
        for pair in pairs.values():
            tx, de = pair.lower().split("_")
            expected.extend([f"modbus_tx_{tx}.c.obj", f"modbus_de_{de}.c.obj"])
    for role, pair in pairs.items():
        if f"{role.lower()}_baud_rate_is_correct" not in symbols:
            raise RuntimeError(f"Missing port baud check in {elf}")
        if compiler != "avr" and f"{role.lower()}_subscribe_before_init" not in symbols:
            raise RuntimeError(f"Missing STM32 callback ordering hook in {elf}")
        if pair.startswith("DMA") and f"{role.lower()}_modbus_tx_failed" not in symbols:
            raise RuntimeError(f"Missing DMA error check in {elf}")
    for role in ("MASTER", "SLAVE"):
        member = f"modbus_{role.lower()}.c.obj"
        if members.count(member) != int(role in pairs):
            raise RuntimeError(f"Unexpected {member} count in {members}")
        if role in pairs:
            expected.append(member)
    for member in set(expected):
        if members.count(member) != expected.count(member) or f"modbus_lib.a({member})" not in linker_map:
            raise RuntimeError(f"Incorrect archive or map for {member}")
    if "MASTER" in pairs and "modbus_master_coil_read" not in symbols:
        raise RuntimeError("Missing strong application callback")
    for line in graph.splitlines():
        if " -c " not in line:
            continue
        if "modbus/CMakeFiles/modbus_lib" in line:
            if not all(flag in line for flag in flags):
                raise RuntimeError(f"Missing device flags: {line}")
        elif "/lib/modbus/" in line or any(f"/{member} " in line for member in members):
            raise RuntimeError(f"Library source compiled into firmware: {line}")
    return graph


def check_vectors(elf, project, ports, pairs):
    # A strong symbol alone does not prove that the startup vector points to it.
    cmsis = project / "Drivers/CMSIS/Device"
    device = "stm32g474xx.h" if "474" in project.name else "stm32g070xx.h"
    numbers = dict(re.findall(r"^\s*(\w+_IRQn)\s*=\s*(\d+)", (cmsis / device).read_text(), re.M))
    table = command("arm-none-eabi-nm", elf)
    addresses = {name: int(value, 16) | 1 for value, name in re.findall(r"^(\w+) T (\w+)$", table, re.M)}
    binary = elf.with_suffix(".vectors")
    command("arm-none-eabi-objcopy", "-O", "binary", "-j", ".isr_vector", elf, binary)
    data = binary.read_bytes()
    expected = {}
    if "MASTER" in ports:
        expected[15] = "SysTick_Handler"
    for role, port in ports.items():
        config = (port / "modbus_driver_config.h").read_text()
        macros = dict(re.findall(r"^#define MODBUS_(\w+)\s+\(?(\w+)", config, re.M))
        for kind in ("USART", "TIMER", "DMA"):
            if kind == "DMA" and not pairs[role].startswith("DMA"):
                continue
            slot = 16 + int(numbers[macros[kind + "_IRQN"]])
            if slot in expected:
                raise RuntimeError(f"Duplicate vector {slot}")
            expected[slot] = macros[kind + "_IRQHandler"]
    for slot, handler in expected.items():
        actual = int.from_bytes(data[4 * slot:4 * slot + 4], "little")
        if actual != addresses.get(handler):
            raise RuntimeError(f"{elf}: vector {slot} contains {actual:#x}, expected {handler}")


def check_image(out, ports, pairs, avr):
    elf, = out.glob("*.elf")
    compiler = "avr" if avr else "arm-none-eabi"
    table = command(compiler + "-nm", elf)
    symbols = set(re.findall(r"^\w+ T (\w+)$", table, re.M))
    for role in ("MASTER", "SLAVE"):
        getter = f"get_{role.lower()}_RTU_driver_interface"
        if (getter in symbols) != (role in ports):
            raise RuntimeError(f"Unexpected role selection for {getter}")
        if role not in ports:
            if f"/{role.lower()}_internall/" in (out / "build.ninja").read_text():
                raise RuntimeError(f"Inactive {role} built")
    if not avr:
        check_vectors(elf, EXAMPLES / elf.stem, ports, pairs)
        for role, port in ports.items():
            tx, de = pairs[role].split("_")
            handlers = check_port(port)
            for name, handler in handlers.items():
                if (handler in symbols) != (name != "DMA" or tx == "DMA"):
                    raise RuntimeError(f"Unexpected vector {role} {handler}")
            expected = {"modbus_driver_interface.c.obj", f"modbus_tx_{tx.lower()}.c.obj", f"modbus_de_{de.lower()}.c.obj"}
            # Ninja keeps old objects. Inspect only commands in the current graph.
            graph = command("ninja", "-C", out, "-t", "commands", f"modbus_lib_{role}")
            selected = set(re.findall(r"/(modbus_\w+\.c\.obj)\b", graph))
            if selected != expected:
                raise RuntimeError(f"{role} {selected} != {expected}")
    text, data, bss = map(int, command(compiler + "-size", elf).splitlines()[1].split()[:3])
    # Exclude stale stack reports left by Ninja after switching TX, DE or port.
    graph = check_archive(elf, compiler, pairs, symbols)
    reports = [p for p in out.rglob("*.su") if p.relative_to(out).with_suffix(".obj").as_posix() in graph]
    frames = [int(line.split("\t")[1]) for p in reports for line in p.read_text().splitlines() if "\t" in line]
    if not frames:
        raise RuntimeError(f"No stack reports for {elf}")
    if avr and (text + data > 32768 or data + bss + max(320, max(frames)) > 2048):
        raise RuntimeError(f"AVR memory budget exceeded for {elf}")
    return text + data, data + bss, max(frames)


def matrix(mode):
    count = 0
    for board, defaults in DEFAULTS.items():
        avr = board.startswith("AT")
        for role in defaults:
            project = EXAMPLES / f"{board}_MODBUS_{role}"
            roles = ("MASTER", "SLAVE") if role == "BRIDGE" else (role,)
            ports = {r: project / "Drivers" / ("modbus_" + r.lower()) for r in roles}
            cases = [ports]
            if role != "BRIDGE":
                family = TEMPLATES / board.removesuffix("B")
                cases.extend({role: p.parent} for p in sorted(family.glob(f"{role.lower()}*/driver.cmake")))
                if len(cases) != (2 if avr else 5 if "070" in board else 6):
                    raise RuntimeError(f"Missing port for {board} {role}")
            with tempfile.TemporaryDirectory() as out:
                out = Path(out)
                for case in cases:
                    for selection in product(PAIRS[:1] if avr else PAIRS, repeat=len(roles)):
                        pairs = dict(zip(roles, selection))
                        args = ["cmake", "-S", project, "-B", out, "-G", "Ninja", f"-DCMAKE_BUILD_TYPE={mode}"]
                        for r, port in case.items():
                            tx, de = pairs[r].split("_")
                            args.extend([f"-DMODBUS_{r}_DRIVER_DIR={port}", f"-DMODBUS_{r}_TX_MODE={tx}", f"-DMODBUS_{r}_DE_MODE={de}"])
                        command(*args)
                        command("cmake", "--build", out, "--parallel", "4")
                        flash, ram, frame = check_image(out, case, pairs, avr)
                        count += 1
                        print(mode, board, role, [p.name for p in case.values()], selection, f"flash={flash} RAM={ram} largest_frame={frame}", flush=True)
    if count != 124:
        raise RuntimeError(f"Unexpected configuration count: {count}")
    print(f"{mode}: {count} configurations passed")


if __name__ == "__main__":
    for mode in sys.argv[1:] or ["Debug", "Release"]:
        matrix(mode)
