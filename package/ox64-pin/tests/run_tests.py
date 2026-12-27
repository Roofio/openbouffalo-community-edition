#!/usr/bin/env python3
"""Build and run the ox64-pin host tests with simulated hardware."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
SRC = HERE.parent / "src"


def create_sysfs(root):
    root = Path(root)

    def write(path, value):
        p = root / path
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(str(value) + "\n")

    adc = "sys/bus/iio/devices/iio:device3/"
    dac = "sys/bus/iio/devices/iio:device7/"
    write("sys/bus/iio/devices/iio:device0/name", "other-device")
    write(adc + "name", "bl808-gpadc")
    write(adc + "in_voltage_scale", "0.78125")
    for ch in (1, 3, 5, 6, 7, 9):
        write(adc + "in_voltage%d_raw" % ch, 2048)
    write(dac + "name", "bl808-gpdac")
    write(dac + "out_voltage0_raw", 0)
    write(dac + "out_voltage0_powerdown", 1)
    write(dac + "out_voltage0_scale", "1.564027")
    write(dac + "out_voltage0_offset", "127.875")
    (root / "sys/class/pwm/pwmchip0").mkdir(parents=True)


WRAPS = ["-Wl,--wrap=" + name for name in
         ("open", "close", "ioctl", "mmap", "munmap", "fopen", "fclose", "poll")]


def build(root):
    root = Path(root)
    cc = os.environ.get("CC", "cc")
    flags = ["-O1", "-g", "-Wall", "-Wextra", "-Werror",
             '-DOX64_SYSFS_ROOT="%s"' % root,
             '-DCONSOLE_PINS_DT="%s"' % (root / "console-pins"),
             "-I", str(SRC), "-I", str(HERE)]
    sources = [str(SRC / "ox64_pin.c"), str(SRC / "ox64_ssd1306.c"), str(HERE / "mock.c")]
    for name in ("test_pins", "test_peripherals", "test_ssd1306"):
        subprocess.run([cc, *flags, "-o", str(root / name),
                        str(HERE / (name + ".c")), *sources,
                        *WRAPS, "-pthread"], check=True)
    subprocess.run([cc, *flags, "-fPIC", "-shared",
                    "-o", str(root / "libox64pin.so"), *sources,
                    *WRAPS, "-pthread"], check=True)


def main():
    with tempfile.TemporaryDirectory(prefix="ox64-pin-test-") as tmp:
        root = Path(tmp)
        create_sysfs(root)
        build(root)
        status = 0
        for name in ("test_pins", "test_peripherals", "test_ssd1306"):
            print("== " + name, flush=True)
            result = subprocess.run([str(root / name)])
            status |= result.returncode
        if "--c-only" not in sys.argv:
            print("== Python tests", flush=True)
            env = dict(os.environ)
            env["OX64_TEST_ROOT"] = str(root)
            env["OX64_PIN_LIB"] = str(root / "libox64pin.so")
            result = subprocess.run(
                [sys.executable, "-m", "unittest", "discover",
                 "-s", str(HERE), "-p", "test_*.py", "-v"], env=env)
            status |= result.returncode
        return 1 if status else 0


if __name__ == "__main__":
    sys.exit(main())
