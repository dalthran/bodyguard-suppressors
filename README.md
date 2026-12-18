# Bodyguard Suppressors (VISE companion for Kerosene)

Kerosene's Bodyguards > Weapons menu only offers the game's cheat
collections (Basic / Gunslinger / Heavy / Stealth / Unarmed), and even
"Stealth" spawns unsuppressed long guns. This companion ASI replaces
every bodyguard's loadout with **one concealable automatic** — a
machine pistol or a sidearm SMG, nothing the game makes them carry
visibly — and their suppression **follows your current gun**: draw a
suppressed gun and the squad gets Aftermath suppressors, draw a loud
gun and the suppressors come off (the ES18's stock compensator goes
back on). Holstering is sticky for suppression — the last gun state
stands until you draw another gun — but the squad also **matches
your holster**: holster your gun and guards put theirs away, draw
and they draw. Flips are debounced (500 ms default) so weapon-wheel
flicking doesn't churn the squad. No Kerosene fork, so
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
match_holster = true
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
- `match_holster`: guards holster/draw with you (default on, every
  mode). A guard only holsters once his loadout and suppressor state
  are confirmed — fitting needs the gun in hand, so a squad hired
  while you're holstered draws briefly, gets fitted, then puts guns
  away. Never holsters a guard who is shooting, in melee, responding
  to a threat (e.g. a Companion Overhaul kill order), or in a
  vehicle, or while you're wanted; if a fight starts, Kerosene's AI
  draws on its own and the mod re-checks every few seconds instead
  of fighting it. A guard who just drew gets a 2.5 s grace before
  holster matching may act, then threat/shooting/melee are
  rechecked — a Companion Overhaul kill order draws him before the
  threat flag necessarily lands. Holster attempts are bounded
  (3 per flip) in case Kerosene keeps re-drawing a guard at idle.

## How it works

- Player state is polled every scan (250 ms in follow mode, even when
  settled, so a weapon swap is noticed promptly; 1 s idle otherwise).
  A flip wakes the squad staggered and services one guard per 100 ms
  transition scan (known fitted part removed directly, ES18
  compensator refit deferred ~1.5 s), so a suppressed→loud swap
  doesn't hitch on clustered weapon-object rebuilds. Loud guards have the known suppressor part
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
  Stages: tx → strip longarm/class-1 then tx → strip class-2 then
  tx → legacy fit=2. Carry caps still apply to tx validate, hence the
  strip staging. Transactions return typed outcomes: only a refused
  submit may enter a strip stage, strip stages preflight first
  (identity, known current weapon, tx target resolves, free tx
  slot), and each carry class is stripped at most once per
  assignment — a guard whose inventory cannot accept the
  replacement keeps his weapon and goes to the legacy swap /
  recovery instead. In-flight tx buffers are quarantined until
  ownership is verified (60 s expiry); grants defer rather than
  overwrite a slot. An SEH fault in the tx disables that route for
  the session. (`GIVE_LOADOUT_TO_PED` is still deliberately not
  called.)
  Only one pilot guard goes past stage 0 until a grant is verified
  owned (an accepted/enqueued grant proves nothing; losing the pilot
  elects a new one), attempts are serialized (inventory-tx one per
  500 ms globally; the legacy give-item route keeps 3 s) with
  backoff. Strip stages only run when the tx route is actually
  available — otherwise the ladder jumps to the legacy swap, which
  removes nothing without replacing it. If every route is refused
  (or accepted but never lands), recovery starts immediately: the
  Stealth cheat collection is requested, its result checked, and a
  gun in hand verified before the log claims re-armed; grants pause
  for 3 minutes before retrying on the next pool gun — rotations
  are capped (2), after which the guard stays on his fallback
  weapon instead of cycling the ladder. Once the assigned gun is
  owned, extras are removed
  targeted by GUID, the gun is made current and its ammo refilled.
  Identity is revalidated before every equipment edit, so the
  current player, the partner, and dismissed followers are never
  touched, and failed native queries read as "unknown" (no edit),
  never as loud/absent.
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
  object until one silences it; trials confirm on a later service
  (delayed confirm, one presence probe debited per service) and
  non-suppressor trials are removed only after that deadline.
  Known/cached suppressor adds are likewise bounded: one
  outstanding add per guard/weapon-object/part, deadline set once,
  at most 3 adds per candidate.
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
- `give <name> stage N <route>
  enqueued=1 txOutcome=enqueued (ownership unverified)` — tx
  enqueued (note stage/route; only the selected route's fields are
  logged). txOutcome: enqueued, refused (sentinel unchanged, may
  strip), fault (route disabled), no-cped, no-inventory,
  unavailable, slot-exhausted (deferred, no attempt burned).
  Enqueued is not owned;
  `grant route proven: ... verified owning ...` and `loadout
  confirmed` are the verified lines. `tx route unavailable ...
  skipping to legacy swap (no strip)` means no strip happened.
