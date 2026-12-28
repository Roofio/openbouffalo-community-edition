#!/usr/bin/env python3
import binascii, json, statistics, subprocess, sys, time

def bench(name, fn):
    t0 = time.perf_counter()
    fn()
    dt = (time.perf_counter() - t0) * 1000.0
    print(f"{name:16s} {dt:8.1f} ms")
    return dt

def python_int():
    acc = 0x12345678
    for i in range(200000):
        acc = ((acc * 1103515245 + 12345) ^ (i << 3)) & 0xFFFFFFFF
    return acc

buf256 = bytes((i * 37 + (i >> 3)) & 0xFF for i in range(262144))
def crc32_16m():
    c = 0
    for _ in range(64):
        c = binascii.crc32(buf256, c)
    assert c != 0

def mem_copy_scan():
    hay = bytearray(buf256 * 4)
    needle = bytes([0xFF, 0xFE, 0xFD, 0xFC])
    for _ in range(40):
        cp = bytes(hay)
        assert cp.find(needle) == -1

data = [{"id": i, "pin": (i % 40) + 1, "name": f"sensor_{i}", "vals": [i, i * 2, i * 3]} for i in range(200)]
def json_rt():
    for _ in range(15):
        s = json.dumps(data)
        assert len(json.loads(s)) == 200

def busybox_gz():
    out = subprocess.check_output("dd if=/dev/zero bs=65536 count=32 2>/dev/null | gzip -1 | sha256sum", shell=True)
    assert len(out.strip()) >= 64

def py_import():
    times = []
    for _ in range(3):
        t0 = time.perf_counter()
        subprocess.check_call([sys.executable, "-c", "import ox64"])
        times.append((time.perf_counter() - t0) * 1000.0)
    med = statistics.median(times)
    print(f"{'py_import':16s} {med:8.1f} ms")
    return med

print("=== Ox64 Benchmark ===")
total = 0.0
for name, fn in [("python_int", python_int), ("crc32_16m", crc32_16m), ("mem_copy_scan", mem_copy_scan), ("json_rt", json_rt), ("busybox_gz", busybox_gz)]:
    total += bench(name, fn)
total += py_import()
print(f"{'TOTAL':16s} {total:8.1f} ms")
