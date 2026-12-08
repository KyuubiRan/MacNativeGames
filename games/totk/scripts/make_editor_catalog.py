#!/usr/bin/env python3
"""Build the Mac 1.4.3 editor catalog and thumbnails from a verified local RomFS."""
import argparse
import ctypes
import hashlib
import itertools
import json
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import zlib

import compression.zstd as zstd

from make_mod_manifest import read_index
from make_romfs_patches import romfs_dictionaries, sarc_members


ROOT = Path(__file__).resolve().parents[1]
VERSION = 'v143'
SCHEMA = 1
CATALOG = 'catalog.json'
MANIFEST = 'manifest.json'
THUMBNAIL_SIZE = 96
ACTOR = re.compile(r'[A-Za-z0-9_]{1,95}')
MALS = re.compile(r'Mals/([A-Z]{2}[a-z]{2})\.Product\.142\.sarc\.zs')
TEX = ROOT / 'third_party/d2r_gfx/gfx/tex'
DECODER_SOURCES = (TEX / 'nvn_deswizzle.c', TEX.parent / 'nvn/nvn_tex.c')

# GameEditorCategory in runtime/common/game_editors.h.
CATEGORIES = dict(Weapon=0, Bow=1, Arrow=2, Shield=3, Armor=4, Material=5,
                  Food=6, SpecialParts=7, KeyItem=8, SpecialPower=8)
PROTECTED = {'Obj_AutoBuilder', 'Obj_OneTouchBond', 'Obj_ReverseRecorder', 'Obj_Tooreroof',
             'Obj_UltraHand', 'Obj_Camera', 'Obj_DRStone_Get', 'Obj_Album', 'Parasail'}
MASTER_SWORD = 'Weapon_Sword_070'
# Original SetPouchAndStatusForOpeningField gives this actor its own icon but no localized pouch name.
PROLOGUE_SWORD = 'Weapon_Sword_077'
PROLOGUE_SUFFIX = {'CNzh': '（开场版）', 'TWzh': '（開場版）', 'JPja': '（プロローグ）', 'KRko': ' (프롤로그)',
                   'EUde': ' (Prolog)', 'EUes': ' (prólogo)', 'USes': ' (prólogo)', 'EUfr': ' (prologue)',
                   'USfr': ' (prologue)', 'EUit': ' (prologo)', 'EUnl': ' (proloog)', 'EUru': ' (пролог)',
                   'USpt': ' (prólogo)'}
# These acquisitions are outside the inventory editor's native routes.
# SmallKey uses the separate shrine-scoped GameData operation.
NON_POUCH_DEALS = {'NotPushToPouch', 'HeartContainer', 'StaminaContainer', 'EnergyContainer',
                   'ZonauBattery', 'DailyChallenge', 'ItemBox', 'MasterSword', 'BrokenMasterSword'}
# Native effect enum, main+0x364eb78, for timed food and elixir effects with shipped names.
BUFF_IDS = dict(ResistHot=1, ResistBurn=2, ResistCold=3, ResistElectric=4, SwimSpeedUp=8,
                AttackUp=14, AttackUpCold=15, AttackUpHot=16, AttackUpThunderstorm=17,
                QuietnessUp=20, DefenseUp=26, AllSpeed=27, MiasmaGuard=28, NotSlippy=41, LightEmission=43)
MODIFIER_MESSAGES = ('AttackUpWeapon', 'AttackUpWeaponPlus', 'AttackUpBow', 'AttackUpBowPlus',
                     'ToughnessUp', 'ToughnessUpPlus', 'FinishBlow', 'LongThrow', 'RapidShot',
                     'SpreadShot5', 'GuardUp', 'GuardUpPlus')
NO_BUFF_NAMES = {'CNzh': '无', 'TWzh': '無', 'JPja': 'なし', 'KRko': '없음', 'USen': 'None', 'EUen': 'None',
                 'EUde': 'Keiner', 'EUfr': 'Aucun', 'USfr': 'Aucun', 'EUes': 'Ninguno', 'USes': 'Ninguno',
                 'EUit': 'Nessuno', 'EUnl': 'Geen', 'EUru': 'Нет', 'USpt': 'Nenhum'}