- `config loaded: mode=... guns=[...] debounce=...ms
  match_holster=on|off` (or `no config ini; defaults`) at startup;
  `player weapon <hash> suppressed|loud; guards -> ...` on every
  suppression flip; `player holstered|drew (<hash>); guards ->
  holster|draw`, then per guard `holstering <name> (attempt N/3)` /
  `holstered` (or `holster won't take ... accepting gun out`).
- `loadout confirmed: <name> only` (or `+ accepted extra <hash>`),
  then `Aftermath suppressor ... fitted on <name> (verified)` and
  `guard ... weapon <hash> silenced` — full success. Loud flip:
  `removed suppressor ... (verified absent, following player)`,
  ES18 `stock muzzle 9377E92E restore ... requested` then `restore
  verified`, then `weapon <hash> loud`. ES18 first logs `removed
  stock muzzle 9377E92E ... (verified absent)`. `... fitted,
  awaiting silenced confirm` / `not silenced yet (check N/3)` /
  `add refused (N/3)` / `removal refused/still present (N/3)` are
  the bounded retries; `giving up on this part for this guard`
  (then Deever Tech, then discovery) and `will not come off;
  accepting` are the exhausted paths. `perf scan X.XXms (discovery
  .. prune .. service ..)` lines (only if a scan exceeds 3 ms, at
  most every 10 s) are the hitch profile.
- `extra weapon ... remove-by-guid attempt N` (max 3, spaced) then
  either silence or `extra weapon ... persists; accepting it` — no
  more strip/re-grant loop, no per-cycle log flood.
- `stripped carry classes mask=... (preflight ready, once per
  assignment)` — ladder stages 1/2 freeing carry slots before
  granting; `tx preflight ... no strip` means the guard could not
  accept a replacement and kept his weapon.
- `weapon ... mod-list fail: status= ret= buf= hdr[...] ammo-probe
  ...` — why native mod enumeration failed; `mod catalog count=...`
  then `catalog scan done: N accepted mods` / `discovered suppressor
  ... via catalog` — the fallback route working.
- `grant recovery for <name> (<why>, original weapon <hash>);
  grants paused 180s`, then `fallback Stealth collection requested
  attempt N/3 ... verifying next service` and `fallback armed:
  holding <hash>` — every route refused; recovery is only claimed
  once a gun is verified in hand. Send the log lines around it.
- `guard ... no longer a current guard ... dropping without
  touching equipment` / `protagonist changed; dropping N cached
  guards` — identity revalidation doing its job after a dismissal
  or character switch.
- No more per-attempt log flood: grants log on stage entry/success
  only, and `perf hitch` lines should be gone or rare.

## Status / caveats

- v0.9.4 (fresh re-review pass: unknown-query handling in loadout
  enforcement and the extra scan, group-discovery counting,
  nearby reject-cache on transient failures, per-weapon/object
  suppressor give-up reset, config ';' comment fix) is
  host-compile-tested only (g++ -Wall -Wextra -Werror clean,
  exports checked), not yet in-game tested.
- v0.9.3 (R2 audit pass) is host-compile- and fake-host-tested
  (audit probe: M2/H3/M4/M5/M12/L1 pass; tx-slot quarantine,
  delayed trial confirm, holster grace, fallback cap and NaN
  rejection covered), not yet in-game tested. v0.9.1 (review
  safety/perf pass) is compile- and fake-host-tested
  (partner-role guard untouched, protagonist-change invalidation,
  no strip with the tx route down, pilot re-election, bounded loud
  refusal, holster draw→holster→draw), not yet in-game tested.
  v0.9.0 (holster matching) is compile- and fake-host-tested
  (draw→holster→draw, wanted gate), not yet in-game tested: the
  open question is whether selecting the fists spec as current
  visibly holsters a Kerosene guard and whether Kerosene re-draws
  him at idle (bounded attempts + log lines cover both). v0.8.1
  verified in game 2026-12-18: no hitching, guards follow the
  player's suppressed status correctly. v0.7.0
  verified in game:
  all guards suppressed (ES18 included), suppressors applied almost
  instantly, FPS fine. Earlier versions iterated through grant-route refusals
  (v0.2.0/v0.3.0), the fists-spec re-grant loop (v0.4.0), the
  ES18 stock compensator (v0.5.0), and slow load-in (v0.6.0);
  see the notes above for how each was fixed.
- Trial-fitting briefly adds/removes other mods (sights, mags, …)
  on first discovery per weapon type; they are removed again unless
  one of them is the suppressor.
- Guards keep the assigned gun current while drawn (holstered, it
  stays owned/concealed); a persistent extra sidearm
  is accepted rather than looped on, and a dropped-weapon pickup is
  removed targeted-by-GUID on the next services (bounded attempts).
- Follow mode reads any non-unarmed current weapon: melee/throwables
  count as loud. A fallback gun that spawned silenced with an unknown
  suppressor part can't be made loud (known parts only); that's
  bounded and logged, not looped on.
