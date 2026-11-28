# Local native cheats development

This branch extends the existing Mac settings panel, opened with **1** or **L3 + R3**, with a **Cheats / 金手指** page.
It targets Tears of the Kingdom **1.4.3**, build ID `277178B7DBA1B6D4`.

**长按拾取 / Hold pickup** repeats ordinary item acquisition while mapped A stays held, including when walking to a
new item. **自动拾取 / Auto pickup** performs the same acquisition without holding a button. Both use the native current,
in-range eligible Catch interaction and the item's resolved PouchActorInfo category. Equipment, investigation points,
NPC conversations, carryable rocks, key items and special powers are excluded, with an explicit exception for the
three stockable Poe actors (`MinusRupee_00/01/02`: 魄／大魄／特大魄), which the game categorizes as KeyItem despite using
the ordinary Catch interaction. Only the Player's ordinary item prompt
context is allowed, with menu/text capture and native pause checks.

The former pickup-action button hook did not run for the captured ordinary-item prompt. Its component filter also
rejected real meat and growing mushrooms, which have no PouchContent instance at the assumed offset. The replacement
runs after the PlayerComponent interaction-context update, via the direct call in the Actor simulation update, and
submits the game's own action request. The intervening AttentionReceiver vtable implementation ran only twice in a
live session while the Actor frame stamp continued advancing; its fixture had incorrectly treated the lifecycle
callback as a frame update. It is no longer patched. The new call site was observed on a live Actor update stack.
The original Player update always executes first. HID and manual buttons remain unchanged; native item AI still handles
inventory limits, pickup effects and removal. Captured flame-emitter, fan and portable-pot capsules use Catch9 and
SpecialParts, so both pickup modes include capsules as well as ordinary Material/Food drops.

The hold threshold is 50–300 ms (default 100); both modes share the 20–100 ms repeat interval (default 50). Settings use
`pickup-assist.txt`, `pickup-hold-ms.txt`, `pickup-interval-ms.txt` and `pickup-auto.txt` beside `controls.txt`.
Auto pickup appears above hold pickup. Committing a held-material release pauses auto mode for three seconds; another
release restarts that window. The same pause prevents hold assistance from immediately undoing that drop when both
modes are enabled. Native manual A presses and hold-only mode remain usable. Canceling a hold does not start the pause,
and it works with infinite items either enabled or disabled.
The pause starts on the native Material/SpecialParts `Put=3` operation, across both the standalone release function and
its copies inlined into the pouch update. A shared callback counter cannot identify which of these call sites ran;
the previous standalone-only interpretation was incorrect. Both held-list counters also block assisted pickup before
release finishes, so a request cannot be queued during placement before the cooldown notification. Native fixtures
execute the standalone loop and both inline paths, with all held counts from one through five.

Other switches include infinite durability, food, arrows and items, stealth, temperature protection, **无限生命** (health),
**无限耐力** (green stamina), **究极手解限** (Ultrahand connections), **快速拉弓** (faster bow charge), **无限电池** (Zonai energy), and
**无限左纳乌装置持续时间** (Zonai device duration), **无限 Buff** (timed food/elixir effects), and **蓝图无消耗** (free Autobuild). All new
cheats default to off. Their requested states are saved separately as `cheat-*.txt`; a switch only becomes effective
after its matching native instruction guards have passed. Native executable hooks are installed before code is sealed;
changing a setting updates atomic flags and does not rewrite executable pages during play.

The player will verify the gameplay behavior. A successful build, instruction check or UI probe is not gameplay acceptance.
Health refills the Player's current HP from its native capacity. Green stamina blocks decreases while retaining normal
recovery, so enabling it with an empty circle does not prevent recovery. Bow charge uses the verified 1.4.3 charge scalar
2.5 instead of its usual 1; it does not inject button presses. These hooks explicitly require a Player component.
Zonai energy prevents decreases while retaining native recharging and capacity clamps; it checks the EnergyGaugeMgr
identity and does not change consumable battery items or inventory quantities.
Device duration freezes the native SpecialParts use-time damage, including the wing's deferred age catch-up. It retains
normal energy consumption, hit damage, distance unloading, explicit deletion and one-shot behavior such as explosions
or cooking. It does not refill already-used device lifetime. Disabling the switch resumes normal time consumption.
The health rename retains `cheat-health.txt`, so existing saved settings keep working.
Buff freeze pauses the Player's active food/elixir effect countdown before the native expiry check. Closing the switch
resumes from its current remaining time. Eating another food or elixir can still replace the effect, and no expired
effect is restored. NPC and unrelated timers retain their normal behavior. The switch uses `cheat-buff-time.txt`.
Free Autobuild sets its missing-part cost to zero for both UI total paths and the builder's actual per-part budget
check, allowing generation with zero Zonaite. It separately bypasses the verified AutoBuilder debit while enabled.
Disabling the switch restores the original cost loads and debit. Nearby physical parts, placement checks and actor
creation retain native behavior; no inventory is granted and other Zonaite purchases remain normal. The switch uses
`cheat-autobuild-free.txt`.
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
