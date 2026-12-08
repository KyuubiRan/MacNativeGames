#!/usr/bin/env python3
"""Build the 1.4.3 ESP catalog locally from the installed game's RomFS."""
import argparse
import hashlib
import json
import math
import re
import struct
import tempfile
from collections import defaultdict
from pathlib import Path

import bench_locations
import make_editor_catalog
from make_editor_catalog import ACTOR, ROOT, Sources, actor_id, messages, sarc_members


VERSION = 1
FIELDS = {'MainField': 'surface', 'MinusField': 'depths'}
PLACEMENT_SUFFIX = '.bcett.byml.zs'
# Native PlacementMotion_MotionType enum: Default, SoftFixed, Buried, FixedBuried, FixedOwned.
BURIED_PLACEMENT_MOTIONS = (2, 3)
DOG_TREASURE_REFERENCES = tuple(f'InstanceID_{index}' for index in range(5))
DUNGEON_SCENE = re.compile(r'(Dungeon\d{3}|LargeDungeon[A-Za-z]+)_(?:Static|Dynamic)$')
BOSS = re.compile(
    r'Enemy_(?:Giant_(?:Junior|Middle|Senior|Bone)(?:_AllDay|_KeyCrystal)?'
    r'|Golem_(?:Junior|Middle|Senior|Fire|Ice|Fort_A)(?:_Wander|_KeyCrystal)?'
    r'|Sandworm|Mogurudo_(?:Junior|Middle|Senior)|Drake_(?:Mix|Fire|Ice|Electric)'
    r'|Zonau_BlockMaster_(?:Junior|Middle|Senior)(?:_KeyCrystal)?)$'
)
RESOURCE = re.compile(r'^(?:Item_(?:Fruit|Mushroom|PlantGet|InsectGet)_|Obj_Mineral_)')
BUBBULFROG = 'Enemy_CaveMaster_000'
OPENING_FLUX_CONSTRUCT = 'Enemy_Zonau_BlockMaster_Junior_Beginning'
LIVE_BOSS = re.compile(
    r'Enemy_(?:DungeonBoss_(?:Gerudo|Goron|Rito|Zonau|Zora)(?:_Underground|_Uncleared)?'
    r'|Assassin_Senior|MiddleBoss_Goron|PhantomGanon'
    r'|Ganondorf(?:_Miasma)?|Dragon_Darkness)$'
)
DRAGONS = {'Enemy_Dragon_Light_001', 'Enemy_Dragon_Fire', 'Enemy_Dragon_Ice', 'Enemy_Dragon_Electric'}
PLANT = re.compile(
    r'^(?:Item_(?:Fruit|Mushroom(?:Get)?|Plant(?:Get)?)_|LightBall_(?:Large|Small)'
    r'|(?:Bomb|Confusion|Electrical|Fire|Ice|Light|Smoke|Water)Fruit|SmokeFuit_Static|FldObj_Pinecone_)'
)
LABEL_VARIANT = re.compile(
    r'_(?:KeyCrystal|Underground|Wander|AllDay|AlwaysRespawn|Head|Eye|LongSight'
    r'|Lookout_Cliff|ForFirstSmallDungeon|Beginning)$'
)
ACTOR_MESSAGES = ('ActorMsg/PictureBook.msbt', 'ActorMsg/PouchContent.msbt', 'ActorMsg/Boss.msbt',
                  'ActorMsg/Npc.msbt', 'ActorMsg/CharaDirectory.msbt')
