# Bodyguard Suppressors (VISE companion for Kerosene)

Kerosene's Bodyguards > Weapons menu only offers the game's cheat
collections (Basic / Gunslinger / Heavy / Stealth / Unarmed), and even
"Stealth" spawns unsuppressed long guns. This companion ASI replaces
every bodyguard's loadout with **one concealable automatic** — a
machine pistol or a sidearm SMG, nothing the game makes them carry
visibly — and their suppression **follows your current gun**: draw a
suppressed gun and the squad gets Aftermath suppressors, draw a loud
gun and the suppressors come off (the ES18's stock compensator goes
back on). Holstering is sticky — the last gun state stands until you
draw another gun — and flips are debounced (500 ms default) so
weapon-wheel flicking doesn't churn the squad. No Kerosene fork, so
Kerosene updates don't overwrite it.

## Loadout pool

Guards are assigned round-robin, so a squad carries a mix (configurable, see below):

| Weapon | Type | Suppressor fitted |
| --- | --- | --- |
| Girardi ES18 | burst machine pistol | Aftermath `0x50C0E27C` (stock Girardi Compensator `0x9377E92E` removed first; Deever Tech `0x42B2465F` alternate) |
| Klose K17 MCD | full-auto machine pistol | Aftermath `0x4CDD20B8` |
| Deever Tech DSG | burst sidearm SMG | unbranded "Suppressor" `0xACC192B1` (only one it takes) |
| Wortham W-10 | micro SMG | Aftermath `0xABE5BE21` |
| Zhang Wu Type 9 | machine-pistol SMG | Aftermath `0x724FB99D` |

