"""Restore a native enemy-HP text pane in a decompressed TOTK 1.4.3 Common SARC.

The original executable still updates EnemyInfo, but its PaEnemyLife layout has an
empty N_TextVisible_00.  Put one initially empty, centered text box in that native
visibility group.  Its font, text-box resource and untextured material come from
PaCompanionLife in the supplied archive, so no game assets are embedded here.

Only PaEnemyLife_00.bflyt changes.  Existing pane/animation sections and every other
SARC member remain byte-identical, including modifications supplied by the player.
The caller supplies decompressed SARC bytes and handles compression/manifests.
"""
from __future__ import annotations

import struct


MEMBER = 'blyt/PaEnemyLife_00.bflyt'
DONOR = 'blyt/PaCompanionLife_00.bflyt'
PANE = 'T_CurrentLife_00'
PARENT = 'N_TextVisible_00'
FONT = 'NormalS_00.fcpx'
TEXT_CAPACITY = 32  # UTF-16 code units, excluding the terminator.
PANE_MAGICS = {b'pan1', b'pic1', b'txt1', b'wnd1', b'bnd1', b'prt1', b'ali1', b'scr1'}


def _require(condition, message):
    if not condition:
        raise ValueError(f'enemy HP layout: {message}')


def _cstring(data, start, end):
    _require(0 <= start < end <= len(data), 'string offset is outside its resource')
    zero = data.find(b'\0', start, end)
    _require(zero >= 0, 'unterminated resource name')
    try:
        return data[start:zero].decode('utf-8')
    except UnicodeDecodeError as exc:
        raise ValueError('enemy HP layout: invalid resource name') from exc


def _sarc_members(data):
    _require(len(data) >= 0x28 and data[:4] == b'SARC' and data[6:8] == b'\xff\xfe', 'expected a little-endian SARC')
    header, size, start = struct.unpack_from('<HxxII', data, 4)
    _require(header >= 0x14 and size == len(data) and header + 12 <= start <= size, 'invalid SARC header')
    _require(data[header:header + 4] == b'SFAT', 'missing SFAT')
    count = struct.unpack_from('<H', data, header + 6)[0]
    names = header + 12 + count * 16
    _require(names + 8 <= start and data[names:names + 4] == b'SFNT', 'missing SFNT')
    names += 8
    members = {}
    for i in range(count):
        node = header + 12 + i * 16
        _, attribute, lo, hi = struct.unpack_from('<4I', data, node)
        _require(attribute >> 24 == 1 and lo <= hi <= size - start, 'invalid SARC member')
        name = _cstring(data, names + (attribute & 0xffffff) * 4, start)
        _require(name not in members, f'duplicate SARC member {name}')
        members[name] = (start + lo, start + hi, node)
    ranges = sorted((lo, hi) for lo, hi, _ in members.values())
    _require(all(a[1] <= b[0] for a, b in zip(ranges, ranges[1:])), 'overlapping SARC members')
    return members


def _replace_member(data, name, body, members):
    lo, hi, node = members[name]
    end = lo + len(body)
    _require(end >= hi and end <= len(data), 'replacement is outside the archive payload')
    ranges = sorted((a, b) for a, b, _ in members.values())
    gaps = [(a[1], b[0]) for a, b in zip(ranges, ranges[1:]) if a[1] < b[0]]
    # Consume only unused payload space.  Move an obstructing member into an
    # existing gap, preserving its full original address alignment and contents.
    # Vanilla needs one 448-byte animation moved to the 1008-byte pre-texture gap.
    # The SARC size therefore stays below the original ResourceSizeTable limit.
    obstructing = [(key, a, b, at) for key, (a, b, at) in members.items()
                   if key != name and a < end and b > lo]
    placements = []
    for key, a, b, at in sorted(obstructing, key=lambda item: item[2] - item[1], reverse=True):
        alignment = max(4, a & -a)
        available = []
        for i, (glo, ghi) in enumerate(gaps):
            aligned = (glo + alignment - 1) // alignment * alignment
            if aligned + b - a <= ghi and (aligned + b - a <= lo or aligned >= end):
                available.append((ghi - glo, i, aligned))
        _require(bool(available), f'archive has no aligned padding for {key}; cannot preserve its size limit')
        _, gap_index, destination = min(available)
        glo, ghi = gaps.pop(gap_index)
        if glo < destination:
            gaps.append((glo, destination))
        if destination + b - a < ghi:
            gaps.append((destination + b - a, ghi))
        placements.append((a, b, at, destination))
    out = bytearray(data)
    data_start = struct.unpack_from('<I', data, 12)[0]
    for a, b, at, destination in placements:
        out[destination:destination + b - a] = data[a:b]
        struct.pack_into('<II', out, at + 8, destination - data_start, destination - data_start + b - a)
    out[lo:end] = body
    struct.pack_into('<II', out, node + 8, lo - data_start, end - data_start)
    _sarc_members(out)
    return bytes(out)