# The native HiddenKorokHideType enum, in ordinal order. An omitted HideType is LiftUpRock.
KOROK_TYPES = (
    ('lift_rock', '搬开石头', 'Lift a rock'),
    ('leaf_effect', '调查闪光', 'Examine sparkling leaves'),
    ('dive', '跳水', 'Dive'),
    ('flower', '追踪花朵', 'Follow flowers'),
    ('timed_ring', '限时到达圆环', 'Reach the timed ring'),
    ('invisible', '捕捉隐形克洛格', 'Catch an invisible Korok'),
    ('missing_rock', '补齐石阵', 'Complete the stone pattern'),
    ('offering', '供奉物品', 'Place an offering'),
    ('pinwheel_target', '风车射靶', 'Shoot the pinwheel targets'),
    ('hidden_target', '射中隐藏目标', 'Shoot the hidden target'),
    ('pot', '打碎罐子', 'Break the pot'),
    ('air_jump', '跳到目标方块', 'Jump to the target block'),
    ('statue_roof', '为石像补屋顶', 'Repair the statue roof'),
    ('repair_building', '修补建筑', 'Repair a building'),
    ('escape_flower', '追赶逃走的花', 'Chase an escaping flower'),
    ('silhouette', '拼合方块', 'Complete the block sculpture'),
    ('snowball_offering', '放置雪球', 'Place a snowball'),
    ('catch', '捕捉', 'Catch challenge'),
    ('stick_wall', '贴到目标墙面', 'Attach to the wall'),
    ('catch_seed', '接住种子', 'Catch a seed'),
    ('plug', '拔出塞子', 'Pull a plug'),
    ('compass', '罗盘挑战', 'Compass challenge'),
    ('statue', '石像挑战', 'Statue challenge'),
    ('ascend', '通天术穿过标记', 'Ascend through the marker'),
    ('return_rock', '把石头放回原位', 'Return the rock'),
    ('bell', '敲响铃铛', 'Ring a bell'),
    ('fire', '点火', 'Light a fire'),
)
KOROK_EXTRA_TYPES = (
    ('carry', '运送同伴', 'Reunite two Koroks'),
    ('other', '其他谜题', 'Other puzzle'),
)
# These are the interactable members of each challenge's native actor group.
KOROK_TRIGGER_ACTORS = {
    'air_jump': 'FldObj_KorokStartingBlock_A_01',
    'catch': 'FldObj_KorokStartingBlock_A_01',
    'timed_ring': 'FldObj_KorokStartingBlock_A_01',
    'pinwheel_target': 'FldObj_KorokPinwheel_A_01',
    'hidden_target': 'FldObj_KorokTarget_A_01',
    'pot': 'Obj_KorokPot_A_01',
    'catch_seed': 'FldObj_KorokCatchSeed_A_01',
    'plug': 'FldObj_KorokPlug_A_01',
    'stick_wall': 'FldObj_KorokGoalBlock_A_01',
    'leaf_effect': 'Area',
    'dive': 'Area',
    'offering': 'Area',
    'statue_roof': 'Area',
}
GENERIC_NAMES = {
    'enemy': ('怪物', 'Monster'),
    'boss': ('首领生物', 'Field Boss'),
    'resource': ('可采集资源', 'Resource'),
    'animal': ('动物', 'Animal'),
    'npc': ('NPC', 'NPC'),
    'chest': ('宝箱', 'Treasure Chest'),
    'shrine': ('神庙', 'Shrine'),
    'lightroot': ('地底树根', 'Lightroot'),
    'dispenser': ('左纳乌装置制造机', 'Device Dispenser'),
    'korok': ('克洛格', 'Korok'),
}


def map_for(path):
    _, field, section, *_ = path.split('/')
    if field == 'MinusField':
        return 'depths'
    if field == 'MainField':
        return 'sky' if section == 'Sky' else 'surface'
    if field in ('SmallDungeon', 'LargeDungeon'):
        match = DUNGEON_SCENE.fullmatch(Path(path).name.removesuffix(PLACEMENT_SUFFIX))
        if match:
            return match[1]
    return None


def vector(value, digits=3):
    if (isinstance(value, (list, tuple)) and len(value) == 3 and
            all(type(v) in (int, float) and math.isfinite(v) for v in value)):
        return [round(v, digits) for v in value]
    return None