class Sources:
    def __init__(self, index: Path, image):
        self.files = read_index(index)
        self.image = image
        self.dictionaries = romfs_dictionaries(self.raw('Pack/ZsDic.pack.zs'))

    def raw(self, path):
        offset, size = self.files[path]
        self.image.seek(offset)
        data = self.image.read(size)
        if len(data) != size:
            raise ValueError(f'{path}: incomplete RomFS file')
        return data

    def read(self, path):
        data = self.raw(path)
        if not path.endswith('.zs'):
            return data
        info = zstd.get_frame_info(data)
        dictionary = self.dictionaries[info.dictionary_id] if info.dictionary_id else None
        return zstd.decompress(data, zstd_dict=dictionary)

    def table(self, name):
        return byml(self.read(f'RSDB/{name}.Product.143.rstbl.byml.zs'))


def byml(data):
    """The little-endian BYML node types used by v143's RSDB and cooking tables."""
    if data[:2] != b'YB':
        raise ValueError('expected little-endian BYML')
    keys_at, values_at, root_at = struct.unpack_from('<III', data, 4)

    def strings(at):
        if not at:
            return ()
        count = u32(data, at) >> 8
        if data[at] != 0xc2:
            raise ValueError('invalid BYML string table')
        offsets = struct.unpack_from(f'<{count}I', data, at + 4)
        return [data[at + n:data.index(0, at + n)].decode('utf-8') for n in offsets]

    keys, values = strings(keys_at), strings(values_at)

    def value(tag, at):
        num = u32(data, at)
        if tag == 0xa0:
            return values[num]
        if tag == 0xa1:
            size = u32(data, num)
            end = num + 4 + size
            if end > len(data):
                raise ValueError('incomplete BYML binary data')
            return data[num + 4:end]
        if tag in (0xc0, 0xc1):
            return node(num)
        if tag == 0xd0:
            return bool(num)
        if tag in (0xd1, 0xd2, 0xd4, 0xd5, 0xd6):
            formats = {0xd1: 'i', 0xd2: 'f', 0xd4: 'q', 0xd5: 'Q', 0xd6: 'd'}
            return struct.unpack_from('<' + formats[tag], data, at if tag < 0xd4 else num)[0]
        if tag == 0xd3:
            return num
        if tag == 0xff:
            return None
        raise ValueError(f'unsupported BYML field type {tag:#x}')

    def node(at):
        tag = data[at]
        count = u32(data, at) >> 8
        if tag == 0xc0:
            types = at + 4
            first = types + ((count + 3) & ~3)
            return [value(data[types + i], first + i * 4) for i in range(count)]
        if tag == 0xc1:
            out = {}
            for i in range(at + 4, at + 4 + 8 * count, 8):
                key = u32(data, i)
                out[keys[key & 0xffffff]] = value(key >> 24, i + 4)
            return out
        raise ValueError(f'unsupported BYML node {tag:#x}')

    return node(root_at)


def u32(data, at):
    return struct.unpack_from('<I', data, at)[0]


def u64(data, at):
    return struct.unpack_from('<Q', data, at)[0]