def _sections(data):
    _require(len(data) >= 20 and data[:8] == b'FLYT\xff\xfe\x14\0', 'expected a little-endian BFLYT')
    _require(struct.unpack_from('<I', data, 8)[0] == 0x09000000, 'unsupported BFLYT version')
    _require(struct.unpack_from('<I', data, 12)[0] == len(data), 'invalid BFLYT size')
    pos, out = 20, []
    for _ in range(struct.unpack_from('<H', data, 16)[0]):
        _require(pos + 8 <= len(data), 'truncated BFLYT section')
        size = struct.unpack_from('<I', data, pos + 4)[0]
        _require(size >= 8 and size % 4 == 0 and pos + size <= len(data), 'invalid BFLYT section size')
        out.append(data[pos:pos + size])
        pos += size
    _require(pos == len(data), 'BFLYT section count does not cover its payload')
    return out


def _single(sections, magic, required=True):
    found = [s for s in sections if s[:4] == magic]
    _require(len(found) == 1 or (not required and not found), f'expected one {magic.decode()} section')
    return found[0] if found else None


def _pane_name(section):
    _require(len(section) >= 84, 'truncated pane')
    return _cstring(section, 12, 36)


def _panes(sections):
    out, parents, stack, last = {}, {}, [], None
    for index, section in enumerate(sections):
        if section[:4] in PANE_MAGICS:
            last = _pane_name(section)
            _require(last not in out, f'duplicate pane {last}')
            out[last] = index
            parents[last] = stack[-1] if stack else None
        elif section[:4] == b'pas1':
            _require(last is not None, 'child list has no parent pane')
            stack.append(last)
            last = None
        elif section[:4] == b'pae1':
            _require(bool(stack), 'unbalanced pane child list')
            stack.pop()
            last = None
    _require(not stack, 'unclosed pane child list')
    return out, parents


def _fonts(section):
    if section is None:
        return []
    _require(len(section) >= 12, 'truncated font table')
    count = struct.unpack_from('<H', section, 8)[0]
    _require(12 + count * 4 <= len(section), 'invalid font table')
    offsets = struct.unpack_from(f'<{count}I', section, 12)
    return [_cstring(section, 12 + offset, len(section)) for offset in offsets]


def _font_section(names):
    _require(len(names) <= 0xffff, 'too many fonts')
    out = bytearray(b'fnl1' + bytes(8 + len(names) * 4))
    struct.pack_into('<H', out, 8, len(names))
    for i, name in enumerate(names):
        struct.pack_into('<I', out, 12 + i * 4, len(out) - 12)
        out.extend(name.encode() + b'\0')
    out.extend(bytes(-len(out) % 4))
    struct.pack_into('<I', out, 4, len(out))
    return bytes(out)


def _materials(section):
    _require(len(section) >= 12, 'truncated material table')
    count = struct.unpack_from('<H', section, 8)[0]
    _require(12 + count * 4 <= len(section), 'invalid material table')
    offsets = list(struct.unpack_from(f'<{count}I', section, 12)) + [len(section)]
    _require(all(12 + count * 4 <= a <= b <= len(section) and b - a >= 44
                 for a, b in zip(offsets, offsets[1:])), 'invalid material offsets')
    return [section[a:b] for a, b in zip(offsets, offsets[1:])]


def _material_section(old, materials):
    _require(len(materials) <= 0xffff, 'too many materials')
    out = bytearray(old[:12]) + bytes(len(materials) * 4)
    struct.pack_into('<H', out, 8, len(materials))
    for i, material in enumerate(materials):
        struct.pack_into('<I', out, 12 + i * 4, len(out))
        out.extend(material)
    struct.pack_into('<I', out, 4, len(out))
    return bytes(out)