def bounds(row):
    points = []
    for field in ('ModelAabbMin', 'ModelAabbMax'):
        point = row.get(field)
        if not isinstance(point, dict):
            return None
        normalized = vector([point.get(axis) for axis in 'XYZ'])
        if normalized is None:
            return None
        points.append(normalized)
    lo, hi = points
    return lo + hi if all(a <= b for a, b in zip(lo, hi)) and lo != hi else None


def kind_for(actor, category, pouch_materials):
    if actor.startswith('TBox_'):
        return 'chest'
    if actor.startswith('DgnObj_ZonauShrineEntrance_A_'):
        return 'shrine'
    if actor.startswith('FldObj_MinusFieldCheckPoint_A_'):
        return 'lightroot'
    if actor.startswith('RBox_'):
        return 'dispenser'
    if actor in ('Npc_HiddenKorokFly', 'Npc_HiddenKorokGround', 'KorokCarryPassenger_Pair'):
        return 'korok'
    if BOSS.fullmatch(actor) or actor == OPENING_FLUX_CONSTRUCT:
        return 'boss'
    if category == 'Enemy' and not actor.startswith(('Dm_', 'DgnObj_', 'Enemy_Giant_Bone_Eye')):
        return 'enemy'
    if actor in DRAGONS or actor == 'Enemy_Dragon_Darkness':
        return 'enemy'
    if category in ('Animal', 'CapturableActor') and '_Bundle_' not in actor:
        return 'animal'
    if category == 'NPC' and actor.lower().startswith('npc_'):
        return 'npc'
    if not actor.endswith(('_forDisplay', '_Far')) and (actor in pouch_materials or RESOURCE.match(actor)):
        return 'resource'
    return None


def catalog_category(actor, kind, native_name):
    if kind == 'boss' or LIVE_BOSS.fullmatch(actor):
        return 'boss'
    if kind in ('animal', 'npc', 'chest'):
        return kind
    if kind in ('shrine', 'lightroot', 'dispenser', 'korok') or BUBBULFROG in (actor, native_name) or actor in DRAGONS:
        return 'special'
    if kind == 'enemy':
        return 'enemy'
    return 'plant' if PLANT.match(actor) else 'other'


def names_for(sources):
    result = {}
    paths = (*ACTOR_MESSAGES, 'LocationMsg/Location.msbt')
    for language in ('CNzh', 'USen'):
        archive = sources.read(f'Mals/{language}.Product.142.sarc.zs')
        members = sarc_members(archive)
        result[language] = {path: messages(archive[slice(*members[path])]) for path in paths}
    return result


def label_for(actor, native_name, language):
    def exact(name):
        if not name:
            return None
        key = name + '_Name'
        for path in ACTOR_MESSAGES:
            if value := language[path].get(key):
                return value
        return None

    if value := exact(actor) or exact(native_name):
        return value
    base = actor
    while base:
        base, stripped = LABEL_VARIANT.subn('', base)
        if not stripped:
            break
        if value := exact(base):
            return value
    return None


def placement(actor, kind, field, instance, position, source=None, state_key=None, subtype=None):
    record = dict(actor=actor, kind=kind, map=field, id=f'{instance:016x}', p=position)
    if state_key is not None:
        record['stateKey'] = state_key
    if subtype is not None:
        record['subtype'] = subtype
    if source is not None:
        if (rotation := vector(source.get('Rotate'), 6)) and any(rotation):
            record['r'] = rotation
        scale = source.get('Scale')
        if type(scale) in (int, float):
            scale = [scale] * 3
        if (scale := vector(scale)) and scale != [1, 1, 1] and all(v > 0 for v in scale):
            record['s'] = scale
    return record


def field_index(sources, field, group):
    return bench_locations.byml(sources.read(f'Banc/{field}/{group}/{field}.{group.lower()}.byml.zs'))