def messages(data):
    """MSBT label -> plain text. Discard dynamic fields and in-game display control codes."""
    if data[:10] != b'MsgStdBn\xff\xfe' or data[12] != 1:
        raise ValueError('expected little-endian UTF-16 MSBT')
    at, chunks = 32, {}
    for _ in range(struct.unpack_from('<H', data, 14)[0]):
        end = at + 16 + u32(data, at + 4)
        if end > len(data):
            raise ValueError('incomplete MSBT section')
        chunks[data[at:at + 4]] = data[at + 16:end]
        at = (end + 15) & ~15
    labels, texts = chunks[b'LBL1'], chunks[b'TXT2']
    offsets = struct.unpack_from(f'<{u32(texts, 0)}I', texts, 4)
    starts = sorted(set(offsets))
    bounds = dict(zip(starts, starts[1:] + [len(texts)]))

    def plain(text):
        at, clean = offsets[text], bytearray()
        end = bounds[at]
        while at + 2 <= end:
            char = struct.unpack_from('<H', texts, at)[0]
            if not char:
                return ' '.join(clean.decode('utf-16-le').split())
            if char == 0xe:
                size = struct.unpack_from('<H', texts, at + 6)[0]
                at += 8 + size
            elif char == 0xf:
                at += 6
            else:
                clean.extend(texts[at:at + 2])
                at += 2
        raise ValueError('unterminated MSBT string')

    out = {}
    for i in range(u32(labels, 0)):
        count, at = struct.unpack_from('<II', labels, 4 + 8 * i)
        for _ in range(count):
            size = labels[at]
            end = at + 1 + size
            key = labels[at + 1:end].decode('utf-8')
            # Names and Buff labels are enough. Descriptions include script markup not shown by the editor.
            if not key.endswith('_Caption'):
                out[key] = plain(u32(labels, end))
            at = end + 4
    return out


def localized(sources):
    paths = {'pouch': 'ActorMsg/PouchContent.msbt', 'attachment': 'ActorMsg/Attachment.msbt',
             'common': 'StaticMsg/AttachmentCommonName.msbt', 'draft': 'ActorMsg/AutoBuilderDraft.msbt',
             'pictureBook': 'ActorMsg/PictureBook.msbt', 'buff': 'StaticMsg/Buff.msbt'}
    result = {}
    for path in sorted(sources.files):
        match = MALS.fullmatch(path)
        if match:
            archive = sources.read(path)
            members = sarc_members(archive)
            result[match[1]] = {key: messages(archive[slice(*members[name])]) for key, name in paths.items()}
    if not {'CNzh', 'USen'} <= result.keys():
        raise ValueError('v143 language archives not found')
    return result


def actor_id(ref):
    name = ref.rsplit('/', 1)[-1].split('.', 1)[0]
    return name if ACTOR.fullmatch(name) else None


def name_for(lang, actor, row):
    key = actor + '_Name'
    if actor == MASTER_SWORD:
        # Russian pouch name is a grammatical control tag. The compendium has the plain nominative.
        return lang['pouch'].get(key) or lang['pictureBook'].get(key)
    if row.get('DraftContent'):
        return lang['draft'].get(key) or lang['pouch'].get(key)
    target = actor_id(row.get('TreasureMapContent', ''))
    if target:
        base = lang['pouch'].get('Obj_TreasureMap_00_Name')
        treasure = lang['pouch'].get(target + '_Name')
        if base and treasure:
            return f'{base} · {treasure}'
    base = row.get('FakeActorName')
    if not base and row.get('ArmorHeadSwapActor'):
        base = actor_id(row['ArmorHeadSwapActor'])
    if not base and row.get('ReadyMadeCookRawMaterials'):
        meal = re.match(r'Item_Cook_[A-Z]_[0-9]{2}', actor)
        base = meal[0] if meal else None
    return lang['pouch'].get(key) or lang['pouch'].get((base or '') + '_Name')


def armor_ranks(pouch):
    """Walk each original enhancement chain in both directions and preserve the actor's variant."""
    variants = {}
    for actor, row in pouch.items():
        if row.get('PouchCategory') != 'Armor' or row.get('ArmorRank') != 1:
            continue
        family = [actor]
        while len(family) < 5:
            nxt = actor_id(pouch[family[-1]].get('ArmorNextRankActor', ''))
            if nxt not in pouch or pouch[nxt].get('ArmorRank') != len(family) + 1:
                break
            family.append(nxt)
        if actor.endswith('_B'):
            swapped = [actor_id(pouch[a].get('ArmorHeadSwapActor', '')) for a in family[1:]]
            if all(a in pouch and a.endswith('_B') for a in swapped):
                family[1:] = swapped
        ranks = family + [None] * (5 - len(family))
        for member in family:
            # Prefer an item's own style to an edge that points into another style's chain.
            if member not in variants or bool(member.endswith('_B')) == bool(actor.endswith('_B')):
                variants[member] = ranks
    return variants


