"""Unit tests for gowc_harness.png."""
from __future__ import annotations

import os
import struct
import sys
import tempfile
import unittest
import zlib

_HARNESS_DIR = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
if _HARNESS_DIR not in sys.path:
    sys.path.insert(0, _HARNESS_DIR)

from gowc_harness import png


def make_bmp(
    pixels_rgb: list[list[tuple[int, int, int]]],
    *,
    bpp: int = 24,
    top_down: bool = False,
    bitfields: bool = False,
) -> bytes:
    """Build an uncompressed 24- or 32-bit BMP from a top-to-bottom 2D list of (R, G, B) tuples."""
    height = len(pixels_rgb)
    width = len(pixels_rgb[0])
    bytes_per_pixel = bpp // 8
    raw_row_bytes = width * bytes_per_pixel
    row_stride = (raw_row_bytes + 3) & ~3
    pad_len = row_stride - raw_row_bytes

    rows = []
    row_order = range(height) if top_down else range(height - 1, -1, -1)
    for y in row_order:
        row_buf = bytearray()
        for r, g, b in pixels_rgb[y]:
            if bpp == 24:
                row_buf.extend((b, g, r))
            else:
                row_buf.extend((b, g, r, 0x7F))  # non-255 alpha to ensure alpha is dropped
        if pad_len:
            row_buf.extend(b"\xAA" * pad_len)  # non-zero padding to ensure padding is ignored
        rows.append(bytes(row_buf))

    pixel_data = b"".join(rows)
    if bitfields:
        assert bpp == 32
        dib_size = 56
        compression = 3
        masks = struct.pack("<IIII", 0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
    else:
        dib_size = 40
        compression = 0
        masks = b""

    pixel_offset = 14 + dib_size
    file_size = pixel_offset + len(pixel_data)
    file_header = struct.pack("<2sIHHI", b"BM", file_size, 0, 0, pixel_offset)
    bi_height = -height if top_down else height
    dib_header = struct.pack(
        "<IiiHHIIiiII",
        dib_size,
        width,
        bi_height,
        1,
        bpp,
        compression,
        len(pixel_data),
        2835,
        2835,
        0,
        0,
    )
    return file_header + dib_header + masks + pixel_data


def decode_png(data: bytes) -> tuple[int, int, list[list[tuple[int, int, int]]]]:
    """Decode and strictly verify a PNG produced by png.py using only struct + zlib."""
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise AssertionError("Bad PNG signature")

    pos = 8
    ihdr = None
    idat_parts: list[bytes] = []
    saw_iend = False

    while pos < len(data):
        length = struct.unpack_from(">I", data, pos)[0]
        pos += 4
        ctype = data[pos : pos + 4]
        pos += 4
        payload = data[pos : pos + length]
        pos += length
        crc_actual = struct.unpack_from(">I", data, pos)[0]
        pos += 4

        crc_expected = zlib.crc32(payload, zlib.crc32(ctype)) & 0xFFFFFFFF
        if crc_actual != crc_expected:
            raise AssertionError(f"CRC mismatch in chunk {ctype!r}")

        if ctype == b"IHDR":
            ihdr = struct.unpack(">IIBBBBB", payload)
        elif ctype == b"IDAT":
            idat_parts.append(payload)
        elif ctype == b"IEND":
            saw_iend = True
            break

    if ihdr is None or not saw_iend:
        raise AssertionError("Missing IHDR or IEND")

    width, height, bit_depth, color_type, compression, flt, interlace = ihdr
    if (bit_depth, color_type, compression, flt, interlace) != (8, 2, 0, 0, 0):
        raise AssertionError(f"Unexpected IHDR format: {ihdr}")

    raw = zlib.decompress(b"".join(idat_parts))
    stride = 1 + width * 3
    if len(raw) != stride * height:
        raise AssertionError(f"Unexpected raw byte count: {len(raw)} vs {stride * height}")

    pixels: list[list[tuple[int, int, int]]] = []
    for y in range(height):
        off = y * stride
        if raw[off] != 0:
            raise AssertionError(f"Expected filter byte 0 on row {y}, got {raw[off]}")
        row: list[tuple[int, int, int]] = []
        for x in range(width):
            p = off + 1 + x * 3
            row.append((raw[p], raw[p + 1], raw[p + 2]))
        pixels.append(row)
    return width, height, pixels


def pattern_pixels(width: int, height: int) -> list[list[tuple[int, int, int]]]:
    """Deterministic RGB pattern where every coordinate has distinct channel values."""
    return [
        [((x * 37 + y * 13) & 0xFF, (x * 11 + y * 53 + 7) & 0xFF, (x * 71 + y * 29 + 19) & 0xFF) for x in range(width)]
        for y in range(height)
    ]


class TestPngConverter(unittest.TestCase):
    def test_24bit_padding_widths(self) -> None:
        for width in (1, 2, 3, 4, 5):
            for height in (1, 3):
                with self.subTest(width=width, height=height):
                    expected = pattern_pixels(width, height)
                    bmp = make_bmp(expected, bpp=24, top_down=False)
                    out = png.bmp_bytes_to_png_bytes(bmp)
                    w, h, actual = decode_png(out)
                    self.assertEqual((w, h), (width, height))
                    self.assertEqual(actual, expected)

    def test_32bit_bottom_up_and_bitfields(self) -> None:
        for bitfields in (False, True):
            with self.subTest(bitfields=bitfields):
                expected = pattern_pixels(5, 4)
                bmp = make_bmp(expected, bpp=32, top_down=False, bitfields=bitfields)
                out = png.bmp_bytes_to_png_bytes(bmp)
                w, h, actual = decode_png(out)
                self.assertEqual((w, h), (5, 4))
                self.assertEqual(actual, expected)

    def test_top_down_24bit_and_32bit(self) -> None:
        for bpp in (24, 32):
            with self.subTest(bpp=bpp):
                expected = pattern_pixels(5, 4)
                bmp = make_bmp(expected, bpp=bpp, top_down=True)
                out = png.bmp_bytes_to_png_bytes(bmp)
                w, h, actual = decode_png(out)
                self.assertEqual((w, h), (5, 4))
                self.assertEqual(actual, expected)

    def test_downscale_dimensions_and_pixels(self) -> None:
        # 8x6 -> max_width=4 => scale=2 => 4x3 sampling even coordinates (0, 2, 4, 6) x (0, 2, 4)
        src = pattern_pixels(8, 6)
        for bpp in (24, 32):
            with self.subTest(bpp=bpp):
                bmp = make_bmp(src, bpp=bpp, top_down=False)
                out = png.bmp_bytes_to_png_bytes(bmp, max_width=4)
                w, h, actual = decode_png(out)
                self.assertEqual((w, h), (4, 3))
                expected = [[src[y][x] for x in range(0, 8, 2)] for y in range(0, 6, 2)]
                self.assertEqual(actual, expected)

    def test_downscale_non_divisible_and_noop(self) -> None:
        # 5x3 with max_width=2 => scale=ceil(5/2)=3 => out 2x1
        src = pattern_pixels(5, 3)
        bmp = make_bmp(src, bpp=24)
        out = png.bmp_bytes_to_png_bytes(bmp, max_width=2)
        w, h, actual = decode_png(out)
        self.assertEqual((w, h), (2, 1))
        self.assertLessEqual(w, 2)
        self.assertEqual(actual, [[src[0][0], src[0][3]]])

        # max_width >= width is a no-op
        out_full = png.bmp_bytes_to_png_bytes(bmp, max_width=5)
        w2, h2, actual2 = decode_png(out_full)
        self.assertEqual((w2, h2), (5, 3))
        self.assertEqual(actual2, src)

    def test_bmp_to_png_file_roundtrip(self) -> None:
        expected = pattern_pixels(5, 3)
        bmp = make_bmp(expected, bpp=32)
        with tempfile.TemporaryDirectory() as tmp:
            bmp_path = os.path.join(tmp, "frame.bmp")
            with open(bmp_path, "wb") as f:
                f.write(bmp)

            default_png = png.bmp_to_png(bmp_path)
            self.assertEqual(default_png, os.path.join(tmp, "frame.png"))
            with open(default_png, "rb") as f:
                w, h, actual = decode_png(f.read())
            self.assertEqual((w, h), (5, 3))
            self.assertEqual(actual, expected)

            custom_png = os.path.join(tmp, "sub", "out.png")
            returned = png.bmp_to_png(bmp_path, custom_png, max_width=2)
            self.assertEqual(returned, custom_png)
            with open(custom_png, "rb") as f:
                w2, h2, _ = decode_png(f.read())
            self.assertLessEqual(w2, 2)
            self.assertEqual(h2, 1)

    def test_invalid_inputs_raise_value_error(self) -> None:
        with self.assertRaises(ValueError):
            png.bmp_bytes_to_png_bytes(b"short")
        with self.assertRaises(ValueError):
            png.bmp_bytes_to_png_bytes(b"XX" + b"\x00" * 60)
        valid = make_bmp(pattern_pixels(2, 2), bpp=24)
        with self.assertRaises(ValueError):
            png.bmp_bytes_to_png_bytes(valid, max_width=0)
        with self.assertRaises(ValueError):
            png.bmp_bytes_to_png_bytes(valid[:-2])

    def test_1080p_textured_frame_at_max_width_640_under_1mb_base64(self) -> None:
        # Finding #16: 1920x1080 textured frame downscaled to max_width=640 stays well under 1 MiB base64.
        width, height = 1920, 1080
        pixel_size = width * height * 4
        # Build a non-uniform textured 32-bit BMP quickly using byte operations.
        row = bytearray(width * 4)
        for x in range(width):
            off = x * 4
            row[off] = (x * 7 + (x >> 3) * 19) & 0xFF
            row[off + 1] = (x * 13 + (x >> 2) * 31) & 0xFF
            row[off + 2] = (x * 23 + (x >> 4) * 43) & 0xFF
            row[off + 3] = 255
        rows = bytearray(pixel_size)
        row_len = width * 4
        for y in range(height):
            shift = (y * 17) % row_len
            start = y * row_len
            rows[start : start + row_len - shift] = row[shift:]
            if shift:
                rows[start + row_len - shift : start + row_len] = row[:shift]
        file_hdr = struct.pack("<2sIHHI", b"BM", 54 + pixel_size, 0, 0, 54)
        dib_hdr = struct.pack(
            "<IiiHHIIiiII", 40, width, -height, 1, 32, 0, pixel_size, 2835, 2835, 0, 0
        )
        bmp = file_hdr + dib_hdr + bytes(rows)
        out = png.bmp_bytes_to_png_bytes(bmp, max_width=640)
        w, h, _ = decode_png(out)
        self.assertEqual((w, h), (640, 360))
        b64_size = ((len(out) + 2) // 3) * 4
        self.assertLess(b64_size, 1024 * 1024)


if __name__ == "__main__":
    unittest.main()
