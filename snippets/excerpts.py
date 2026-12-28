"""Resolve examples and declarations from the exact checkout used for MkDocs."""
from pathlib import Path
import re
from textwrap import dedent


def block(source, start, stop):
    lines = Path(source).read_text().splitlines()
    first = next(i for i, line in enumerate(lines) if start in line)
    last = next(i for i in range(first + 1, len(lines)) if lines[i].strip() == stop)
    return dedent("\n".join(lines[first:last + 1]))


def on_page_markdown(markdown, **kwargs):
    if "@@inventory@@" in markdown:
        sources = sorted(Path("lib/modbus").glob("*.h")) + sorted(Path("examples").glob("*MODBUS*/Core/Inc/main.h"))
        import subprocess
        commit = subprocess.check_output(["git", "rev-parse", "--short", "HEAD"], text=True).strip()
        paths = "\n".join(f"- `{source.as_posix()}`" for source in sources)
        markdown = markdown.replace("@@inventory@@", f"Checkout HEAD: `{commit}` (local edits may exist).\n\n" + paths)
    if "@@subscriptions@@" in markdown:
        calls = [s.strip() for s in Path("lib/modbus/modbus_slave.c").read_text().splitlines()
                 if "slave_RTU_driver->subscribe_" in s and s.strip().endswith(");")]
        if len(calls) != 4:
            raise ValueError("Check the four slave driver subscriptions")
        markdown = markdown.replace("@@subscriptions@@", "\n".join(calls))
    if "@@table@@" in markdown:
        driver = "examples/STM32G474RE_MODBUS_SLAVE/Core/Src/modbus_driver_interface.c"
        table = block(driver, "static const modbus_RTU_driver_struct_t slave_RTU_driver_interface", "};")
        getter = block(driver, "*get_slave_RTU_driver_interface(void)", "}")
        markdown = markdown.replace("@@table@@", table + "\n\n" + getter)
    if "@@register@@" in markdown:
        markdown = markdown.replace("@@register@@", block("examples/src/main_app_slave.c", "for (", "}"))
    if "@@callbacks@@" in markdown:
        response = "examples/STM32G474RE_MODBUS_BRIDGE/Core/Src/modbus_master_data_interface.c"
        callbacks = [block(response, "void modbus_master_" + role + "_read(", "}") for role in ("coil", "hreg")]
        markdown = markdown.replace("@@callbacks@@", "\n\n".join(callbacks))
    return markdown