def cook_tags(table, wanted):
    """Tag.Product.143 has a row-major actor x tag bitmap and split actor paths."""
    paths, tags, bits = table['PathList'], table['TagList'], table['BitTable']
    if len(paths) % 3 or len(bits) != (len(paths) // 3 * len(tags) + 7) // 8:
        raise ValueError('unexpected v143 actor-tag bitmap')
    indices = {i: tag for i, tag in enumerate(tags) if tag in wanted}
    result = {tag: set() for tag in wanted}
    for row, actor in enumerate(paths[1::3]):
        for i, tag in indices.items():
            at = row * len(tags) + i
            if bits[at // 8] & (1 << (at % 8)):
                result[tag].add(actor)
    return result


def recipe_templates(cooking, tags, pouch, localized_names):
    """Find simple original recipes, respecting the earlier matching rows in the recipe table."""
    exact, general = cooking['SingleRecipeList'], cooking['RecipeList']
    wanted = {t['Name'] for r in (*exact, *general) for m in r['MaterialList']
              for t in m['TargetList'] if t['Type'] == 'Tag'}
    tags = cook_tags(tags, wanted)

    def conditions(recipe):
        return [set().union(*(tags[t['Name']] if t['Type'] == 'Tag' else {t['Name']}
                              for t in slot['TargetList'])) for slot in recipe['MaterialList']]

    def matches(slots, ingredients):
        if not slots:
            return True
        return any(a in slots[0] and matches(slots[1:], (*ingredients[:i], *ingredients[i + 1:]))
                   for i, a in enumerate(ingredients))

    def sort_material(actor):
        row = pouch.get(actor, {})
        return (actor not in localized_names, row.get('CureEffectType', 'None') != 'None', actor)

    singles = [(recipe['ResultActorName'], conditions(recipe)) for recipe in exact]
    multiple = [(recipe['ResultActorName'], conditions(recipe)) for recipe in general]
    templates = {}
    for result, slots in sorted((*singles, *multiple), key=lambda row: len(row[1])):
        if result in templates:
            continue
        choices = [sorted(slot & pouch.keys(), key=sort_material)[:12] for slot in slots]
        for inputs in itertools.islice(itertools.product(*choices), 2048):
            possible = (*singles, *multiple) if len(inputs) == 1 else multiple
            selected = next((actor for actor, needs in possible if matches(needs, inputs)), None)
            if selected == result:
                templates[result] = list(inputs)
                break
    return templates


def protected_item(actor, category):
    return (category == 'SpecialPower' or actor in PROTECTED or
            actor.startswith(('Obj_SageSoul_', 'Obj_SageSoulPlus_')))


def icon_path(actor):
    return f'UI/Tex/Icon/{actor}.bntx.zs'


def item_entries(sources, pouch, names, recipes):
    variants = armor_ranks(pouch)
    entries = []
    for actor, row in sorted(pouch.items()):
        category = row.get('PouchCategory')
        if category not in CATEGORIES or not ACTOR.fullmatch(actor):
            continue
        labels = {lang: label for lang, tables in names.items() if (label := name_for(tables, actor, row))}
        if actor == PROLOGUE_SWORD:
            labels = {lang: title + PROLOGUE_SUFFIX.get(lang, ' (Prologue)') for lang, tables in names.items()
                      if (title := name_for(tables, MASTER_SWORD, pouch[MASTER_SWORD]))}
        stockable = bool(row.get('PouchStockable'))
        protected = protected_item(actor, category)
        deal = row['PouchSpecialDeal']
        is_variant = category == 'Armor' and (row.get('ArmorRank', 1) != 1 or actor.endswith('_B')
                                               or row.get('FakeActorName'))
        native_add = deal not in NON_POUCH_DEALS or (actor == MASTER_SWORD and deal == 'MasterSword')
        addable = bool(labels) and native_add and not (protected or row.get('BundleActor') or is_variant)
        if category == 'Arrow':
            addable = actor == 'NormalArrow'
        if category == 'SpecialParts':
            addable &= bool(row.get('CapsuleContent'))
        icon = actor_id(row.get('FakeActorName', '')) or actor
        if actor.endswith('_B') and icon_path(icon) not in sources.files and row.get('ArmorHeadSwapActor'):
            icon = actor_id(row['ArmorHeadSwapActor']) or icon
        if row.get('DraftContent') and icon_path(icon) not in sources.files:
            icon = 'Obj_AutoBuilderDraftAssassin_00' if 'DraftAssassin' in actor else 'Obj_AutoBuilderDraft_00'
        if row.get('TreasureMapContent') and icon_path(icon) not in sources.files:
            icon = 'Obj_TreasureMap_00'
        item = dict(actor=actor, category=CATEGORIES[category], stockable=stockable, addable=addable,
                    protected=protected, names=labels, icon=None, specialDeal=deal)
        if actor == PROLOGUE_SWORD:
            item['aliases'] = ['MSG', 'MsgNotFound']
        if icon_path(icon) in sources.files:
            item['icon'] = f'icons/{icon}.png'
        if actor in variants:
            item['variants'] = variants[actor]
        if category == 'Food' and not stockable:
            ready = [part for ref in row.get('ReadyMadeCookRawMaterials', []) if (part := actor_id(ref))]
            ingredients = ready or recipes.get(actor, [])
            if ingredients:
                item['ingredients'] = ingredients
            if ready:
                item['readyMade'] = True
                for lang, label in labels.items():
                    materials = [name_for(names[lang], part, pouch.get(part, {})) for part in dict.fromkeys(ready)]
                    if all(materials):
                        labels[lang] = f'{label} · {" + ".join(materials)}'
            # Ready-made actors use the native initializer and carry their backing ingredient list as well.
            item['addable'] &= 1 <= len(ingredients) <= 5 and all(part in pouch for part in ingredients)
        entries.append(item)
    return entries


def bgyml_path(ref):
    ref = ref.removeprefix('?').removeprefix('Work/')
    return ref.removesuffix('.gyml') + '.bgyml' if ref.endswith('.gyml') else ref


def attachment_params(sources, actor):
    pack = f'Pack/Actor/{actor}.pack.zs'
    if pack not in sources.files:
        return []
    data = sources.read(pack)
    entries = sarc_members(data)

    def chain(ref):
        seen = set()
        while ref and ref in entries and ref not in seen:
            seen.add(ref)
            node = byml(data[slice(*entries[ref])])
            yield node
            ref = bgyml_path(node.get('$parent', ''))

    for item in chain(f'Actor/{actor}.engine__actor__ActorParam.bgyml'):
        ref = item.get('Components', {}).get('AttachmentRef')
        if ref:
            return list(chain(bgyml_path(ref)))
    return []


def attachment_entries(sources, rows, pouch, names):
    entries = []
    for row in sorted(rows, key=lambda x: x['__RowId']):
        actor = row['__RowId']
        if not ACTOR.fullmatch(actor):
            continue
        weapon = all(row.get('AttachmentBindBone' + kind) for kind in ('Sword', 'Spear', 'LargeSword'))
        if not weapon:
            continue
        params = attachment_params(sources, actor)
        shield_params = [p['AttachParamShield'] for p in params if 'AttachParamShield' in p]
        shield = bool(shield_params) and next((v['IsValid'] for v in shield_params if 'IsValid' in v), True)
        capsule = actor_id(row.get('PushToPouchSpecialParts', ''))
        common = row.get('AttachmentCommonName', '')

        def label(tables):
            text, shared = tables['attachment'], tables['common']
            return (name_for(tables, capsule or actor, pouch.get(capsule or actor, {})) or
                    text.get(actor + '_Name') or shared.get(common + '_Name') or
                    text.get(actor + '_Adjective') or shared.get(common + '_Adjective'))

        labels = {lang: text for lang, tables in names.items() if (text := label(tables))}
        icon = capsule or actor
        entries.append(dict(actor=actor, names=labels, weapon=weapon, shield=shield,
                            icon=f'icons/{icon}.png' if icon_path(icon) in sources.files else None))
    return entries


def buff_entries(cooking, localized_names):
    buffs = [dict(type=0, min=0, max=0, names=NO_BUFF_NAMES)]
    for effect in cooking['SystemData']['EffectList']:
        name = effect['Name']
        kind = BUFF_IDS.get(name)
        if kind:
            labels = {lang: tables['buff'][name] for lang, tables in localized_names.items()
                      if name in tables['buff']}
            buffs.append(dict(type=kind, min=effect['MinLv'], max=effect['MaxLv'], names=labels))
    return sorted(buffs, key=lambda x: x['type'])


# Decode the ASTC icon through Metal after undoing the original Tegra block layout.
DECODER = r"""
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "nvn_deswizzle.h"

int decode_editor_icon(const uint8_t *src, size_t length, unsigned side, unsigned tile,
                       unsigned thumb, uint8_t *pixels) {
    static id<MTLDevice> device;
    static id<MTLCommandQueue> queue;
    static id<MTLComputePipelineState> pipeline;
    @autoreleasepool {
        if (!pipeline) {
            device = MTLCreateSystemDefaultDevice();
            queue = [device newCommandQueue];
            NSError *error = nil;
            id<MTLLibrary> lib = [device newLibraryWithSource:
                @"#include <metal_stdlib>\nusing namespace metal;\n"
                "kernel void rgba(texture2d<float> src [[texture(0)]], device uchar4 *dst [[buffer(0)]],"
                " constant uint &w [[buffer(1)]], uint2 p [[thread_position_in_grid]]) {"
                " constexpr sampler s(coord::normalized, address::clamp_to_edge, filter::linear);"
                " float4 rgba=src.sample(s,(float2(p)+0.5)/float(w));"
                " dst[p.y*w+p.x]=uchar4(round(clamp(rgba,0.0,1.0)*255.0)); }" options:nil error:&error];
            if (lib) pipeline = [device newComputePipelineStateWithFunction:[lib newFunctionWithName:@"rgba"] error:&error];
            if (!queue || !pipeline) {
                fprintf(stderr, "Metal icon decoder: %s\n", error.localizedDescription.UTF8String ?: "Metal device unavailable");
                return -1;
            }
        }
        nvn_texdesc layout = {.format=0x79,.target=1,.width=side,.height=side,.depth=1,.levels=1,.pkg_block_h=(int)tile+1};
        uint32_t row, rows, slices, block;
        uint64_t base;
        unsigned bh, bd;
        if (nvn_deswizzle_geom(&layout,0,0,&row,&rows,&slices,&base,&bh,&bd,&block)) return -1;
        if (base+nvn_bl_offset(row-block,rows-1,0,row,rows,bh,bd)+block>length) return -1;
        uint8_t *linear = malloc((size_t)row*rows);
        if (!linear) return -1;
        int status = nvn_deswizzle(&layout,0,0,src,linear,row);
        // Preserve the encoded sRGB values for the PNG's sRGB chunk.
        MTLTextureDescriptor *desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatASTC_4x4_LDR
                                                                                      width:side height:side mipmapped:NO];
        id<MTLTexture> texture = [device newTextureWithDescriptor:desc];
        if (!status && texture) [texture replaceRegion:MTLRegionMake2D(0,0,side,side) mipmapLevel:0 withBytes:linear bytesPerRow:row];
        free(linear);
        if (status || !texture) return -1;
        size_t bytes = (size_t)thumb*thumb*4;
        id<MTLBuffer> output = [device newBufferWithLength:bytes options:MTLResourceStorageModeShared];
        id<MTLCommandBuffer> commands = [queue commandBuffer];
        id<MTLComputeCommandEncoder> compute = [commands computeCommandEncoder];
        if (!output || !compute) return -1;
        [compute setComputePipelineState:pipeline];
        [compute setTexture:texture atIndex:0];
        [compute setBuffer:output offset:0 atIndex:0];
        [compute setBytes:&thumb length:sizeof thumb atIndex:1];
        [compute dispatchThreads:MTLSizeMake(thumb,thumb,1) threadsPerThreadgroup:MTLSizeMake(8,8,1)];
        [compute endEncoding];
        [commands commit];
        [commands waitUntilCompleted];
        if (commands.status != MTLCommandBufferStatusCompleted) return -1;
        memcpy(pixels,output.contents,bytes);
        return 0;
    }
}
"""


def decoder(work):
    library = work / 'decode-editor-icon.dylib'
    subprocess.run(['xcrun', 'clang', '-std=c11', '-O2', '-dynamiclib', '-fobjc-arc', '-I', str(TEX),
                    *map(str, DECODER_SOURCES), '-framework', 'Foundation', '-framework', 'Metal',
                    '-x', 'objective-c', '-', '-o', str(library)],
                   input=DECODER, text=True, check=True)
    decode = ctypes.CDLL(str(library)).decode_editor_icon
    decode.argtypes = (ctypes.c_char_p, ctypes.c_size_t, ctypes.c_uint, ctypes.c_uint, ctypes.c_uint, ctypes.c_void_p)
    decode.restype = ctypes.c_int
    return decode


def png_chunk(tag, data):
    return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data))