Part hashes are the exact muzzle-slot parts from the 1.0.2.1 item
catalog (via Kerosene's generated `weapon_mods_catalog.inc`).

These are the concealable automatics: the three SMGs that take a
sidearm slot, plus the two automatic/burst pistols. The five longarm
SMGs (VF5/VF5C, DW-9, Vatra, PD-90) are deliberately excluded. Before a
pool gun is used, the plugin re-checks it with the game's own
`WEAPON::IS_WEAPON_VALID` + `WEAPON::_IS_WEAPON_CONCEALABLE` natives
(and `WEAPON::_IS_WEAPON_S_M_G` for the SMGs), so a data change can't
silently put a longarm back on a guard.

## Config (optional)

`bodyguard-suppressors.ini` beside the ASI (`vodka-win64\plugins\`).
No file = defaults. Read once at load; restart to apply edits.

```ini
mode = follow            ; follow | always_suppressed | always_loud
guns = ES18, K17, DSG, W10, TYPE9
debounce_ms = 500
```

- `mode`: `follow` mirrors your current gun (above);
  `always_suppressed` is the pre-0.8.0 behavior; `always_loud` never
  suppresses. (`follow_player = false` also works = always_suppressed.)
- `guns`: the pool, assigned round-robin. Subset, order, and
  duplicates (weighting) allowed — e.g. `guns = W10, W10, ES18`, or
  `guns = TYPE9` for a uniform squad. `all` = full pool. Unknown
  names are logged and ignored; an empty/invalid list keeps the pool.
- `debounce_ms`: how long your new gun state must hold before the
  squad flips (0–5000).

## How it works

- Player state is polled every scan (250 ms in follow mode, even when
  settled, so a weapon swap is noticed promptly; 1 s idle otherwise).
  A flip wakes the whole squad at once, but the per-scan service cap
  still spreads the work. Loud guards have the known suppressor part
  (Aftermath/alt/cached) removed from the weapon object — unknown mods
  are never stripped hunting for one — and the ES18's compensator is
  refitted. Scans every 250 ms while any guard is still being
  armed/matched to the desired state, 1 s when settled otherwise; guard discovery (player's ped group) every 1 s.
  The nearby-ped fallback (relationship + home group both `PLAYER`,
  where Kerosene moves hired/recruited guards) only runs when the
  group path finds nobody, at most every 15 s, with a reject cache
  and a per-scan candidate cap. At most 2 guards are serviced per
  scan round-robin, pending stage transitions (grant landing, equip,
  stock-muzzle removal, fit confirm) wake after ~400 ms instead of
  v0.6.0's flat 4 s, confirmed+silenced guards are rechecked only
  every 10 s, suppressor discovery trials at most 1 mod per service,
  and grant attempts are serialized with backoff — v0.2.0's 500 ms
  full-squad scans and per-attempt logging caused 17–52 ms tick
  hitches, so the per-scan work cap stays. The story partner
  (`PLAYER::_GET_PARTNER_PED`) is explicitly excluded, so Jason/Lucia's
  own loadout is never touched.
- Granting walks a staged ladder (v0.4.0). `VISE::_GIVE_ITEM_TO_PED`
  was refused at every stage in game (v0.2.0/v0.3.0, `accepted=0`),
  so grants now go through Scarlett's weapon inventory transaction
  (vise-menu's `submit_weapon_acquire`, ported verbatim: resolve CPed,
  ECS id at +0x9C, `CInventory`, submit to `inv+0x190`; RVAs are
  1.0.2.1-specific and fingerprint-gated via host `target_image`).
  Stages: tx → strip longarm/class-1 then tx → strip all classes then
  tx → legacy fit=2. Carry caps still apply to tx validate, hence the
  strip staging. An SEH fault in the tx disables that route for the
  session. (`GIVE_LOADOUT_TO_PED` is still deliberately not called.)
  Only one pilot guard goes past stage 0 until a grant actually lands,
  attempts are serialized (inventory-tx one per 500 ms globally; the
  legacy give-item route keeps 3 s) with backoff, and if
  every route is refused the guard is re-armed with the Stealth cheat
  collection (the proven NPC route Kerosene itself uses), his current
  gun is suppressed as a fallback, and grants pause for 3 minutes
  before retrying on the next pool gun — no endless rotation. Once the
  assigned gun is owned, other carry classes are removed
  (`_REMOVE_ALL_PED_WEAPONS_OF_CATEGORY`), the gun is made current and
  its ammo refilled.
- Extra-weapon cleanup (v0.5.0): the fists spec
  (`weaponspec_unarmed_default`, `0x5595784F`) occupies an attach slot
  on every guard and is excluded — in v0.4.0 it counted as an "extra
  weapon" carry-class removal can never clear, so guards strip/
  re-granted forever, suppressor fitting was never reached, and the
  constant tx/strip/log churn tanked FPS. Real extras (e.g. a second
  pistol from the cheat collection) are removed targeted by GUID
  (`GET_PED_WEAPON_GUID_AT_ATTACH_POINT` +
  `_REMOVE_WEAPON_FROM_PED_BY_GUID`), at most 3 attempts spaced 4 s;
  if one persists it is accepted for good and the assigned gun is
  equipped/suppressed anyway. The assigned gun is never stripped.
- The Aftermath Suppressor (table above) is fitted first, by exact
  part hash on the weapon object, looked up by weapon key so the
  fallback path gets it too. ES18's muzzle slot is factory-occupied
  by a base-flagged Girardi Compensator `0x9377E92E` (verified in the
  compiled catalog inside Kerosene 0.13.5; no other pool gun has a
  stock muzzle part) — v0.5.0 in game, every gun silenced except the
  ES18. v0.6.0 removes the compensator before fitting and tries the
  Deever Tech suppressor `0x42B2465F` (ES18's only other suppressor)
  if Aftermath still won't silence. A part is only given up after 3
  distinct failures across services, and a fitted part stays on
  while the silenced flag is confirmed next service — v0.5.0 removed
  it and poisoned the route session-wide on one same-frame check.
  Failure counting is time-gated (≥1.2 s between counted failures)
  so the faster wake-ups can't burn the 3-failure budget before a
  lagging silenced flag lands. Only then does the plugin fall back
  to discovery:
  if the assigned gun isn't silenced
  (`WEAPON::_IS_PED_CURRENT_WEAPON_SILENCED`), the plugin enumerates
  that weapon's valid modifications and trials them on the weapon
  object until one silences it, removing the non-suppressor trials.
  `_GET_MODIFICATIONS_OF_WEAPON_ITEM` returned no list in game
  (v0.3.0), so v0.4.0 logs the distinguishing failure values
  (status/ret/buf/header + sibling ammo-types probe), relaxes the
  array parser (stride 4 or 8), and falls back to walking the
  mod-item catalog directly, keeping hashes
  `_CAN_WEAPON_GUID_ACCEPT_COMPONENT` accepts for the guard's weapon
  GUID (chunked 24 entries, ≥1.5 s between chunks, cached per weapon), trial-fit
  with a synthetic scrArray header. The weapon -> suppressor pair is
  cached for the session. A pool gun with no suppressor mod is
  rejected for that guard and the next pool gun is assigned instead.

## Install

Requires VISE and [Kerosene](https://kerosene.gg/).
Game build 1.0.2.1.

1. Download `bodyguard-suppressors.asi` from the latest release.
2. With the game closed, copy it into your `vodka-win64\plugins\`
   folder. Optionally copy `bodyguard-suppressors.ini` beside it and
   edit (see Config).
3. Launch, hire/recruit guards in Kerosene (any guard type, any
   Weapons setting — it gets replaced). Draw a suppressed gun and
   suppressors apply almost instantly; draw a loud gun and they come
   off.

## Build from source

Run `.\build.cmd` (Visual Studio C++ toolchain), then copy
`build\bodyguard-suppressors.asi` to `vodka-win64\plugins\` as above.

## First-test log check (`vise.log`, prefix `[bodyguard-suppressors]`)

- `guard ... via group|group-eq|nearby` — which detection path found them.
- `pool <name> ... usable=1` — candidate passed valid/concealable checks.
- `game base ... fingerprint ok; inventory-tx route armed` — tx route
  available (mismatch line instead = wrong build, tx/catalog off).
- `guard ... assigned <name>` then `give <name> stage N <route>
  accepted=1 txStage=0` — tx enqueued (note stage/route). txStage:
  1 fault (route disabled), 2 no CPed, 3 no inventory component,
  4 tx refused/sentinel, 5 route unavailable. `accepted=1` is
  enqueue only; ownership follows via `loadout confirmed`.
- `config loaded: mode=... guns=[...] debounce=...ms` (or `no config
  ini; defaults`) at startup; `player weapon <hash> suppressed|loud;
  guards -> ...` on every squad flip.
- `loadout confirmed: <name> only`, then `Aftermath suppressor ...
  fitted on <name>` and `guard ... weapon <hash> silenced` — full
  success. Loud flip: `removed suppressor ... (following player)`,
  ES18 `restored stock muzzle 9377E92E ...`, then `weapon <hash> loud`. ES18 first logs `removed stock muzzle 9377E92E ... before
  fitting`. `... fitted, awaiting silenced confirm` / `not silenced
  yet (check N/3)` / `add refused (N/3)` are the bounded retries;
  `giving up on this part` (then Deever Tech, then discovery) is the
  exhausted path. `perf scan X.XXms` lines (only if a scan exceeds
  3 ms, at most every 10 s) are the hitch profile.
- `extra weapon ... remove-by-guid attempt N` (max 3, spaced) then
  either silence or `extra weapon ... persists; accepting it` — no
  more strip/re-grant loop, no per-cycle log flood.
- `stripped longarm/class-1 ...` / `stripped all carry classes ...` —
  ladder stages 1/2 freeing carry slots before granting.
- `weapon ... mod-list fail: status= ret= buf= hdr[...] ammo-probe
  ...` — why native mod enumeration failed; `mod catalog count=...`
  then `catalog scan done: N accepted mods` / `discovered suppressor
  ... via catalog` — the fallback route working.
- `all grant routes refused ... re-armed Stealth collection,
  suppressing current gun, grants paused 180s` — every route refused;
  guards keep a (suppressed) collection gun and grants retry later.
  Send the log lines around it.
- No more per-attempt log flood: grants log on stage entry/success
  only, and `perf hitch` lines should be gone or rare.

## Status / caveats

- v0.8.0 (follow-player + config ini) is compile- and fake-host-
  tested, not yet in-game tested. v0.7.0 verified in game 2026-12-18:
  all guards suppressed (ES18 included), suppressors applied almost
  instantly, FPS fine. Earlier versions iterated through grant-route refusals
  (v0.2.0/v0.3.0), the fists-spec re-grant loop (v0.4.0), the
  ES18 stock compensator (v0.5.0), and slow load-in (v0.6.0);
  see the notes above for how each was fixed.
- Trial-fitting briefly adds/removes other mods (sights, mags, …)
  on first discovery per weapon type; they are removed again unless
  one of them is the suppressor.
- Guards keep the assigned gun current; a persistent extra sidearm
  is accepted rather than looped on, and a dropped-weapon pickup is
  removed targeted-by-GUID on the next services (bounded attempts).
- Follow mode reads any non-unarmed current weapon: melee/throwables
  count as loud. A fallback gun that spawned silenced with an unknown
  suppressor part can't be made loud (known parts only); that's
  bounded and logged, not looped on.
