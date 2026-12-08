"""Native offline fixtures and instruction checks; --main-image is a private, decompressed 1.4.3 NSO image."""
import argparse
import pathlib
import subprocess
import tempfile

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--main-image',required=True,type=pathlib.Path)
a=p.parse_args()
image=a.main_image.resolve(strict=True)
source=pathlib.Path(__file__).resolve().parent
game=source.parents[1]
with tempfile.TemporaryDirectory(prefix='totk-cheats-') as work:
    cases = [
        ('items', []),
        ('world', [str(source/'fixtures.S')]),
        ('vitals', [str(source/'vitals_fixtures.S')]),
        ('actions', [str(source/'vitals_fixtures.S')]),
        ('homing', [str(source/'homing_fixtures.S')]),
        ('camera_sensitivity', [str(source/'camera_sensitivity_fixtures.S')]),
        ('charge', []),
        ('ultrahand', [str(source/'ultrahand_fixtures.S')]),
        ('energy', [str(source/'energy_fixtures.S')]),
        ('devices', [str(source/'devices_fixtures.S')]),
        ('buffs', [str(source/'buffs_fixtures.S')]),
        ('autobuild', [str(source/'autobuild_fixtures.S')]),
        ('pickup_multiplier', [str(source/'pickup_multiplier_fixtures.S')]),
        ('stack_limit', [str(source/'stack_limit_fixtures.S')]),
        ('movement', [str(source/'movement_fixtures.S')]),
        ('critical', [str(source/'critical_fixtures.S')]),
        ('master_sword', []),
        ('cooldowns', []),
        ('dragon_cooldown', []),
        ('bow_shots', []),
        ('editor_pause', []),
        ('shrine', [str(source/'shrine_fixtures.S')]),
        ('one_hit', [str(source/'one_hit_fixtures.S')]),
        ('kill_aura', []),
        ('no_aggro', []),
        ('entity_esp', []),
        ('noclip', []),
        ('gloom', [str(source/'gloom_fixtures.S')]),
    ]
    for name,extra in cases:
        binary=pathlib.Path(work)/name
        subprocess.run(['xcrun','clang','-std=c11','-O1','-Wall','-Wextra','-Werror','-I'+str(game/'runtime'),
                        str(source/(name+'.c')),*extra,'-o',str(binary)],check=True)
        subprocess.run([str(binary),str(image)],check=True,timeout=30)