def thumbnail(data, decode):
    if data[:8] != b'BNTX\0\0\0\0' or data[32:36] != b'NX  ' or u32(data, 36) != 1:
        raise ValueError('expected a single game icon texture')
    texture = u64(data, u64(data, 40))
    size, height, depth, layers = struct.unpack_from('<IIII', data, texture + 0x24)
    mips = struct.unpack_from('<H', data, texture + 0x16)[0]
    if (data[texture:texture + 4] != b'BRTI' or u32(data, texture + 0x1c) != 0x2d06 or
            size != height or not THUMBNAIL_SIZE <= size <= 512 or mips != 1 or
            depth != 1 or layers != 1 or data[texture + 0x58:texture + 0x5c] != bytes([2, 3, 4, 5])):
        raise ValueError('unsupported v143 ASTC icon layout')
    start = u64(data, u64(data, texture + 0x70))
    size_on_disk = u32(data, texture + 0x50)
    tile = u32(data, texture + 0x34) & 7
    if start + size_on_disk > len(data):
        raise ValueError('truncated ASTC icon data')
    side = THUMBNAIL_SIZE
    pixels = ctypes.create_string_buffer(side * side * 4)
    if decode(data[start:start + size_on_disk], size_on_disk, size, tile, side, pixels):
        raise ValueError('could not decode the v143 icon')
    rgba = pixels.raw
    row = side * 4
    scanlines = b''.join(b'\0' + rgba[i:i + row] for i in range(0, len(rgba), row))
    header = struct.pack('>IIBBBBB', side, side, 8, 6, 0, 0, 0)
    return (b'\x89PNG\r\n\x1a\n' + png_chunk(b'IHDR', header) + png_chunk(b'sRGB', b'\0') +
            png_chunk(b'IDAT', zlib.compress(scanlines, level=6)) + png_chunk(b'IEND', b''))


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def fingerprint(index, original):
    sources = [Path(__file__), *DECODER_SOURCES, TEX / 'nvn_deswizzle.h', TEX.parent / 'nvn/nvn_tex.h']
    return dict(romfs=original['sha256'], index=sha256(index.read_bytes()),
                generator=sha256(b''.join(hashlib.sha256(p.read_bytes()).digest() for p in sources)))


