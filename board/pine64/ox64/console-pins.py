#!/usr/bin/env python3
# Apply the Buildroot UART3 console pin selection to each boot stage.
# Usage: console-pins.py {check|linux|uboot|oblfr|rootfs} [directory]
import os
import re
import sys
from pathlib import Path

# UART3 (function 21) pins on the Ox64 40-pin header: GPIO -> header pin.
TX = {12: 4, 16: 32, 20: 12, 24: 17, 28: 22, 32: 10, 40: 7}
RX = {13: 5, 17: 31, 21: 11, 25: 16, 29: 21, 33: 9, 41: 6}
HEADER = {**TX, **RX}


def selection():
    values = []
    for name, default, valid in (
        ("BR2_OX64_CONSOLE_TX", 16, TX),
        ("BR2_OX64_CONSOLE_RX", 17, RX),
    ):
        raw = os.environ.get(name, "") or str(default)
        if not raw.isdigit() or int(raw) not in valid:
            choices = ", ".join(f"{g} (header pin {h})" for g, h in valid.items())
            sys.exit(f"{name}={raw} is not a valid UART3 console pin. Choose a GPIO: {choices}")
        values.append(int(raw))
    return values


def edit(path, fn):
    path = Path(path)
    old = path.read_text()
    new = fn(old)
    if new != old:
        path.write_text(new)


def replace(s, pattern, replacement, what):
    new, n = re.subn(pattern, lambda m: replacement(m) if callable(replacement) else replacement,
                     s, flags=re.M)
    if n != 1:
        sys.exit(f"console-pins: expected one {what}, found {n}")
    return new


def node(s, label, fn):
    pattern = r"(" + re.escape(label) + r":\s*[\w-]+\s*\{)(.*?)(\n\s*\};)"
    m = re.search(pattern, s, re.S)
    if not m:
        sys.exit(f"console-pins: cannot find {label}")
    return s[:m.start(2)] + fn(m.group(2)) + s[m.end(2):]


def set_pins(s, label, pins):
    def change(body):
        m = re.search(r'pins\s*=\s*([^;]*);', body)
        if m and [int(x) for x in re.findall(r'"GPIO(\d+)"', m.group(1))] == pins:
            return body
        return replace(body, r'pins\s*=\s*[^;]*;',
                       "pins = " + ", ".join(f'"GPIO{p}"' for p in pins) + ";",
                       label + " pins")
    return node(s, label, change)


def linux(d, tx, rx):
    def change(s):
        s = set_pins(s, "console_pins", [tx, rx])
        ranges = "<9 2>, <19 1>, <34 6>"
        if (tx, rx) != (16, 17):
            ranges += f", <{tx} 1>, <{rx} 1>"
        return replace(s, r"gpio-reserved-ranges\s*=\s*[^;]*;",
                       f"gpio-reserved-ranges = {ranges};", "gpio-reserved-ranges")
    edit(d / "arch/riscv/boot/dts/bouffalolab/bl808-pine64-ox64.dts", change)


def uboot(d, tx, rx):
    edit(d / "arch/riscv/dts/bl808-d0-ox64.dts",
         lambda s: set_pins(s, "uart3_pins", [tx, rx]))
    # U-Boot's Ethernet probe claims the RMII pins; keep it off the console.
    emac = [p for p in range(24, 34) if p not in (tx, rx)]
    def ethernet(s):
        if len(emac) == 10:
            original = ('pins = "GPIO24", "GPIO25", "GPIO26",\n'
                        '\t\t\t\t       "GPIO27", "GPIO28", "GPIO29",\n'
                        '\t\t\t\t       "GPIO30", "GPIO31", "GPIO32",\n'
                        '\t\t\t\t       "GPIO33";')
            return node(s, "emac_pins",
                        lambda body: replace(body, r'pins\s*=\s*[^;]*;', original, "emac_pins"))
        return set_pins(s, "emac_pins", emac)
    edit(d / "arch/riscv/dts/bl808.dtsi", ethernet)

    def board(s):
        s = replace(s, r"#define OX64_CONSOLE_TX\s+\d+", f"#define OX64_CONSOLE_TX\t\t\t{tx}", "U-Boot TX")
        return replace(s, r"#define OX64_CONSOLE_RX\s+\d+", f"#define OX64_CONSOLE_RX\t\t\t{rx}", "U-Boot RX")
    edit(d / "board/bflb/bl808/board.c", board)


def oblfr(d, tx, rx):
    for name in ("bsp/common/bl808/src/bl808_bsp_d0.c", "apps/d0_lowload/src/main.c"):
        def change(s):
            pattern = r"bflb_gpio_init\(gpio, (?:GPIO_PIN_)?\d+, 21 \| GPIO_ALTERNATE"
            matches = list(re.finditer(pattern, s))
            if len(matches) != 2:
                sys.exit(f"console-pins: expected two console pins in {name}")
            pins = iter((tx, rx))
            return re.sub(pattern, lambda m: f"bflb_gpio_init(gpio, GPIO_PIN_{next(pins)}, 21 | GPIO_ALTERNATE", s)
        edit(d / name, change)
    m0log(d, tx, rx)


def m0log(d, tx, rx):
    keep = os.environ.get("BR2_OX64_KEEP_M0_UART0_LOG", "") == "y"
    def change(s):
        s = s.replace("#define OX64_KEEP_M0_UART0_LOG\n", "")
        if keep:
            s = "#define OX64_KEEP_M0_UART0_LOG\n" + s
        return s
    edit(d / "bsp/common/bl808/src/bl808_bsp_m0.c", change)


def rootfs(d, tx, rx):
    conf = d / "etc/ox64-pins.conf"
    if not conf.exists():
        return

    def change(s):
        out = []
        for line in s.splitlines(True):
            if line.startswith("# Console: "):
                line = line[len("# Console: "):]
            fields = line.split("#", 1)[0].split()
            gpio = None
            if len(fields) == 2:
                p = fields[0]
                if p.isdigit():
                    gpio = int(p)
                elif p.lower().startswith("pin") and p[3:].isdigit():
                    h = int(p[3:])
                    gpio = next((g for g, hp in HEADER.items() if hp == h), None)
            if gpio in (tx, rx):
                line = "# Console: " + line
            out.append(line)
        return "".join(out)
    edit(conf, change)


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in ("check", "linux", "uboot", "oblfr", "rootfs"):
        sys.exit(__doc__ or "usage: console-pins.py {check|linux|uboot|oblfr|rootfs} [directory]")
    tx, rx = selection()
    stage = sys.argv[1]
    if stage != "check":
        {"linux": linux, "uboot": uboot, "oblfr": oblfr, "rootfs": rootfs}[stage](
            Path(sys.argv[2]), tx, rx)


if __name__ == "__main__":
    main()
