"""Pure-Python BMP-to-PNG converter with optional integer downscaling.

Supports uncompressed 24-bit (BGR) and 32-bit (BGRA) Windows BMP images,
both bottom-up (positive height) and top-down (negative height), with standard
4-byte BMP row padding. Output is always an opaque 8-bit RGB PNG (color type 2;
alpha is dropped because game screenshots are opaque).

Uses only the Python standard library (``struct`` and ``zlib``) and operates on
whole rows via slice assignment so 4K (3840x2160) frames convert quickly.
"""
from __future__ import annotations

import os
import struct
import zlib

_PNG_SIGNATURE = b"\x89PNG\r\n\x1a\n"
_BI_RGB = 0
_BI_BITFIELDS = 3


def _png_chunk(chunk_type: bytes, payload: bytes) -> bytes:
    """Build a single PNG chunk (length, type, payload, CRC32)."""
    crc = zlib.crc32(chunk_type)
    crc = zlib.crc32(payload, crc) & 0xFFFFFFFF
    return struct.pack(">I", len(payload)) + chunk_type + payload + struct.pack(">I", crc)


def _parse_bmp_header(data: bytes | bytearray | memoryview) -> tuple[int, int, int, int, bool]:
    """Parse BMP headers and return ``(pixel_offset, width, height, bpp, top_down)``."""
    if len(data) < 54:
        raise ValueError(f"BMP data too short ({len(data)} bytes; need at least 54)")

    if bytes(data[0:2]) != b"BM":
        raise ValueError("Not a BMP file (missing 'BM' signature)")

    pixel_offset = struct.unpack_from("<I", data, 10)[0]
    dib_size = struct.unpack_from("<I", data, 14)[0]
    if dib_size < 40:
        raise ValueError(f"Unsupported BMP DIB header size: {dib_size}")
    if len(data) < 14 + dib_size:
        raise ValueError("Truncated BMP DIB header")

    width, raw_height, planes, bpp, compression = struct.unpack_from("<iiHHI", data, 18)
    if width <= 0:
        raise ValueError(f"Invalid BMP width: {width}")
    if raw_height == 0:
        raise ValueError("Invalid BMP height: 0")
    if planes != 1:
        raise ValueError(f"Unsupported BMP color planes: {planes}")
    if bpp not in (24, 32):
        raise ValueError(f"Unsupported BMP bit depth: {bpp} (expected 24 or 32)")

    if compression == _BI_BITFIELDS:
        if bpp != 32:
            raise ValueError(f"BI_BITFIELDS compression is only supported for 32-bit BMP (got {bpp}-bit)")
        if len(data) < 66:
            raise ValueError("Truncated BMP BI_BITFIELDS masks")
        r_mask, g_mask, b_mask = struct.unpack_from("<III", data, 54)
        if (r_mask, g_mask, b_mask) != (0x00FF0000, 0x0000FF00, 0x000000FF):
            raise ValueError(
                f"Unsupported 32-bit BMP channel masks: R=0x{r_mask:08x} G=0x{g_mask:08x} B=0x{b_mask:08x}"
            )
    elif compression != _BI_RGB:
        raise ValueError(f"Unsupported BMP compression: {compression} (expected uncompressed BI_RGB)")

    top_down = raw_height < 0
    height = -raw_height if top_down else raw_height
    return pixel_offset, width, height, bpp, top_down


def bmp_bytes_to_png_bytes(
    data: bytes | bytearray | memoryview,
    max_width: int | None = None,
    *,
    compress_level: int = 6,
) -> bytes:
    """Convert raw BMP bytes to PNG bytes.

    Args:
        data: Uncompressed 24-bit or 32-bit BMP image bytes.
        max_width: Optional maximum output width in pixels. When the BMP is
            wider than ``max_width``, the image is decimated by the smallest
            integer factor ``scale`` such that ``out_width <= max_width``.
        compress_level: zlib compression level (0-9). Defaults to 6 for a good
            size/speed trade-off on screenshots.

    Returns:
        Encoded 8-bit RGB PNG bytes.
    """
    if max_width is not None and max_width < 1:
        raise ValueError(f"max_width must be >= 1 (got {max_width})")

    pixel_offset, width, height, bpp, top_down = _parse_bmp_header(data)
    bytes_per_pixel = bpp // 8
    raw_row_bytes = width * bytes_per_pixel
    row_stride = (raw_row_bytes + 3) & ~3

    required_len = pixel_offset + row_stride * height
    if len(data) < required_len:
        raise ValueError(
            f"Truncated BMP pixel data: have {len(data)} bytes, need {required_len} "
            f"for {width}x{height}x{bpp}"
        )

    if max_width is not None and width > max_width:
        scale = (width + max_width - 1) // max_width
    else:
        scale = 1

    out_width = (width + scale - 1) // scale
    out_height = (height + scale - 1) // scale
    step = bytes_per_pixel * scale

    # Ensure we slice from a bytes/bytearray object so strided slices produce
    # contiguous bytes directly in C without per-pixel Python loops.
    src = data if isinstance(data, (bytes, bytearray)) else bytes(data)

    scanline_stride = 1 + out_width * 3
    raw = bytearray(scanline_stride * out_height)

    for out_y in range(out_height):
        src_y = out_y * scale
        bmp_row = src_y if top_down else (height - 1 - src_y)
        row_start = pixel_offset + bmp_row * row_stride
        row_end = row_start + raw_row_bytes

        dst_start = out_y * scanline_stride + 1  # filter byte at dst_start - 1 is 0 (None)
        dst_end = dst_start + out_width * 3

        # BMP stores BGR(A); PNG color type 2 expects RGB.
        raw[dst_start:dst_end:3] = src[row_start + 2 : row_end : step]
        raw[dst_start + 1 : dst_end : 3] = src[row_start + 1 : row_end : step]
        raw[dst_start + 2 : dst_end : 3] = src[row_start:row_end:step]

    ihdr = struct.pack(">IIBBBBB", out_width, out_height, 8, 2, 0, 0, 0)
    idat = zlib.compress(raw, level=compress_level)
    return _PNG_SIGNATURE + _png_chunk(b"IHDR", ihdr) + _png_chunk(b"IDAT", idat) + _png_chunk(b"IEND", b"")


def bmp_to_png(
    bmp_path: str,
    png_path: str | None = None,
    max_width: int | None = None,
) -> str:
    """Read a BMP file from disk, write a PNG file, and return the PNG path.

    If ``png_path`` is omitted, writes beside ``bmp_path`` with a ``.png``
    extension.
    """
    if png_path is None:
        base, ext = os.path.splitext(bmp_path)
        png_path = (base + ".png") if ext.lower() == ".bmp" else (bmp_path + ".png")

    with open(bmp_path, "rb") as f:
        bmp_data = f.read()

    png_data = bmp_bytes_to_png_bytes(bmp_data, max_width=max_width)

    parent = os.path.dirname(png_path)
    if parent:
        os.makedirs(parent, exist_ok=True)
    with open(png_path, "wb") as f:
        f.write(png_data)

    return png_path