def _text_pane(template, material_index, font_index):
    _require(len(template) >= 168 and template[:4] == b'txt1', 'unsupported text-box resource')
    _require(struct.unpack_from('<I', template, 100)[0] == 168, 'unsupported inline text offset')
    out = bytearray(template[:168])
    out[8:12] = b'\x01\0\xff\0'  # Visible, centered pane; inherit the native parent alpha.
    out[12:36] = PANE.encode().ljust(24, b'\0')
    struct.pack_into('<6f', out, 44, 0.0, 19.0, 0.0, 0.0, 0.0, 0.0)
    struct.pack_into('<4f', out, 68, 1.0, 1.0, 320.0, 26.0)
    struct.pack_into('<4H', out, 84, TEXT_CAPACITY * 2, 2, material_index, font_index)
    out[92:94] = b'\0\0'  # Native center/center text position and automatic line alignment.
    struct.pack_into('<4f', out, 112, 0.6, 0.6, 0.0, 0.0)
    out.extend(bytes((TEXT_CAPACITY + 1) * 2))
    out.extend(bytes(-len(out) % 4))
    struct.pack_into('<I', out, 128, len(out))
    out.extend(b'@' + PANE.encode() + b'\0')
    out.extend(bytes(-len(out) % 4))
    struct.pack_into('<I', out, 4, len(out))
    return bytes(out)


def patch_enemy_hp_archive(data: bytes | bytearray) -> bytes:
    """Add the native HP text to a decompressed Common SARC; repeat calls are identical.

    Unsupported or conflicting layouts raise ValueError before changing anything.
    The input, including a mutable bytearray supplied by the caller, is untouched.
    """
    data = bytes(data)
    members = _sarc_members(data)
    _require(MEMBER in members and DONOR in members, 'Common archive is missing an enemy or companion layout')
    lo, hi, _ = members[MEMBER]
    dlo, dhi, _ = members[DONOR]
    layout, donor = data[lo:hi], data[dlo:dhi]
    sections, source = _sections(layout), _sections(donor)
    panes, parents = _panes(sections)
    source_panes, _ = _panes(source)
    _require(PARENT in panes and 'T_Message_00' in source_panes, 'missing native visibility group or donor text')
    template = source[source_panes['T_Message_00']]
    _require(template[:4] == b'txt1' and len(template) >= 168, 'donor is not a supported text box')
    donor_material, donor_font = struct.unpack_from('<HH', template, 88)
    fonts = _fonts(_single(source, b'fnl1'))
    materials = _materials(_single(source, b'mat1'))
    _require(donor_font < len(fonts) and fonts[donor_font] == FONT, 'donor does not use the native NormalS font')
    _require(donor_material < len(materials), 'invalid donor material index')
    material = bytearray(materials[donor_material])
    _require(len(material) == 44 and material[28:32] == bytes(4), 'donor material has unsupported external references')
    material[:28] = PANE.encode().ljust(28, b'\0')
    material = bytes(material)
    font_section = _single(sections, b'fnl1', required=False)
    fonts = _fonts(font_section)
    font_index = fonts.index(FONT) if FONT in fonts else len(fonts)
    material_section = _single(sections, b'mat1')
    materials = _materials(material_section)
    matching = [i for i, value in enumerate(materials) if value[:28].split(b'\0')[0] == PANE.encode()]
    _require(len(matching) <= 1, 'duplicate HP text material')
    material_index = matching[0] if matching else len(materials)
    text = _text_pane(template, material_index, font_index)
    if PANE in panes:
        _require(parents[PANE] == PARENT and sections[panes[PANE]] == text and
                 font_index < len(fonts) and matching and materials[material_index] == material,
                 'an incompatible HP text pane already exists')
        return data
    _require(not matching, 'an HP text material exists without its pane')
    if font_index == len(fonts):
        fonts.append(FONT)
        new_fonts = _font_section(fonts)
        if font_section:
            sections[sections.index(font_section)] = new_fonts
        else:
            sections.insert(sections.index(material_section), new_fonts)
    sections[sections.index(material_section)] = _material_section(material_section, materials + [material])
    panes, _ = _panes(sections)
    insertion = panes[PARENT] + 1
    if sections[insertion][:4] == b'pas1':
        depth = 1
        insertion += 1
        while depth:
            _require(insertion < len(sections), 'unclosed visibility group')
            depth += (sections[insertion][:4] == b'pas1') - (sections[insertion][:4] == b'pae1')
            if depth:
                insertion += 1
        sections.insert(insertion, text)
    else:
        sections[insertion:insertion] = [b'pas1\x08\0\0\0', text, b'pae1\x08\0\0\0']
    head = bytearray(layout[:20])
    body = b''.join(sections)
    struct.pack_into('<I', head, 12, 20 + len(body))
    struct.pack_into('<H', head, 16, len(sections))
    result = bytes(head) + body
    _sections(result)
    _panes(sections)
    return _replace_member(data, MEMBER, result, members)
