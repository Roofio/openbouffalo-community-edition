import ctypes
import errno
import os
from pathlib import Path
import pty
import sys
import termios
import threading
import time
import unittest
from unittest import mock

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "python"))

from ox64 import ADC, DAC, I2C, PWM, SPI, UART, Pin, buses, _lib
from ox64 import gpio_to_header, header_to_gpio
from ox64._font import FONT
from ox64.ssd1306 import SSD1306


class HardwareTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if "OX64_TEST_ROOT" not in os.environ:
            raise RuntimeError("Run tests/run_tests.py to create the simulated hardware")
        cls.root = Path(os.environ["OX64_TEST_ROOT"])
        cls.lib = _lib.load()
        cls.regs = (ctypes.c_uint32 * 1024).in_dll(cls.lib, "sim_regs")
        cls.adc = cls.root / "sys/bus/iio/devices/iio:device3"
        cls.dac = cls.root / "sys/bus/iio/devices/iio:device7"

    def setUp(self):
        for g in range(46):
            self.regs[0x8C4 // 4 + g] = 11 << 8
        self.adc.joinpath("in_voltage9_raw").write_text("2048\n")

    def func(self, gpio):
        return (self.regs[0x8C4 // 4 + gpio] >> 8) & 0x1F

    def pwm(self, ch, attr):
        return int((self.root / ("sys/class/pwm/pwmchip0/pwm%d/%s" % (ch, attr))).read_text())


class PinTests(HardwareTest):
    def test_mapping(self):
        self.assertEqual(header_to_gpio(12), 20)
        self.assertEqual(gpio_to_header(20), 12)
        self.assertEqual(header_to_gpio(27), 6)
        self.assertEqual(header_to_gpio(26), 7)
        for pin in (0, 3, 28, 36, 41, -1):
            with self.assertRaises(ValueError):
                Pin(pin)
        with self.assertRaises(ValueError):
            Pin(12, gpio=20)
        with self.assertRaises(ValueError):
            Pin()
        with self.assertRaises(TypeError):
            Pin("12")

    def test_output(self):
        with Pin(12, Pin.OUT, value=1) as p:
            self.assertEqual((p.pin, p.gpio), (12, 20))
            self.assertEqual(p.value(), 1)
            p.toggle()
            self.assertEqual(p(), 0)
            p.on()
            self.assertEqual(p.value(), 1)
            p.off()
            self.assertEqual(p.value(), 0)
            with self.assertRaises(ValueError):
                p.value(2)
        p.deinit()
        with self.assertRaises(ValueError):
            p.value()

    def test_raw_gpio_and_reserved(self):
        with Pin.from_gpio(13, Pin.IN, Pin.PULL_UP) as p:
            self.assertEqual(p.pin, 5)
            with self.assertRaises(ValueError):
                p.on()
        with Pin(gpio=13) as p:
            self.assertEqual(p.gpio, 13)
        with self.assertRaises(PermissionError):
            Pin(32, Pin.OUT)

    def test_wait(self):
        with Pin(5, Pin.IN, Pin.PULL_UP) as p:
            self.assertEqual(p.wait(Pin.IRQ_RISING, 0), 0)
            result = []
            t = threading.Thread(target=lambda: result.append(p.wait(Pin.IRQ_FALLING, 1000)))
            t.start()
            deadline = time.monotonic() + 1
            while time.monotonic() < deadline and t.is_alive():
                time.sleep(0.01)
                if self.lib.sim_edge(13, 0) == 0:
                    break
            t.join(2)
            self.assertEqual(result, [Pin.IRQ_FALLING])

    def test_interrupt_cleanup(self):
        event = threading.Event()
        calls = []

        def handler(pin):
            calls.append((pin.pin, pin.value()))
            event.set()

        p = Pin(5, Pin.IN, Pin.PULL_UP)
        p.irq(handler, Pin.IRQ_RISING)
        self.assertEqual(self.lib.sim_edge(13, 1), 0)
        self.assertTrue(event.wait(1))
        self.assertEqual(calls, [(5, 1)])
        with self.assertRaises(OSError):
            p.wait(Pin.IRQ_RISING, 0)
        p.irq(None)
        self.assertEqual(self.lib.sim_edge(13, 0), 0)
        time.sleep(0.02)
        self.assertEqual(calls, [(5, 1)])
        p.irq(lambda pin: pin.irq(None), Pin.IRQ_BOTH)
        self.assertEqual(self.lib.sim_edge(13, 1), 0)
        deadline = time.monotonic() + 1
        while p._irq is not None and time.monotonic() < deadline:
            time.sleep(0.01)
        self.assertIsNone(p._irq)
        p.deinit()

    def test_interrupt_detach_releases_immediately(self):
        seen = threading.Event()

        def handler(pin):
            seen.set()

        for _ in range(10):
            seen.clear()
            p = Pin(5, Pin.IN, Pin.PULL_UP)
            out = Pin(4, Pin.OUT, value=0)
            p.irq(handler, Pin.IRQ_BOTH)
            out.value(1)
            self.assertEqual(self.lib.sim_edge(13, 1), 0)
            self.assertTrue(seen.wait(1))
            p.irq(None)
            # Immediate reuse must not raise EBUSY.
            again = Pin(5, Pin.IN)
            again.deinit()
            p.close()
            out.close()
            master, slave = pty.openpty()
            try:
                with UART(2, tx=4, rx=5, baudrate=115200, timeout=0.2,
                          device=os.ttyname(slave)):
                    pass
            finally:
                os.close(master)
                os.close(slave)
            Pin(4, Pin.IN).deinit()
            Pin(5, Pin.IN).deinit()


class AnalogTests(HardwareTest):
    def test_pwm(self):
        with PWM(12, freq=1000, duty=25) as p:
            self.assertEqual(p.channel, 0)
            self.assertEqual(self.pwm(0, "duty_cycle"), 250000)
            p.duty_u16(65535)
            self.assertEqual(p.duty(), 100)
            self.assertEqual(p.duty_u16(), 65535)
            p.freq(2000)
            self.assertEqual(p.freq(), 2000)
            self.assertEqual(self.pwm(0, "period"), 500000)
            with self.assertRaises(ValueError):
                p.duty(101)
            with self.assertRaises(ValueError):
                p.duty_u16(65536)
        self.assertEqual(self.func(20), 11)
        with PWM.from_gpio(20, bank=1, duty=50) as p:
            self.assertEqual(p.channel, 4)
            self.assertEqual(self.func(20), 17)

    def test_adc(self):
        a = ADC(34)
        self.assertEqual(a.channel, 9)
        self.assertEqual(a.read_raw(), 2048)
        self.assertEqual(a.read_mv(), 1600)
        self.assertEqual(a.read_volts(), 1.6)
        self.adc.joinpath("in_voltage9_raw").write_text("4095\n")
        self.assertEqual(a.read_u16(), 65535)
        self.adc.joinpath("in_voltage9_raw").write_text("0\n")
        self.assertEqual(a.read_u16(), 0)
        self.assertEqual(ADC.from_gpio(11).channel, 3)
        with self.assertRaises(OSError):
            ADC(12)

    def test_dac(self):
        with DAC() as d:
            d.write_raw(100)
            self.assertEqual(int((self.dac / "out_voltage0_raw").read_text()), 100)
            d.write_mv(1000)
            self.assertEqual(int((self.dac / "out_voltage0_raw").read_text()), 512)
            d.write_volts(1.8)
            self.assertEqual(int((self.dac / "out_voltage0_raw").read_text()), 1023)
            with self.assertRaises(ValueError):
                d.write_raw(1024)
            with self.assertRaises(ValueError):
                d.write_mv(199)
            d.off()
            self.assertEqual(int((self.dac / "out_voltage0_powerdown").read_text()), 1)
            d.write_raw(0)
        self.assertEqual(int((self.dac / "out_voltage0_powerdown").read_text()), 1)
        with self.assertRaises(ValueError):
            DAC(34)
        with DAC.from_gpio(11):
            pass


class FakeIO:
    """Record Linux I2C and SPI ioctls without opening real devices."""
    def __init__(self):
        self.calls = []
        self.slave = None
        self.present = {0x3C, 0x68}
        self.spi_config = []

    def __call__(self, fd, request, arg):
        if request == buses.I2C_SLAVE:
            if arg == 0x50:
                raise OSError(errno.EBUSY, "busy")
            self.slave = arg
            return 0
        if request == buses.I2C_SMBUS:
            self.calls.append(("scan", self.slave, arg.read_write, arg.size))
            if self.slave not in self.present:
                raise OSError(errno.ENXIO, "no device")
            arg.data.contents.byte = 0x47
            return 0
        if request == buses.I2C_RDWR:
            transaction = []
            for i in range(arg.nmsgs):
                m = arg.msgs[i]
                if m.flags & buses.I2C_M_RD:
                    data = bytes((j + len(self.calls)) & 0xFF for j in range(m.len))
                    ctypes.memmove(m.buf, data, m.len)
                    transaction.append(("read", m.len))
                else:
                    transaction.append(("write", ctypes.string_at(m.buf, m.len)))
            self.calls.append(("i2c", transaction))
            return arg.nmsgs
        if request in (buses._iow("k", 1, 1), buses._iow("k", 3, 1),
                       buses._iow("k", 4, 4)):
            self.spi_config.append((request, arg.value))
            return 0
        if request == buses._iow("k", 0, 32):
            data = ctypes.string_at(arg.tx_buf, arg.len)
            ctypes.memmove(arg.rx_buf, data, arg.len)
            self.calls.append(("spi", data, arg.speed_hz, arg.bits_per_word))
            return arg.len
        raise AssertionError("unexpected ioctl %#x" % request)


class BusTests(HardwareTest):
    def setUp(self):
        super().setUp()
        self.io = FakeIO()
        self.opened = []
        real_open = os.open

        def fake_open(path, flags, *args):
            self.opened.append(path)
            return real_open("/dev/null", os.O_RDWR)

        self.patches = [mock.patch.object(buses, "_ioctl", self.io),
                        mock.patch.object(buses.os, "open", fake_open)]
        for p in self.patches:
            p.start()
            self.addCleanup(p.stop)

    def test_i2c_routing_and_scan(self):
        for bus, func in enumerate((5, 6, 19, 20)):
            with I2C(bus, scl=27, sda=26):
                self.assertEqual((self.func(6), self.func(7)), (func, func))
            self.assertEqual(self.opened[-1], "/dev/i2c-%d" % bus)
        with I2C.from_gpio(2, scl=6, sda=7) as i2c:
            self.assertEqual(i2c.scan(), [0x3C, 0x68])
        scans = [c for c in self.io.calls if c[0] == "scan"]
        self.assertEqual(len(scans), 0x78 - 0x03 - 1)
        self.assertTrue(all(c[2:] == (1, 1) for c in scans))
        with self.assertRaises(ValueError):
            I2C(2, scl=26, sda=27)
        with self.assertRaises(ValueError):
            I2C(2, scl=27)
        with self.assertRaises(ValueError):
            i2c.scan()

    def test_i2c_chunking(self):
        with I2C() as i2c:
            self.assertEqual(i2c.writeto(0x3C, bytes(range(256)) * 2 + b"x"), 513)
            writes = [c[1][0][1] for c in self.io.calls]
            self.assertEqual([len(w) for w in writes], [256, 256, 1])

            self.io.calls.clear()
            self.assertEqual(len(i2c.readfrom(0x3C, 300)), 300)
            self.assertEqual([c[1] for c in self.io.calls],
                             [[("read", 256)], [("read", 44)]])

            self.io.calls.clear()
            i2c.writeto_mem(0x4F, 0, b"a" * 256)
            writes = [c[1][0][1] for c in self.io.calls]
            self.assertEqual([len(w) for w in writes], [256, 2])
            self.assertEqual(writes[0][0], 0)
            self.assertEqual(writes[1][0], 255)

            self.io.calls.clear()
            data = i2c.readfrom_mem(0x3C, 0x1234, 260, addrsize=16)
            self.assertEqual(len(data), 260)
            self.assertEqual(self.io.calls, [
                ("i2c", [("write", b"\x12\x34"), ("read", 256)]),
                ("i2c", [("write", b"\x13\x34"), ("read", 4)]),
            ])

            self.io.calls.clear()
            with self.assertRaises(ValueError):
                i2c.readfrom_mem(0x3C, 255, 2)
            with self.assertRaises(ValueError):
                i2c.writeto_mem(0x3C, 0, b"x", addrsize=40)
            self.assertEqual(self.io.calls, [])
            self.assertEqual(i2c.writeto(0x3C, b""), 0)
            self.assertEqual(i2c.readfrom(0x3C, 0), b"")

    def test_spi(self):
        with SPI(1, cs=22, mosi=21, miso=25, sclk=24,
                 speed_hz=2_000_000, mode=3) as spi:
            self.assertEqual(self.opened[-1], "/dev/spidev1.0")
            self.assertEqual([self.func(g) for g in (28, 29, 30, 31)], [18] * 4)
            self.assertEqual(spi.transfer(b"hello"), b"hello")
            self.assertEqual(spi.write(b"ab"), 2)
            self.assertEqual(spi.read(3), b"\x00" * 3)
            self.assertEqual(len(spi.transfer(b"z" * 5000)), 5000)
        self.assertIn((buses._iow("k", 1, 1), 3), self.io.spi_config)
        self.assertEqual(buses._iow("k", 0, 32), 0x40206B00)
        with SPI.from_gpio(0, cs=24, bits_per_word=16) as spi:
            self.assertEqual(self.func(24), 1)
            with self.assertRaises(ValueError):
                spi.transfer(b"x")
        with self.assertRaises(ValueError):
            SPI(1, mosi=25)
        with self.assertRaises(ValueError):
            SPI(1, mode=4)

    def test_oled(self):
        with I2C() as i2c:
            oled = SSD1306(i2c)
            oled.pixel(0, 0, 1)
            oled.pixel(127, 63, 1)
            oled.pixel(128, 0, 1)
            oled.pixel(-1, 0, 1)
            self.assertEqual(oled.buffer[0], 1)
            self.assertEqual(oled.buffer[1023], 128)
            oled.pixel(0, 0, 0)
            self.assertEqual(oled.buffer[0], 0)
            oled.fill(0)
            oled.text("A", 0, 0, scale=2)
            # Top row of A is .###.; scaled to two rows and two columns.
            self.assertEqual([b & 3 for b in oled.buffer[:10]],
                             [0, 0, 3, 3, 3, 3, 3, 3, 0, 0])
            self.io.calls.clear()
            oled.show()
            writes = [c[1][0][1] for c in self.io.calls]
            self.assertTrue(all(0 < len(w) <= 256 for w in writes))
            data = b"".join(w[1:] for w in writes if w[0] == 0x40)
            self.assertEqual(data, bytes(oled.buffer))
            oled.clear()
            self.assertEqual(oled.buffer, bytearray(1024))
            oled.poweroff()
            self.assertEqual(self.io.calls[-1][1], [("write", b"\x00\xae")])
            oled.poweron()
            self.assertEqual(self.io.calls[-1][1], [("write", b"\x00\xaf")])

    def test_font(self):
        self.assertEqual(set(FONT), {chr(i) for i in range(32, 127)})
        for rows in FONT.values():
            self.assertEqual(len(rows), 7)
            self.assertTrue(all(0 <= r < 32 for r in rows))


class UARTTests(HardwareTest):
    def setUp(self):
        super().setUp()
        self.master, self.slave = pty.openpty()
        self.path = os.ttyname(self.slave)
        self.addCleanup(os.close, self.master)
        self.addCleanup(os.close, self.slave)

    def test_mapping_and_console(self):
        real_open = os.open
        opened = []

        def fake_open(path, flags, *args):
            opened.append(path)
            return real_open(self.path, flags)

        with mock.patch.object(buses.os, "open", fake_open):
            for uart_id in (0, 1, 2):
                with UART(uart_id):
                    pass
            with self.assertRaises(ValueError):
                UART(3)
            with UART(3, baudrate=2000000, device="/dev/ttyS0"):
                pass
        self.assertEqual(opened, ["/dev/ttyS3", "/dev/ttyS2",
                                  "/dev/ttyS1", "/dev/ttyS0"])

    def test_transfer_and_routing(self):
        original = termios.tcgetattr(self.slave)
        with UART(2, tx=4, rx=5, baudrate=115200, timeout=0.05,
                  device=self.path) as uart:
            self.assertEqual((self.func(12), self.func(13)), (7, 7))
            self.assertEqual(uart.write(b"hello"), 5)
            self.assertEqual(os.read(self.master, 5), b"hello")
            os.write(self.master, b"line\nrest")
            self.assertEqual(uart.readline(), b"line\n")
            self.assertEqual(uart.read(4), b"rest")
            self.assertEqual(uart.read(3), b"")
            os.write(self.master, b"ab")
            self.assertEqual(uart.read(5, timeout=0.05), b"ab")
        self.assertEqual(termios.tcgetattr(self.slave), original)
        with self.assertRaises(ValueError):
            uart.read()

    def test_flow_control_and_invalid_baud(self):
        with UART.from_gpio(1, tx=24, rx=25, rts=26, cts=27,
                            device=self.path):
            self.assertTrue(termios.tcgetattr(self.slave)[2] & termios.CRTSCTS)
        with self.assertRaises(ValueError):
            UART(2, baudrate=12345, device=self.path)
        with self.assertRaises(ValueError):
            UART(2, tx=4, rx=4, device=self.path)

    def test_write_timeout(self):
        with UART(2, timeout=0, device=self.path) as uart:
            with mock.patch.object(buses.os, "write", side_effect=BlockingIOError):
                with self.assertRaises(TimeoutError):
                    uart.write(b"x")


if __name__ == "__main__":
    unittest.main()
