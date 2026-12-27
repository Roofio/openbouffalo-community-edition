"""SSD1306 monochrome OLED over I2C."""
from ._lib import integer
from ._font import FONT


class SSD1306:
    def __init__(self, i2c, width=128, height=64, addr=0x3C):
        if width not in (64, 96, 128) or height not in (16, 32, 48, 64):
            raise ValueError("unsupported SSD1306 size")
        self.i2c = i2c
        self.width = width
        self.height = height
        self.addr = integer(addr, "I2C address", 0, 0x7F)
        self.buffer = bytearray(width * height // 8)
        self._command(
            0xAE,             # display off
            0xD5, 0x80,       # clock
            0xA8, height - 1, # multiplex ratio
            0xD3, 0x00,       # display offset
            0x40,             # start line
            0x8D, 0x14,       # internal charge pump
            0x20, 0x00,       # horizontal addressing
            0xA1,             # segment remap
            0xC8,             # COM scan direction
            0xDA, 0x12 if height == 64 else (0x02 if height == 32 else 0x12),
            0x81, 0xCF,       # contrast
            0xD9, 0xF1,       # precharge
            0xDB, 0x40,       # VCOM deselect
            0xA4,             # show RAM contents
            0xA6,             # normal (not inverted)
            0x2E,             # stop scrolling
        )
        self.show()
        self.poweron()

    def _command(self, *commands):
        self.i2c.writeto(self.addr, bytes((0x00,)) + bytes(commands))

    def fill(self, v):
        self.buffer[:] = (b"\xff" if v else b"\x00") * len(self.buffer)

    def pixel(self, x, y, v=1):
        if 0 <= x < self.width and 0 <= y < self.height:
            index = (y // 8) * self.width + x
            mask = 1 << (y % 8)
            if v:
                self.buffer[index] |= mask
            else:
                self.buffer[index] &= ~mask & 0xFF

    def text(self, string, x=0, y=0, scale=1, color=1):
        scale = integer(scale, "scale", 1, 16)
        start_x = x
        for ch in str(string):
            if ch == "\n":
                x = start_x
                y += 8 * scale
                continue
            glyph = FONT.get(ch, FONT["?"])
            for row, bits in enumerate(glyph):
                for col in range(5):
                    if bits & (1 << (4 - col)):
                        for dy in range(scale):
                            for dx in range(scale):
                                self.pixel(x + col * scale + dx,
                                           y + row * scale + dy, color)
            x += 6 * scale

    def show(self):
        self._command(0x21, 0, self.width - 1,
                      0x22, 0, self.height // 8 - 1)
        # Keep each write within the BL808's 256-byte limit, including 0x40.
        for start in range(0, len(self.buffer), 128):
            self.i2c.writeto(self.addr,
                             b"\x40" + bytes(self.buffer[start:start + 128]))

    def clear(self):
        self.fill(0)
        self.show()

    def poweroff(self):
        self._command(0xAE)

    def poweron(self):
        self._command(0xAF)