def korok_start(row, related, rails):
    hide_type = (row.get('Dynamic') or {}).get('HideType', 0)
    if type(hide_type) is not int or not 0 <= hide_type < len(KOROK_TYPES):
        return None
    subtype = KOROK_TYPES[hide_type][0]
    origin = row['Translate']
    if subtype == 'invisible':
        for link in row.get('Rails', []):
            rail = rails.get(link.get('Dst'), {})
            points = [point['Translate'] for point in rail.get('Points', []) if vector(point.get('Translate'))]
            if points:
                start = min(points, key=lambda p: math.dist(origin, p)) if rail.get('IsClosed') else points[0]
                return start, None
        return None
    if subtype == 'flower':
        candidates = [a for a in related if a.get('Gyaml') == 'Obj_Plant_Korok_A_01'
                      and (a.get('Dynamic') or {}).get('TrackingFlowerType') == 1]
    elif subtype in ('lift_rock', 'missing_rock'):
        candidates = [a for a in related if a['Gyaml'].startswith('Obj_LiftRock')]
    elif subtype in ('silhouette', 'repair_building'):
        prefix = 'HiddenKorok_SilhouettePazzle_' if subtype == 'silhouette' else 'AsbObj_HyliaWoodRuinShelter_Wood_'
        candidates = [a for a in related if a['Gyaml'].startswith(prefix)
                      and any(link.get('Name', link.get('Gyaml')) == 'Snapping' for link in a.get('Links', []))]
    elif subtype == 'return_rock':
        answers = {link.get('Dst') for a in related if a['Gyaml'] == 'KorokAnswerResponce'
                   for link in a.get('Links', [])}
        candidates = [a for a in related if a['Gyaml'] == 'FldObj_PushRock_A_M_01' and a['Hash'] not in answers]
    elif subtype == 'ascend':
        areas = [a for a in related if a['Gyaml'] == 'Area']
        candidates = [min(areas, key=lambda a: a['Translate'][1])] if len(areas) == 2 else []
    elif subtype == 'bell':
        areas = [a['Translate'] for a in related if a['Gyaml'] == 'Area']
        return ([(a+b)/2 for a,b in zip(*areas)], None) if len(areas) == 2 else None
    else:
        actor = KOROK_TRIGGER_ACTORS.get(subtype)
        candidates = [a for a in related if a['Gyaml'] == actor]
    if candidates:
        anchor = min(candidates, key=lambda a: (math.dist(origin, a['Translate']), a['Hash']))
        return anchor['Translate'], anchor['Hash']
    return None