def catalog_status(output, source):
    """An interrupted or altered local cache is rebuilt before use."""
    try:
        manifest = json.loads((output / MANIFEST).read_text())
        raw = (output / CATALOG).read_bytes()
        catalog = json.loads(raw)
        icons = {row['icon'] for group in ('items', 'attachments') for row in catalog[group] if row['icon']}
        if (catalog['schema'] != SCHEMA or catalog['version'] != VERSION or catalog['source'] != source or
                manifest['catalog'] != sha256(raw) or icons != manifest['icons'].keys()):
            return None
        for path, digest in manifest['icons'].items():
            if not re.fullmatch(r'icons/[A-Za-z0-9_]{1,95}\.png', path) or sha256((output / path).read_bytes()) != digest:
                return None
        return catalog
    except (OSError, ValueError, KeyError, TypeError):
        return None


def prepare(index, image_path, output):
    original = json.loads((ROOT / 'assets/expected-v1.4.3.json').read_text())['romfs']
    if image_path.stat().st_size != original['size']:
        raise ValueError('the editor catalog requires the 1.4.3 merged RomFS')
    source = fingerprint(index, original)
    cached = catalog_status(output, source)
    if cached is not None:
        print(f'editor catalog current ({len(cached["items"])} items, {len(cached["attachments"])} attachments)')
        return
    with image_path.open('rb') as image:
        sources = Sources(index, image)
        pouch = {row['__RowId']: row for row in sources.table('PouchActorInfo')}
        names = localized(sources)
        cooking = byml(sources.read('Cooking/CookingTable.game__cooking__Table.bgyml'))
        materials = {actor for actor in pouch if actor + '_Name' in names['USen']['pouch']}
        recipes = recipe_templates(cooking, sources.table('Tag'), pouch, materials)
        items = item_entries(sources, pouch, names, recipes)
        attachments = attachment_entries(sources, sources.table('AttachmentActorInfo'), pouch, names)
        buffs = buff_entries(cooking, names)
        modifiers = {key: {'names': {lang: texts['buff'][key] for lang, texts in names.items() if key in texts['buff']}}
                     for key in MODIFIER_MESSAGES}
        catalog = dict(schema=SCHEMA, version=VERSION, source=source, items=items, attachments=attachments,
                       buffs=buffs, modifiers=modifiers)
        raw = json.dumps(catalog, ensure_ascii=False, separators=(',', ':')).encode()
        icons = sorted({row['icon'] for row in (*items, *attachments) if row['icon']})
        output.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='.catalog-', dir=output) as temp:
            staged = Path(temp)
            (staged / 'icons').mkdir()
            (output / 'icons').mkdir(exist_ok=True)
            decode = decoder(staged)
            hashes = {}
            for path in icons:
                actor = Path(path).stem
                icon = thumbnail(sources.read(icon_path(actor)), decode)
                hashes[path] = sha256(icon)
                (staged / path).write_bytes(icon)
            (staged / CATALOG).write_bytes(raw)
            (staged / MANIFEST).write_text(json.dumps(dict(catalog=sha256(raw), icons=hashes), separators=(',', ':')))
            for path in (*icons, CATALOG, MANIFEST):
                (staged / path).replace(output / path)
    print(f'editor catalog built ({len(items)} items, {len(attachments)} attachments, {len(icons)} thumbnails)')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--index', required=True, type=Path, help='verified runtime-index.bin')
    parser.add_argument('--romfs', required=True, type=Path, help='verified merged 1.4.3 romfs.bin')
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    try:
        prepare(args.index, args.romfs, args.output)
    except (AssertionError, OSError, KeyError, ValueError, struct.error, zstd.ZstdError, subprocess.CalledProcessError) as error:
        parser.exit(1, f'editor catalog: {error}\n')


if __name__ == '__main__':
    main()
