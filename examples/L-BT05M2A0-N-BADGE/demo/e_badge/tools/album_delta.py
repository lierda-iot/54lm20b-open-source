"""Convert composited GIF frames to the e_badge EBD1 strip stream."""
from io import BytesIO
import struct

try:
    from PIL import Image, ImageChops, ImageSequence
    from lz4.block import compress
except ImportError as error:
    raise ValueError("--gif-lz4 requires: python -m pip install Pillow lz4") from error

ROWS = 16
MAX_FRAMES = 4096
LZ4_BLOCK = 1
ALPHA_PLANE = 2


def rgb565_planes(rgba):
    """Use three 8-bit bands for exact differences after RGB565 quantization."""
    red, green, blue, alpha = rgba.split()
    low = ImageChops.add(blue.point(lambda b: int(b) >> 3),
                         green.point(lambda g: (int(g) & 28) << 3))
    high = ImageChops.add(red.point(lambda r: int(r) & 248),
                          green.point(lambda g: int(g) >> 5))
    packed = Image.merge("RGB", (low, high, alpha))
    # Transparent GIF pixels use the device theme, regardless of palette RGB.
    packed.paste((0, 0, 0), mask=ImageChops.invert(alpha))
    return packed


def encode_strip(strip, x, y):
    low, high, alpha = strip.split()
    pixels = strip.width * strip.height
    raw = bytearray(2 * pixels)
    raw[0::2] = low.tobytes()
    raw[1::2] = high.tobytes()
    flags = 0
    if alpha.getextrema()[0] == 0:
        flags |= ALPHA_PLANE
        raw.extend(alpha.tobytes())
    compressed = compress(bytes(raw), mode="high_compression", store_size=False)
    if len(compressed) < len(raw):
        flags |= LZ4_BLOCK
        raw = compressed
    return struct.pack("<6H", x, y, strip.width, strip.height, flags, len(raw)) + raw


def encode_gif(data, capacity):
    with Image.open(BytesIO(data), formats=["GIF"]) as image:
        width, height = image.size
        if width > 360 or height > 360:
            raise ValueError("EBD1 supports GIFs up to 360x360")
        repeat = image.info.get("loop", 0xFFFFFFFF)
        # Mirror the packed canvas's pixel-centre test once per source.
        dx, dy = (360 - width) // 2, (360 - height) // 2
        outside = Image.frombytes("L", image.size, bytes(
            255 if (2*x - 359)**2 + (2*y - 359)**2 > 360**2 else 0
            for y in range(dy, dy + height) for x in range(dx, dx + width)
        ))
        output = bytearray(struct.pack("<4sHHHI", b"EBD1", width, height, 0, repeat))
        previous = None
        for number, frame in enumerate(ImageSequence.Iterator(image), 1):
            if number > MAX_FRAMES or frame.size != (width, height):
                raise ValueError("invalid GIF canvas or more than 4096 frames")
            # Pillow applies local palettes, transparency and disposal before conversion.
            current = rgb565_planes(frame.convert("RGBA"))
            current.paste((0, 0, 255), mask=outside)
            diff = ImageChops.difference(current, previous) if previous is not None else None
            blocks = []
            for top in range(0, height, ROWS):
                bottom = min(top + ROWS, height)
                box = (0, top, width, bottom)
                if diff is not None:
                    changed = diff.crop(box).getbbox()
                    if not changed:
                        continue
                    left, first, right, last = changed
                    box = (left, top + first, right, top + last)
                blocks.append(encode_strip(current.crop(box), box[0], box[1]))
            ticks = (frame.info.get("duration", 0) or 100) // 10
            output.extend(struct.pack("<HH", ticks, len(blocks)))
            output.extend(b"".join(blocks))
            if len(output) > capacity:
                raise ValueError(f"EBD1 exceeds available album space at frame {number}; "
                                 "reduce dimensions/frame count or omit --gif-lz4")
            previous = current
        struct.pack_into("<H", output, 8, number)
        return bytes(output)