def existing_map_records(sources, actor_kinds, index_ids):
    world = {}
    korok_starts = {}
    locations = defaultdict(list)
    crystal_shrines = set()
    carry = {}
    dog_chests = set()
    positions = []
    for path in sorted(sources.files):
        if '/Merged/' in path or '_DistanceView_' in path or not path.endswith(PLACEMENT_SUFFIX):
            continue
        if not path.startswith(('Banc/MainField/', 'Banc/MinusField/', 'Banc/SmallDungeon/', 'Banc/LargeDungeon/')):
            continue
        field = map_for(path)
        if field is None:
            continue
        scene = bench_locations.byml(sources.read(path))
        rows = scene.get('Actors', [])
        actors = {r['Hash']: r for r in rows if type(r.get('Hash')) is int
                  and isinstance(r.get('Gyaml'), str) and vector(r.get('Translate'))}
        hidden = {key for key in actors.keys() & index_ids if actors[key]['Gyaml'].startswith('Npc_HiddenKorok')}
        if hidden:
            groups = defaultdict(set)
            for group in scene.get('SimultaneousGroups', []):
                for key in hidden.intersection(group):
                    groups[key].update(group)
            rails = {r.get('Hash'): r for r in scene.get('Rails', [])}
            for key in hidden:
                related = [actors[i] for i in groups[key] if i != key and i in actors]
                anchor = korok_start(actors[key], related, rails)
                if anchor and (start := vector(anchor[0])):
                    korok_starts.setdefault(key, (start, anchor[1]))
        for row in rows:
            actor = row.get('Gyaml')
            instance = row.get('Hash')
            if not isinstance(actor, str) or type(instance) is not int or not 0 < instance < 1 << 64:
                continue
            if not (p := vector(row.get('Translate'))):
                continue
            dynamic = row.get('Dynamic') or {}
            dungeon = dynamic.get('DungeonIndexStr')
            checkpoint = dynamic.get('CheckPointNo')
            kind = actor_kinds.get(actor)
            if isinstance(dungeon, str):
                if actor == 'ZonauShrine_EntranceGate' or 'KeyCrystal' in actor:
                    crystal_shrines.add(dungeon)
                if kind == 'shrine' and field in ('surface', 'sky'):
                    locations[dungeon].append((field, row))
            if isinstance(checkpoint, str) and kind == 'lightroot' and field == 'depths':
                locations[checkpoint].append((field, row))
            if instance in index_ids:
                world.setdefault(instance, (field, row))
            if actor == 'KorokCarryPassenger_Pair':
                for link in row.get('Links', []):
                    if link.get('Dst') in index_ids:
                        carry.setdefault(link['Dst'], (field, row))
            if actor.startswith('Animal_Dog_'):
                for key in DOG_TREASURE_REFERENCES:
                    target = dynamic.get(key)
                    if type(target) is int and 0 < target < 1 << 64:
                        dog_chests.add(f'{target:016x}')
            # The opening construct shares Flux Construct I's name and has no
            # field-boss flag. It is tracked only when its live actor exists.
            if kind in ('boss', 'chest', 'resource') and actor != OPENING_FLUX_CONSTRUCT:
                # Small shrine chests do not have a persistent Bool64 entry.
                has_state = kind == 'boss' or (kind == 'chest' and not field.startswith('Dungeon'))
                state_key = str(instance) if has_state else None
                record = placement(actor, kind, field, instance, p, row, state_key)
                if kind == 'chest':
                    drop_ref = dynamic.get('Drop__DropActor')
                    if isinstance(drop_ref, str) and (drop := actor_id(drop_ref)):
                        record['item'] = drop
                    if dynamic.get('PlacementMotion_MotionType') in BURIED_PLACEMENT_MOTIONS:
                        record['subtype'] = 'hidden'
                positions.append(record)
    # Dogs can refer to a chest in another Banc file, including an unburied stone chest.
    for record in positions:
        if record['kind'] == 'chest' and record['id'] in dog_chests:
            record['subtype'] = 'hidden'
    return world, locations, crystal_shrines, carry, korok_starts, positions


