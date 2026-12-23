"""Convert oprun screen shots (320x240, big-endian 0RRRRRGGGGGBBBBB) to PNG.

usage: shot2png.py IN.rgb555 OUT.png

scenarios.py also uses these functions to read the PNGs back.
"""
import struct
import sys
import zlib

W, H = 320, 240
SIGNATURE = b"\x89PNG\r\n\x1a\n"


def read_shot(path):
    """The picture as bytes, 3 a pixel (red, green, blue)."""
    with open(path, "rb") as f:
        raw = f.read()
    if len(raw) != W * H * 2:
        raise ValueError(f"{path}: {len(raw)} bytes, expected {W * H * 2}")
    rgb = bytearray()
    for v in struct.unpack(f">{W * H}H", raw):
        for shift in (10, 5, 0):
            c = (v >> shift) & 31
            rgb.append(c << 3 | c >> 2)
    return bytes(rgb)


def chunk(kind, data):
    crc = zlib.crc32(kind + data)
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", crc)


HEADER = chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0))


def write_png(path, rgb):
    rows = b"".join(b"\0" + rgb[y * W * 3:(y + 1) * W * 3] for y in range(H))
    with open(path, "wb") as f:
        f.write(SIGNATURE + HEADER)
        f.write(chunk(b"IDAT", zlib.compress(rows, 9)))
        f.write(chunk(b"IEND", b""))


def read_png(path):
    """Read a PNG that write_png made. Other kinds are refused, not guessed."""
    refused = ValueError(f"{path}: not written by this tool; approve it again")
    with open(path, "rb") as f:
        data = f.read()
    start = len(SIGNATURE) + len(HEADER)
    if data[:start] != SIGNATURE + HEADER or data[start + 4:start + 8] != b"IDAT":
        raise refused
    size = struct.unpack(">I", data[start:start + 4])[0]
    try:
        rows = zlib.decompress(data[start + 8:start + 8 + size])
    except zlib.error:
        raise refused from None
    stride = 1 + W * 3
    if len(rows) != stride * H or any(rows[::stride]):
        raise refused
    return b"".join(rows[y * stride + 1:(y + 1) * stride] for y in range(H))


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    write_png(sys.argv[2], read_shot(sys.argv[1]))
