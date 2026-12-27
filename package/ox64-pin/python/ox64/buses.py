import ctypes
import errno
import fcntl
import os
import select
import termios
import threading
import time

from . import _lib
from ._lib import Context, call, data_bytes, integer, resolve

I2C_SLAVE = 0x0703
I2C_RDWR = 0x0707
I2C_SMBUS = 0x0720
I2C_M_RD = 0x0001
I2C_SMBUS_READ = 1
I2C_SMBUS_BYTE = 1

_libc = ctypes.CDLL(None, use_errno=True)
_libc.ioctl.restype = ctypes.c_int


def _ioctl(fd, request, arg):
    if isinstance(arg, int):
        return fcntl.ioctl(fd, request, arg)
    result = _libc.ioctl(ctypes.c_int(fd), ctypes.c_ulong(request),
                         ctypes.byref(arg))
    if result < 0:
        err = ctypes.get_errno()
        raise OSError(err, os.strerror(err))
    return result


def _iow(kind, nr, size):
    return (1 << 30) | (size << 16) | (ord(kind) << 8) | nr


class _I2CMsg(ctypes.Structure):
    _fields_ = [("addr", ctypes.c_uint16), ("flags", ctypes.c_uint16),
                ("len", ctypes.c_uint16),
                ("buf", ctypes.POINTER(ctypes.c_uint8))]


class _I2CRdwr(ctypes.Structure):
    _fields_ = [("msgs", ctypes.POINTER(_I2CMsg)),
                ("nmsgs", ctypes.c_uint32)]


class _SMBusData(ctypes.Union):
    _fields_ = [("byte", ctypes.c_uint8), ("word", ctypes.c_uint16),
                ("block", ctypes.c_uint8 * 34)]


class _SMBus(ctypes.Structure):
    _fields_ = [("read_write", ctypes.c_uint8), ("command", ctypes.c_uint8),
                ("size", ctypes.c_uint32),
                ("data", ctypes.POINTER(_SMBusData))]


class _SPITransfer(ctypes.Structure):
    _fields_ = [("tx_buf", ctypes.c_uint64), ("rx_buf", ctypes.c_uint64),
                ("len", ctypes.c_uint32), ("speed_hz", ctypes.c_uint32),
                ("delay_usecs", ctypes.c_uint16),
                ("bits_per_word", ctypes.c_uint8),
                ("cs_change", ctypes.c_uint8),
                ("tx_nbits", ctypes.c_uint8), ("rx_nbits", ctypes.c_uint8),
                ("word_delay_usecs", ctypes.c_uint8),
                ("pad", ctypes.c_uint8)]


def _gpio_header(gpio):
    if gpio is None:
        return None
    gpio = integer(gpio, "gpio", 0, 43)
    pin = _lib.load().ox64GpioToHeaderPin(gpio)
    if pin < 0:
        raise ValueError("GPIO%d is not on the 40-pin header" % gpio)
    return pin


class _Bus(Context):
    def _open(self, path, flags=os.O_RDWR):
        self._fd = os.open(path, flags | os.O_CLOEXEC)
        self._lock = threading.RLock()

    def _check(self):
        if self._fd is None:
            raise ValueError("bus is closed")
        return self._fd

    def close(self):
        if self._fd is not None:
            fd, self._fd = self._fd, None
            os.close(fd)

    deinit = close