def map_entries(sources, actor_kinds, localizations):
    korok = {field: field_index(sources, field, 'HiddenKorok') for field in ('MainField', 'LargeDungeon')}
    dispensers = {field: field_index(sources, field, 'RecycleBox') for field in FIELDS}
    index_ids = {int(key) for groups in korok.values() for group in groups.values() for key in group}
    index_ids.update(int(key) for group in dispensers.values() for key in group)
    world, locations, crystal_shrines, carry, korok_starts, places = existing_map_records(sources, actor_kinds, index_ids)
    for native_field, field in FIELDS.items():
        location_area = field_index(sources, native_field, 'LocationArea')
        for index, kind, base in (('Shrine', 'shrine', 'DgnObj_ZonauShrineEntrance_A_01'),
                                  ('CheckPoint', 'lightroot', 'FldObj_MinusFieldCheckPoint_A_01')):
            for row in location_area.get(index, []):
                key = actor_id(row.get('LocationName', ''))
                if not key:
                    continue
                subtype = ('crystal' if key in crystal_shrines else 'regular') if kind == 'shrine' else None
                for raw_id, raw_p in zip(row.get('InstanceID', []), row.get('Trans', [])):
                    if not (p := vector(raw_p)):
                        continue
                    zone, actor_row = field, {}
                    if candidates := locations.get(key):
                        candidate = min(candidates, key=lambda entry: math.dist(p, entry[1]['Translate']))
                        if math.dist(p, candidate[1]['Translate']) < 64:
                            zone, actor_row = candidate
                            p = vector(actor_row['Translate'])
                    actor = actor_row.get('Gyaml', base)
                    item = placement(actor, kind, zone, int(raw_id), p, actor_row, key, subtype)
                    item['actorId'] = f'{actor_row["Hash"]:016x}' if actor_row else ''
                    for lang, output_key in (('CNzh', 'name'), ('USen', 'nameEn')):
                        if name := localizations[lang]['LocationMsg/Location.msbt'].get(key):
                            item[output_key] = name
                    places.append(item)
        for key, row in dispensers[native_field].items():
            instance = int(key)
            zone, actor_row = world.get(instance, (field, {}))
            if p := vector(actor_row.get('Translate', row.get('Trans'))):
                item = placement(actor_row.get('Gyaml', 'RecycleBox_EventStarter'), 'dispenser', zone,
                                 instance, p, actor_row, key)
                if devices := row.get('Contents'):
                    item['contents'] = devices
                places.append(item)

    for native_field, groups in korok.items():
        for group in ('HiddenKorok', 'CarryKorok'):
            for key, coordinates in groups.get(group, {}).items():
                instance = int(key)
                is_carry = group == 'CarryKorok'
                source = (carry.get(instance) if is_carry else None) or world.get(instance)
                if source is None and native_field != 'MainField':
                    continue  # An interior challenge needs its actual scene.
                zone, actor_row = source or ('surface', {})
                if not (p := vector(actor_row.get('Translate', coordinates))):
                    continue
                hide_type = (actor_row.get('Dynamic') or {}).get('HideType', 0)
                valid_type = type(hide_type) is int and 0 <= hide_type < len(KOROK_TYPES)
                if is_carry:
                    subtype = 'carry'
                else:
                    subtype = KOROK_TYPES[hide_type][0] if valid_type else 'other'
                base = 'KorokCarryPassenger_Pair' if is_carry else 'Npc_HiddenKorokGround'
                actor = base if is_carry else actor_row.get('Gyaml', base)
                start, anchor = korok_starts.get(instance, (None, actor_row.get('Hash')))
                item = placement(actor, 'korok', zone, instance, start or p, None if start else actor_row, key, subtype)
                item['actorId'] = f'{anchor:016x}' if anchor else ''
                if not is_carry and valid_type:
                    item['hideType'] = hide_type
                places.append(item)
    return sorted({(row['map'], row['kind'], row['id']): row for row in places}.values(),
                  key=lambda p: (p['map'], p['kind'], p['id']))


def chest_item_names(sources, actors, pouch, placements):
    languages = make_editor_catalog.localized(sources)
    result = {}
    for entry in placements:
        if not (drop := entry.get('item')):
            continue
        row = pouch.get(drop, {})
        bundle = actor_id(row.get('BundleActor', ''))
        item = bundle or drop
        if item not in result:
            native = actors.get(item, {}).get('ActorName') or item
            result[item] = {language: name for language, tables in languages.items()
                            if (name := make_editor_catalog.name_for(tables, item, pouch.get(item, {}))
                                or make_editor_catalog.name_for(tables, native, pouch.get(native, {}))
                                or tables['pictureBook'].get(item + '_Name')
                                or tables['pictureBook'].get(native + '_Name'))}
        if not result[item]:
            del entry['item']
            continue
        entry['item'] = item
        if bundle and (count := row.get('BundleActorNum', 1)) > 1:
            entry['itemCount'] = count
    return {item: names for item, names in result.items() if names}


