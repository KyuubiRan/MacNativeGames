#!/usr/bin/env python3
"""Check the item icon decoder with a synthetic tiled texture. No game data is required."""
from pathlib import Path
import struct
import sys
import tempfile
import unittest
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts'))
from make_editor_catalog import THUMBNAIL_SIZE, decoder, thumbnail


def solid_block(red, green, blue, alpha):
    # ASTC 4x4, LDR void extent with an unbounded color rectangle.
    return bytes.fromhex('fcfdffffffffffff') + struct.pack('<4H', red, green, blue, alpha)


def icon_fixture():
    side = THUMBNAIL_SIZE
    gobs_per_row = side // 16     # 4x4 blocks of 16 bytes, four blocks to a GOB.
    gob_rows = side // 32         # Eight compressed rows in a GOB.
    red = solid_block(65535, 0, 0, 65535) * 32
    transparent = solid_block(0, 0, 0, 0) * 32
    tiled = (red * (gobs_per_row // 2) + transparent * (gobs_per_row // 2)) * gob_rows
    header = bytearray(4096)
    header[:8] = b'BNTX\0\0\0\0'
    struct.pack_into('<4sIQ', header, 32, b'NX  ', 1, 0x50)
    struct.pack_into('<Q', header, 0x50, 0x100)
    header[0x100:0x104] = b'BRTI'
    struct.pack_into('<H', header, 0x116, 1)
    struct.pack_into('<I', header, 0x11c, 0x2d06)
    struct.pack_into('<4I', header, 0x124, side, side, 1, 1)
    struct.pack_into('<I', header, 0x150, len(tiled))
    header[0x158:0x15c] = bytes([2, 3, 4, 5])
    struct.pack_into('<Q', header, 0x170, 0x800)
    struct.pack_into('<Q', header, 0x800, len(header))
    return bytes(header) + tiled


class EditorCatalog(unittest.TestCase):
    def test_astc_icon_preserves_color_and_alpha(self):
        with tempfile.TemporaryDirectory() as name:
            output = thumbnail(icon_fixture(), decoder(Path(name)))
        idat_tag = output.index(b'IDAT')
        length = struct.unpack_from('>I', output, idat_tag - 4)[0]
        rgba = zlib.decompress(output[idat_tag + 4:idat_tag + 4 + length])
        row = THUMBNAIL_SIZE * 4 + 1
        self.assertEqual(len(rgba), THUMBNAIL_SIZE * row)
        for y in range(THUMBNAIL_SIZE):
            at = y * row + 1
            self.assertEqual(rgba[at + 16:at + 20], bytes([255, 0, 0, 255]))
            self.assertEqual(rgba[at + row - 5:at + row - 1], bytes(4))


if __name__ == '__main__':
    unittest.main()
