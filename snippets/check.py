"""Run at the repository root after editing headers or the integration guide."""
from pathlib import Path
import re
import subprocess
from tempfile import TemporaryDirectory

for name in ("master", "slave", "write", "driver"):
    subprocess.run(["gcc", "-std=c11", "-Wall", "-Werror", "-Ilib/modbus", "-x", "c",
                    "-fsyntax-only", f"snippets/{name}.inc"], check=True)

subprocess.run(["python3", "snippets/pc_rtu.py", "--dry-run"], check=True)
with TemporaryDirectory() as out:
    exe = str(Path(out) / "master_example_test")
    subprocess.run(["gcc", "-std=c11", "-Wall", "-Werror", "-Ilib/modbus",
                    "snippets/master_example_test.c", "-o", exe], check=True)
    subprocess.run([exe], check=True)

for translated in Path("docs").glob("*.pl.md"):
    original = translated.with_name(translated.name.replace(".pl.md", ".md"))
    def examples(page):
        return re.findall(r'@@.*?@@|--8<-- ".*?"', page.read_text())
    if examples(original) != examples(translated):
        raise SystemExit(f"Synchronize code samples for {translated}")

targets = Path("docs/targets.md").read_text()
projects = list(Path("examples").glob("*_MODBUS_*"))
for project in projects:
    row = next(line for line in targets.splitlines() if line.startswith(f"| {project.name} |"))
    call = row.split("`")[1]
    if call not in (project / "Core/Src/main.c").read_text():
        raise SystemExit(f"Review entry point for {project.name}")
    configs = list((project / "Drivers").glob("modbus_*/modbus_driver_config.h"))
    if len(configs) != (2 if project.name.endswith("_BRIDGE") else 1):
        raise SystemExit(f"Check port directories for {project.name}")
    for config in configs:
        for port in re.findall(r"#define MODBUS_USART +\((USART\d)\)", config.read_text()):
            if port not in row:
                raise SystemExit(f"Review UART for {project.name}")

if "--integration" in __import__("sys").argv:
    header = Path("lib/modbus/modbus_config.h").read_text()
    if not re.search(r"#define\s+MODBUS_MASTER_RESP_TIME_OUT_MS\s+1000\b", header):
        raise SystemExit("Expected documented timeout 1000 ms. Review code and documentation together.")
    if "modbus_RTU_store_byte" not in Path("lib/modbus/modbus_driver_interface.h").read_text():
        raise SystemExit("Missing RX helper")
    for project in projects:
        if project.name.endswith(("MASTER", "BRIDGE")):
            main = (project / "Core/Inc/main.h").read_text()
            if not re.search(r"#define\s+(SLAVE_ADDRES_EXAMPLE_NODE|DOWNSTREAM_SLAVE_ID)\s+(0x0*1|1)\b", main):
                raise SystemExit(f"Check the documented address in {project}")
