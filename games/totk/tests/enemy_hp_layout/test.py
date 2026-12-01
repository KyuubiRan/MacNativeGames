#!/usr/bin/env python3
"""Verify the HP layout against a player's original RomFS and optional Common archives.

Usage: python test.py --romfs /path/to/v143/romfs [--archive /path/to/Common.blarc.zs]
Only reads game data; no game resources are stored in this test or the repository.
"""
import argparse
from collections import Counter
from pathlib import Path
import struct
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'scripts'))
from bench_locations import RomFS, sarc
from enemy_hp_layout import DONOR, FONT, MEMBER, PANE, PARENT, TEXT_CAPACITY, patch_enemy_hp_archive


def layout_sections(data):
    assert data[:6] == b'FLYT\xff\xfe'
    assert struct.unpack_from('<I', data, 12)[0] == len(data)
    pos, sections, stack, panes = struct.unpack_from('<H', data, 6)[0], [], [], {}
    last = None
    for _ in range(struct.unpack_from('<H', data, 16)[0]):
        size = struct.unpack_from('<I', data, pos + 4)[0]
        assert size >= 8 and size % 4 == 0 and pos + size <= len(data)
        section = data[pos:pos + size]
        magic = section[:4]
        sections.append(section)
        if magic in (b'pan1', b'txt1', b'pic1', b'wnd1', b'prt1', b'bnd1', b'ali1', b'scr1'):
            last = section[12:36].split(b'\0')[0].decode()
            assert last not in panes
            panes[last] = (section, stack[-1] if stack else None)
        elif magic == b'pas1':
            assert last is not None
            stack.append(last)
            last = None
        elif magic == b'pae1':
            assert stack
            stack.pop()
            last = None
        pos += size
    assert pos == len(data) and not stack
    return sections, panes


def table_materials(sections):
    section, = [s for s in sections if s[:4] == b'mat1']
    count = struct.unpack_from('<H', section, 8)[0]
    offsets = list(struct.unpack_from(f'<{count}I', section, 12)) + [len(section)]
    assert offsets[0] >= 12 + count * 4
    return [section[a:b] for a, b in zip(offsets, offsets[1:])]


def table_fonts(sections):
    section, = [s for s in sections if s[:4] == b'fnl1']
    count = struct.unpack_from('<H', section, 8)[0]
    offsets = struct.unpack_from(f'<{count}I', section, 12)
    return [section[12 + at:section.index(0, 12 + at)].decode() for at in offsets]


def member_spans(data):
    start = struct.unpack_from('<I', data, 12)[0]
    header = struct.unpack_from('<H', data, 4)[0]
    count = struct.unpack_from('<H', data, header + 6)[0]
    return [(start + a, start + b, header + 12 + i * 16)
            for i in range(count)
            for a, b in [struct.unpack_from('<II', data, header + 12 + i * 16 + 8)]]


def verify(data, label):
    data = bytes(data)
    before = bytearray(data)
    patched = patch_enemy_hp_archive(before)
    assert before == data, 'the caller-owned buffer changed'
    assert len(patched) == len(data), 'archive exceeded its original resource-size limit'
    assert patch_enemy_hp_archive(patched) == patched, 'patch is not idempotent'
    original, result = sarc(data), sarc(patched)
    assert original.keys() == result.keys()
    assert {k for k in original if original[k] != result[k]} == {MEMBER}
    for (old_a, _, _), (new_a, _, _) in zip(member_spans(data), member_spans(patched)):
        alignment = old_a & -old_a
        assert new_a % alignment == 0, 'native member alignment changed'
    old_sections, old_panes = layout_sections(original[MEMBER])
    new_sections, panes = layout_sections(result[MEMBER])
    assert set(panes) == {*old_panes, PANE}
    assert all(panes[k] == old_panes[k] for k in old_panes), 'an existing pane or its parent changed'
    text, parent = panes[PANE]
    assert text[:4] == b'txt1' and parent == PARENT
    assert struct.unpack_from('<ff', text, 44) == (0.0, 19.0)
    assert struct.unpack_from('<ff', text, 76) == (320.0, 26.0)
    assert text[9] == text[92] == text[93] == 0, 'text must be centered on the gauge'
    capacity, length, material, font = struct.unpack_from('<4H', text, 84)
    assert capacity >= 2 * TEXT_CAPACITY and length == 2
    assert len('2147483647 / 2147483647'.encode('utf-16-le')) <= capacity
    at = struct.unpack_from('<I', text, 100)[0]
    assert text[at:at + length] == b'\0\0', 'default text must be empty'
    assert at + capacity + 2 <= len(text), 'inline UTF-16 reserve is truncated'
    assert table_fonts(new_sections)[font] == FONT
    old_materials, materials = table_materials(old_sections), table_materials(new_sections)
    assert materials[:len(old_materials)] == old_materials and len(materials) == len(old_materials) + 1
    assert material == len(old_materials)
    source_sections, source_panes = layout_sections(original[DONOR])
    source_text = source_panes['T_Message_00'][0]
    source_mat = table_materials(source_sections)[struct.unpack_from('<H', source_text, 88)[0]]
    assert materials[material][28:] == source_mat[28:], 'native material data changed'
    # Every original non-table section survives unchanged; only a child-list pair
    # and text pane were added.  This also protects native gauge animations/groups.
    old_kept = Counter(s for s in old_sections if s[:4] not in (b'fnl1', b'mat1'))
    new_kept = Counter(s for s in new_sections if s[:4] not in (b'fnl1', b'mat1'))
    assert not old_kept - new_kept
    print(f'{label}: {len(original)} members preserved; one centered native text pane; UTF-16 capacity {capacity // 2}; idempotent')
    return patched


