# Local native cheats development

This branch extends the existing Mac settings panel, opened with **1** or **L3 + R3**, with a **Cheats / 金手指** page.
It targets Tears of the Kingdom **1.4.3**, build ID `277178B7DBA1B6D4`.

**长按拾取 / Hold pickup** uses the game's own pickup action and target category. Hold the mapped A button continuously:
repeat pickups continue as new eligible targets come into reach, including after walking through an area with no target.
Weapons, bows, shields, armor, key items and special powers do not repeat. Loose arrows are supported even without a pouch
component. The pickup-state enum is distinct from the target's DoAction enum; comparing their numeric values blocked valid
pickups in the previous implementation. The hold now follows mapped HID A directly, without a second game-side bit gate.
Ordinary presses retain their native behavior; repeat A is limited to the pickup action. The hold threshold is 50–300 ms
(default 100), and the repeat interval is 20–100 ms (default 50).
The toggle and timing choices use `pickup-assist.txt`, `pickup-hold-ms.txt` and `pickup-interval-ms.txt` beside `controls.txt`.

Other switches include infinite durability, food, arrows and items, stealth, temperature protection, **无限体力** (health),
**无限耐力** (green stamina), **究极手解限** (Ultrahand connections) and **快速拉弓** (faster bow charge). All new
cheats default to off. Their requested states are saved separately as `cheat-*.txt`; a switch only becomes effective
after its matching native instruction guards have passed. Native executable hooks are installed before code is sealed;
changing a setting updates atomic flags and does not rewrite executable pages during play.

The player will verify the gameplay behavior. A successful build, instruction check or UI probe is not gameplay acceptance.
Health refills the Player's current HP from its native capacity. Green stamina blocks decreases while retaining normal
recovery, so enabling it with an empty circle does not prevent recovery. Bow charge uses the verified 1.4.3 charge scalar
2.5 instead of its usual 1; it does not inject button presses. These hooks explicitly require a Player component.
Ultrahand limit removal targets manual assemblies of up to 42 objects, within the native member container's verified
64-entry backing storage. Assemblies larger than 21 are excluded from Autobuild history/blueprint recording because that
serialization format and its fixed-size actor references retain the stock limit. This is a raised manual assembly limit,
not an unbounded container or an expanded blueprint format. Turning the switch off immediately restores the stock limit
for new connections. Once enabled, the 42-object cleanup ceiling stays in effect until the process exits, preserving
existing larger assemblies when the switch is turned off. A fresh process with the switch off uses stock cleanup.
Temperature protection uses the Player's normal-temperature path; it does not promise protection from direct fire, lava
or separate extreme volcanic flame effects. Stealth reduces Player perception emission, rather than disabling NPC logic.

## Layout

- Source: the repository root.
- Local build, extracted game files, logs and analysis: `.local/` (ignored by Git).
- Reusable work folder: `.local/TOTK_build`.
- Installed app: `~/Applications/Tears of the Kingdom.app`.
- Normal profile: `~/Library/Application Support/MacNativeGames/TOTK/profile`.
- Original save/import evidence and previous test-session saves: `.local/backups` and `.local/logs`.

The project contains no shared game files or keys. The original XCI and update remain outside the repository. Keep the
verified 1.4.3 work files for quick runtime updates; base-version extraction caches can be regenerated from the original.

## Update and checks

From the source root:

```sh
python3.14 games/totk/tests/hud_modes/test.py
python3.14 games/totk/tests/settings_controller/test.py
python3.14 games/totk/tests/pickup_assist/test.py --main-image .local/analysis/main.img
python3.14 games/totk/tests/cheats/test.py --main-image .local/analysis/main.img
python3.14 update_runtime.py "$HOME/Applications/Tears of the Kingdom.app" --work .local/TOTK_build
```

Keep the app at its installed path so its Metal cache remains reusable. Never change expected game-file hashes to bypass
a mismatch. Register new native hook sites in `scripts/patch_sites.py` when adding headers so mod conflict checks can see them.