class I2C(_Bus):
    MAX_TRANSFER = 256

    def __init__(self, bus=2, scl=None, sda=None):
        self.bus = integer(bus, "I2C bus", 0, 3)
        if (scl is None) != (sda is None):
            raise ValueError("specify both scl and sda, or neither")
        pins = []
        if scl is not None:
            scl_gpio, sda_gpio = resolve(scl), resolve(sda)
            if scl_gpio % 2 != 0:
                raise ValueError("header pin %d cannot be I2C SCL" % scl)
            if sda_gpio % 2 != 1:
                raise ValueError("header pin %d cannot be I2C SDA" % sda)
            pins = [scl_gpio, sda_gpio]
        self._open("/dev/i2c-%d" % bus)
        try:
            for gpio in pins:
                _lib.route(gpio, _lib.I2C_MODES[bus], _lib.I2C_FUNCS[bus])
        except BaseException:
            self.close()
            raise

    @classmethod
    def from_gpio(cls, bus=2, scl=None, sda=None):
        return cls(bus, _gpio_header(scl), _gpio_header(sda))

    def _select(self, addr):
        fd = self._check()
        integer(addr, "I2C address", 0, 0x7F)
        _ioctl(fd, I2C_SLAVE, addr)
        return fd

    def _transfer(self, addr, messages):
        fd = self._select(addr)
        buffers = []
        msgs = (_I2CMsg * len(messages))()
        for i, (read, data) in enumerate(messages):
            size = data if read else len(data)
            buf = (ctypes.c_uint8 * size)()
            if not read:
                ctypes.memmove(buf, data, size)
            buffers.append(buf)
            msgs[i] = _I2CMsg(addr, I2C_M_RD if read else 0, size,
                              ctypes.cast(buf, ctypes.POINTER(ctypes.c_uint8)))
        request = _I2CRdwr(ctypes.cast(msgs, ctypes.POINTER(_I2CMsg)),
                           len(messages))
        result = _ioctl(fd, I2C_RDWR, request)
        if result != len(messages):
            raise OSError(errno.EIO, "incomplete I2C transfer")
        return b"".join(bytes(buf) for (read, _), buf in zip(messages, buffers)
                        if read)

    def scan(self):
        """Probe addresses 0x03..0x77 with an SMBus read-byte transfer."""
        found = []
        with self._lock:
            self._check()
            for addr in range(0x03, 0x78):
                try:
                    fd = self._select(addr)
                    data = _SMBusData()
                    request = _SMBus(I2C_SMBUS_READ, 0, I2C_SMBUS_BYTE,
                                     ctypes.pointer(data))
                    _ioctl(fd, I2C_SMBUS, request)
                except OSError as e:
                    if e.errno in (errno.ENXIO, errno.EIO, errno.EREMOTEIO,
                                   errno.ETIMEDOUT, errno.EBUSY,
                                   errno.EAGAIN):
                        continue
                    raise
                found.append(addr)
        return found

    def writeto(self, addr, buf):
        data = data_bytes(buf)
        with self._lock:
            self._select(addr)
            for start in range(0, len(data), self.MAX_TRANSFER):
                self._transfer(addr, [(False, data[start:start + self.MAX_TRANSFER])])
        return len(data)

    def readfrom(self, addr, nbytes):
        integer(nbytes, "nbytes", 0, 1 << 30)
        out = bytearray()
        with self._lock:
            self._select(addr)
            while len(out) < nbytes:
                size = min(self.MAX_TRANSFER, nbytes - len(out))
                out += self._transfer(addr, [(True, size)])
        return bytes(out)

    @staticmethod
    def _register(reg, offset, addrsize):
        if addrsize not in (8, 16, 24, 32):
            raise ValueError("addrsize must be 8, 16, 24 or 32")
        limit = (1 << addrsize) - 1
        integer(reg, "register", 0, limit)
        if reg + offset > limit:
            raise ValueError("transfer extends beyond the register address range")
        return (reg + offset).to_bytes(addrsize // 8, "big")

    def writeto_mem(self, addr, reg, buf, *, addrsize=8):
        data = data_bytes(buf)
        chunk = self.MAX_TRANSFER - addrsize // 8 if addrsize in (8, 16, 24, 32) else 0
        self._register(reg, max(0, len(data) - 1), addrsize)
        with self._lock:
            self._select(addr)
            if not data:
                self._transfer(addr, [(False, self._register(reg, 0, addrsize))])
            for start in range(0, len(data), chunk):
                prefix = self._register(reg, start, addrsize)
                self._transfer(addr, [(False, prefix + data[start:start + chunk])])
        return len(data)

    def readfrom_mem(self, addr, reg, nbytes, *, addrsize=8):
        integer(nbytes, "nbytes", 0, 1 << 30)
        self._register(reg, max(0, nbytes - 1), addrsize)
        out = bytearray()
        with self._lock:
            self._select(addr)
            while len(out) < nbytes:
                size = min(self.MAX_TRANSFER, nbytes - len(out))
                prefix = self._register(reg, len(out), addrsize)
                out += self._transfer(addr, [(False, prefix), (True, size)])
        return bytes(out)


class SPI(_Bus):
    def __init__(self, bus=1, cs=None, mosi=None, miso=None, sclk=None,
                 speed_hz=1_000_000, mode=0, bits_per_word=8):
        self.bus = integer(bus, "SPI bus", 0, 1)
        self.speed_hz = integer(speed_hz, "speed_hz", 1, 20_000_000)
        self.mode = integer(mode, "mode", 0, 3)
        if bits_per_word not in (8, 16, 32):
            raise ValueError("bits_per_word must be 8, 16 or 32")
        self.bits_per_word = bits_per_word
        pins = []
        for role, (name, pin) in enumerate((("CS", cs), ("MOSI", mosi),
                                            ("MISO", miso), ("SCLK", sclk))):
            if pin is not None:
                gpio = resolve(pin)
                if gpio % 4 != role:
                    raise ValueError("header pin %d cannot be SPI %s" % (pin, name))
                pins.append(gpio)
        self._open("/dev/spidev%d.0" % bus)
        try:
            _ioctl(self._fd, _iow("k", 1, 1), ctypes.c_uint8(mode))
            _ioctl(self._fd, _iow("k", 3, 1), ctypes.c_uint8(bits_per_word))
            _ioctl(self._fd, _iow("k", 4, 4), ctypes.c_uint32(speed_hz))
            for gpio in pins:
                _lib.route(gpio, _lib.SPI1 if bus else _lib.SPI0,
                           18 if bus else 1)
        except BaseException:
            self.close()
            raise
        self._bufsiz = 4096
        try:
            with open("/sys/module/spidev/parameters/bufsiz") as f:
                self._bufsiz = max(4, int(f.read().strip()))
        except (OSError, ValueError):
            pass

    @classmethod
    def from_gpio(cls, bus=1, cs=None, mosi=None, miso=None, sclk=None, **kwargs):
        return cls(bus, _gpio_header(cs), _gpio_header(mosi),
                   _gpio_header(miso), _gpio_header(sclk), **kwargs)

    def transfer(self, tx_bytes):
        data = data_bytes(tx_bytes)
        word = self.bits_per_word // 8
        if len(data) % word:
            raise ValueError("data length must be a multiple of the SPI word size")
        chunk = self._bufsiz - self._bufsiz % word
        out = bytearray()
        with self._lock:
            fd = self._check()
            for start in range(0, len(data), chunk):
                part = data[start:start + chunk]
                tx = (ctypes.c_uint8 * len(part)).from_buffer_copy(part)
                rx = (ctypes.c_uint8 * len(part))()
                xfer = _SPITransfer(tx_buf=ctypes.addressof(tx),
                                    rx_buf=ctypes.addressof(rx),
                                    len=len(part), speed_hz=self.speed_hz,
                                    bits_per_word=self.bits_per_word)
                result = _ioctl(fd, _iow("k", 0, ctypes.sizeof(xfer)), xfer)
                if result != len(part):
                    raise OSError(errno.EIO, "incomplete SPI transfer")
                out += bytes(rx)
        return bytes(out)

    def write(self, data):
        return len(self.transfer(data))

    def read(self, nbytes, write=0):
        integer(nbytes, "nbytes", 0, 1 << 30)
        integer(write, "write", 0, 255)
        return self.transfer(bytes([write]) * nbytes)


_DEFAULT = object()


def _timeout(value):
    if value is None:
        return None
    if not isinstance(value, (int, float)) or value < 0 or value != value:
        raise ValueError("timeout must be None or a non-negative number of seconds")
    return value


class UART(_Bus):
    DEVICES = {0: "/dev/ttyS3", 1: "/dev/ttyS2", 2: "/dev/ttyS1"}

    def __init__(self, id=2, tx=None, rx=None, baudrate=115200, rts=None,
                 cts=None, timeout=1.0, *, device=None):
        if device is None:
            if id == 3:
                raise ValueError('UART3 is the console; pass device="/dev/ttyS0" to open it explicitly')
            if id not in self.DEVICES:
                raise ValueError("UART id must be 0, 1 or 2")
            device = self.DEVICES[id]
        elif id not in (0, 1, 2, 3):
            raise ValueError("UART id must be 0, 1, 2 or 3")
        self.id = id
        self.device = os.fspath(device)
        self.timeout = _timeout(timeout)
        integer(baudrate, "baudrate", 1, 10000000)
        speed = getattr(termios, "B%d" % baudrate, None)
        if speed is None:
            raise ValueError("unsupported baud rate: %d" % baudrate)

        pins = []
        for signal, pin in enumerate((rts, cts, tx, rx)):
            if pin is not None:
                if id == 3:
                    raise ValueError("console pins cannot be routed by UART")
                pins.append((signal, resolve(pin)))
        if len({gpio for _, gpio in pins}) != len(pins):
            raise ValueError("UART signals must use different pins")

        self._open(self.device, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        try:
            self._saved = termios.tcgetattr(self._fd)
            attrs = termios.tcgetattr(self._fd)
            attrs[0] = 0  # iflag
            attrs[1] = 0  # oflag
            attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
            if rts is not None or cts is not None:
                attrs[2] |= termios.CRTSCTS
            attrs[3] = 0  # lflag
            attrs[4] = speed
            attrs[5] = speed
            attrs[6][termios.VMIN] = 0
            attrs[6][termios.VTIME] = 0
            for signal, gpio in pins:
                mode = _lib.UART0_RTS + id * 4 + signal
                _lib.route(gpio, mode, 7, id * 4 + signal)
            termios.tcsetattr(self._fd, termios.TCSANOW, attrs)
        except BaseException:
            self.close()
            raise

    @classmethod
    def from_gpio(cls, id=2, tx=None, rx=None, baudrate=115200, rts=None,
                  cts=None, timeout=1.0, **kwargs):
        return cls(id, _gpio_header(tx), _gpio_header(rx), baudrate,
                   _gpio_header(rts), _gpio_header(cts), timeout, **kwargs)

    def _deadline(self, timeout):
        if timeout is _DEFAULT:
            timeout = self.timeout
        timeout = _timeout(timeout)
        return None if timeout is None else time.monotonic() + timeout

    @staticmethod
    def _remaining(deadline):
        if deadline is None:
            return None
        return max(0.0, deadline - time.monotonic())

    def write(self, data):
        data = data_bytes(data)
        sent = 0
        with self._lock:
            fd = self._check()
            deadline = self._deadline(_DEFAULT)
            while sent < len(data):
                try:
                    sent += os.write(fd, data[sent:])
                    continue
                except BlockingIOError:
                    pass
                except InterruptedError:
                    continue
                remaining = self._remaining(deadline)
                _, ready, _ = select.select([], [fd], [], remaining)
                if not ready or (deadline is not None and time.monotonic() >= deadline):
                    raise TimeoutError("UART write timed out after %d bytes" % sent)
        return sent

    def _read_some(self, nbytes, deadline):
        fd = self._check()
        while True:
            try:
                data = os.read(fd, nbytes)
                if data:
                    return data
            except BlockingIOError:
                pass
            except InterruptedError:
                continue
            remaining = self._remaining(deadline)
            ready, _, _ = select.select([fd], [], [], remaining)
            if not ready:
                return b""
            try:
                data = os.read(fd, nbytes)
                if data:
                    return data
            except (BlockingIOError, InterruptedError):
                pass
            if deadline is not None and time.monotonic() >= deadline:
                return b""

    def read(self, nbytes=1, timeout=_DEFAULT):
        """Read up to nbytes; return the bytes received before the timeout."""
        integer(nbytes, "nbytes", 0, 1 << 30)
        out = bytearray()
        with self._lock:
            self._check()
            deadline = self._deadline(timeout)
            while len(out) < nbytes:
                part = self._read_some(nbytes - len(out), deadline)
                if not part:
                    break
                out += part
        return bytes(out)

    def readline(self, timeout=_DEFAULT):
        out = bytearray()
        with self._lock:
            self._check()
            deadline = self._deadline(timeout)
            while True:
                part = self._read_some(1, deadline)
                if not part:
                    break
                out += part
                if part == bytes([10]):
                    break
        return bytes(out)

    def close(self):
        if self._fd is not None:
            try:
                if hasattr(self, "_saved"):
                    termios.tcsetattr(self._fd, termios.TCSANOW, self._saved)
            except termios.error:
                pass
            super().close()

    deinit = close