def generate(sources):
    rows = {row['__RowId']: row for row in sources.table('ActorInfo')}
    pouch = {row['__RowId']: row for row in sources.table('PouchActorInfo')}
    materials = {actor for actor, row in pouch.items() if row.get('PouchCategory') == 'Material'}
    kinds = {actor: kind for actor, row in rows.items()
             if ACTOR.fullmatch(actor) and (kind := kind_for(actor, row.get('Category'), materials))}
    localizations = names_for(sources)
    places = map_entries(sources, kinds, localizations)
    chest_items = chest_item_names(sources, rows, pouch, places)
    kinds.update({p['actor']: p['kind'] for p in places})
    placed = {p['actor'] for p in places}
    result = {}
    native_names = {}
    for actor, kind in sorted(kinds.items()):
        row = rows.get(actor, {})
        native_name = row.get('ActorName')
        category = catalog_category(actor, kind, native_name)
        zh, en = GENERIC_NAMES[kind]
        if kind in ('animal', 'boss', 'enemy', 'npc', 'resource'):
            zh = en = actor
        item = dict(name=label_for(actor, native_name, localizations['CNzh']) or zh,
                    nameEn=label_for(actor, native_name, localizations['USen']) or en,
                    kind=kind, category=category)
        if actor in (BUBBULFROG, 'Npc_CraftSignboard001'):
            item['favorite'] = True
        if dimensions := bounds(row):
            item['bounds'] = dimensions
        result[actor] = item
        native_names[actor] = native_name

    # Keep useful map resources and their named counterparts. A pouch-only
    # item with no map placement cannot be displayed by the resource tracker.
    named_placements = {native_names[actor] for actor in placed}
    result = {actor: item for actor, item in result.items()
              if item['kind'] != 'resource' or actor in placed or actor in named_placements}
    for actor, item in result.items():
        native_name = native_names[actor]
        if native_name == actor or native_name not in result:
            continue
        base = result[native_name]
        if (item['kind'] == base['kind'] and item['category'] == base['category']
                and item['name'] == base['name'] and item['nameEn'] == base['nameEn']):
            item['variantOf'] = native_name
    types = {key: dict(name=zh, nameEn=en) for key, zh, en in (*KOROK_TYPES, *KOROK_EXTRA_TYPES)}
    return dict(version=VERSION, actors=result, placements=places, korokTypes=types, chestItems=chest_items)


def prepare(index, image, out):
    expected = json.loads((ROOT / 'assets/expected-v1.4.3.json').read_text())['romfs']
    if image.stat().st_size != expected['size']:
        raise ValueError('the ESP catalog requires the 1.4.3 merged RomFS')
    digest = hashlib.sha256(index.read_bytes())
    for path in (Path(__file__), Path(bench_locations.__file__), Path(make_editor_catalog.__file__)):
        digest.update(hashlib.sha256(path.read_bytes()).digest())
    source = digest.hexdigest()
    try:
        cached = json.loads(out.read_bytes())
    except (OSError, ValueError):
        cached = None
    if isinstance(cached, dict) and cached.get('version') == VERSION and cached.get('source') == source and cached.get('placements'):
        print(f'ESP catalog current ({len(cached["placements"])} placements)')
        return
    with image.open('rb') as stream:
        result = generate(Sources(index, stream))
    result['source'] = source
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='.esp-', dir=out.parent) as temp:
        staged = Path(temp) / 'esp.json'
        staged.write_text(json.dumps(result, ensure_ascii=False, separators=(',', ':'), allow_nan=False), encoding='utf-8')
        staged.replace(out)
    print(f'ESP catalog built ({len(result["actors"])} types, {len(result["placements"])} placements)')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--index', required=True, type=Path)
    parser.add_argument('--image', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    args = parser.parse_args()
    try:
        prepare(args.index, args.image, args.out)
    except (OSError, ValueError, KeyError, struct.error) as error:
        parser.exit(1, f'ESP catalog: {error}\n')


if __name__ == '__main__':
    main()