def rejects(data, mutate):
    bad = bytearray(data)
    mutate(bad)
    snapshot = bytes(bad)
    try:
        patch_enemy_hp_archive(bad)
    except ValueError:
        assert bad == snapshot
        return
    raise AssertionError('an incompatible archive was accepted')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--romfs', type=Path, required=True)
    parser.add_argument('--archive', type=Path, action='append', default=[], help='additional compressed or raw Common SARC')
    args = parser.parse_args()
    romfs = RomFS(args.romfs)
    original = romfs.read('UI/LayoutArchive/Common.Product.140.Nin_NX_NVN.blarc.zs')
    patched = verify(original, 'original')
    spans = member_spans(original)
    # A mod may alter a native pane or any unrelated archive member.  Such bytes
    # must survive the addition, rather than being replaced with vanilla resources.
    mod = bytearray(original)
    member_values = list(sarc(original))
    other_index = next(i for i, name in enumerate(member_values) if name.startswith('anim/') and 'EnemyLife' not in name)
    mod[spans[other_index][0] + 8] ^= 1
    enemy_index = member_values.index(MEMBER)
    layout_start = spans[enemy_index][0]
    old_sections, old_panes = layout_sections(sarc(original)[MEMBER])
    root = old_panes['RootPane'][0]
    root_at = sarc(original)[MEMBER].index(root)
    struct.pack_into('<f', mod, layout_start + root_at + 68, 0.75)
    verify(mod, 'modded pane scale and unrelated animation')
    rejects(original, lambda b: b.__setitem__(slice(0, 4), b'FAIL'))
    rejects(original, lambda b: struct.pack_into('<I', b, layout_start + 12, 0))
    rejects(original, lambda b: struct.pack_into('<H', b, layout_start + 16, 0))
    # Removing the only sufficiently large gap must fail closed, rather than
    # growing Common past the shipping ResourceSizeTable allocation.
    sorted_spans = sorted(spans)
    gap = max(((right[0] - left[1], left, right) for left, right in zip(sorted_spans, sorted_spans[1:])),
              key=lambda item: item[0])
    data_start = struct.unpack_from('<I', original, 12)[0]
    rejects(original, lambda b: struct.pack_into('<I', b, gap[1][2] + 12, gap[2][0] - data_start))
    # A foreign mod that supplies its own conflicting HP placement must stop a
    # merge, rather than being silently overwritten or mistaken for this patch.
    patched_spans = member_spans(patched)
    patched_layout = sarc(patched)[MEMBER]
    _, panes = layout_sections(patched_layout)
    text_at = patched_layout.index(panes[PANE][0])
    patched_start = patched_spans[enemy_index][0]
    rejects(patched, lambda b: struct.pack_into('<f', b, patched_start + text_at + 44, 1.0))
    for path in args.archive:
        raw = path.read_bytes()
        if raw[:4] != b'SARC':
            import zstandard
            dictionary_id = zstandard.get_frame_parameters(raw).dict_id
            dictionary = romfs.dicts.get(dictionary_id)
            raw = zstandard.ZstdDecompressor(dict_data=dictionary).decompress(raw, max_output_size=1 << 28)
        verify(raw, str(path))
    print('malformed metadata, exhausted padding and conflicting pane checks passed; inputs unchanged')


if __name__ == '__main__':
    main()
