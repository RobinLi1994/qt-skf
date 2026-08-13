#!/usr/bin/env python3
"""Build an ICNS container from PNG-backed icon chunks."""

import struct
import sys
from pathlib import Path


CHUNK_TYPES = {
    16: b"icp4",
    32: b"icp5",
    64: b"icp6",
    128: b"ic07",
    256: b"ic08",
    512: b"ic09",
    1024: b"ic10",
}


def main() -> int:
    if len(sys.argv) < 3:
        print(f"Usage: {sys.argv[0]} OUTPUT.icns SIZE=INPUT.png ...", file=sys.stderr)
        return 2

    chunks = []
    for item in sys.argv[2:]:
        size_text, input_path = item.split("=", 1)
        size = int(size_text)
        png_data = Path(input_path).read_bytes()
        if not png_data.startswith(b"\x89PNG\r\n\x1a\n"):
            raise ValueError(f"{input_path} is not a PNG file")
        chunks.append(CHUNK_TYPES[size] + struct.pack(">I", len(png_data) + 8) + png_data)

    body = b"".join(chunks)
    Path(sys.argv[1]).write_bytes(b"icns" + struct.pack(">I", len(body) + 8) + body)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
