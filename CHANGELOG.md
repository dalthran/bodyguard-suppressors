# Changelog

## 0.9.5 — 2026-12-18

Re-release of 0.9.4 with the built ASI included in the package (the first 0.9.4 upload was source-only). No code changes beyond the version number.

## 0.9.4 — 2026-12-18

- Fresh skeptical re-review pass (not a redo of the 0.9.1/0.9.3
  fixes; no unbounded retry/strip loop reintroduced). Loadout pool,
  suppression/holster following, kill-order draw, grant ladder and
  config keys unchanged. Host-compile verified only (g++
  -std=c++20 -Wall -Wextra -Werror, vise_plugin_init/shutdown
  exports present); NOT yet in-game tested.
- Unknown answers are no longer read as facts in two places the
  earlier passes missed: a failed current-weapon query in
  loadout enforcement no longer triggers an equip call or burns
  the bounded equip budget (it defers instead), and a failed
  attach-point query during the extra-weapon scan no longer
  reads as "no extra" — loadout confirmation defers rather than
  confirming on an unknown.
- Group discovery only counts guards actually noted, so a
  non-guard ped in the player's group (mission NPC / story ally)
  no longer suppresses the nearby-ped fallback forever. Nearby
  discovery no longer reject-caches a ped for 30 s on a transient
  native failure (relationship query failed, or coordinates
  unknown in the group-equal path); only definitive mismatches
  and known out-of-range positions are cached.
- Suppressor give-up state is per weapon/object again: Aftermath
  / alt / cached failure counts and gave-up flags now reset when
  the guard's weapon changes and when the weapon object is
  replaced. Before, a fallback or different weapon inherited the
  previous gun's exhausted known parts and its exact suppressor
  was never tried (discovery only). Budgets are still bounded —
  3 failures per part per weapon object.
- Fallback re-arm exhaustion is logged once when the bounded
  Stealth-collection attempts are spent and the guard is still
  unarmed (previously silent unless the last call itself failed).
- Config: ';' / '#' only start a comment at line start or after
  whitespace, so `guns = ES18; K17` is no longer silently
  truncated to ES18 (';' is also a list separator); a `guns`
  token of `all` expands mid-list; the list-full case no longer
  logs a valid gun as "unknown".
- Robustness/perf: a NaN or negative tick dt no longer hits an
  undefined uint64 cast (ignored; one tick's advance clamped to
  60 s), shutdown tolerates a null host / missing
  unregister_tick, a new assignment resets the extra-removal
  spacing timer, and serviceGuard reads the guard's current
  weapon once instead of up to three times.

## 0.9.3 — 2026-12-18

- R2 audit pass (H3, M2–M5, M10–M12, L1, plus fallback-cycle,
  delayed-confirm and compensator-state fixes); loadout pool,
  Aftermath fitting, follow suppressed/loud, holster matching and
  draw-on-kill-order (threat) behavior preserved, and the proven
  grant ladder/routes are kept rather than deleted.
- Grant transactions return typed outcomes (enqueued / refused /
  fault / no-CPed / no-inventory / unavailable / slot-exhausted).
  Only a refused submit may enter a strip stage; a guard who cannot
  accept the replacement keeps his weapon. Strip stages preflight
  first (identity, known current weapon, tx target resolves, free
  tx slot) and each carry class is stripped at most once per
  assignment (stage 1: classes 1+3, stage 2: only class 2).
  Fallback re-arm defers on an unknown equipped weapon instead of
  requesting the Stealth collection over it, and equips a carried
  firearm before requesting a collection.
- In-flight inventory-tx request/callback buffers are quarantined
  in static slots until ownership is verified (60 s expiry);
  grants defer when every slot is in flight instead of overwriting
  a buffer. Component-add arrays also moved off the stack.
- A known ped-group mismatch overrides stale PLAYER relationship
  flags (dismissed guards / story allies are not edited);
  relationship-only discovery still works when the group answer is
  unknown or absent. Group-size and current-weapon outputs are
  sentinel-validated, and non-finite coordinates are rejected.
- Suppressor adds are bounded: one outstanding add per
  guard/weapon-object/part, deadline set once, at most 3 adds per
  candidate even when adds are accepted but never materialize.
  Discovery trials confirm on a later service instead of
  same-tick add/check/remove, and presence probes are debited
  before probing (one generic trial probe per service). Candidate
  validation no longer caches a transient validity failure.
- Holster matching waits a 2.5 s grace after a guard draws, then
  rechecks threat/shooting/melee before holstering, so a Companion
  Overhaul kill order that draws him before the threat flag lands
  is not immediately undone.
- Fallback recovery rotations are capped (2); after that the guard
  stays on his fallback weapon instead of cycling
  fallback → rotate → strip → fallback. Compensator restore
  re-arms on verified suppression, cancels on a suppressed flip,
  logs once when its bounded attempts give up, and per-object
  state resets when the weapon object is replaced.

## 0.9.2 — 2026-12-18

- Never holster a guard who is responding to a threat: a guard
  drawn for a Companion Overhaul kill order (player holstered,
  guard not yet shooting) was being re-holstered by holster
  matching. He now stays drawn until the fight is over, then
  matches your holster again.

## 0.9.1 — 2026-12-18

- Safety/perf pass over the 2026-12-18 review (findings 1, 2, 7, 8,
  9, 10, 11, 16, 17); holster matching and loadout policy unchanged.
  Guard identity/membership is revalidated immediately before every
  equipment edit (current player, partner, and dismissed followers
  are dropped untouched; protagonist changes invalidate the cache).
  No weapon strip happens unless the replacement route is actually
  available, an accepted grant only proves the route once ownership
  is verified, and recovery (Stealth collection) starts immediately
  after the last real stage with the result checked and verified.
  Extra-weapon removal is GUID-identity-verified with no broad
  category strip, and an accepted extra no longer masks later
  pickups. Array/catalog headers are consistency-checked and tx
  buffers live in a static ring. Refused suppressor/stock-muzzle/
  equip removals are capped per guard with backoff and only log
  success once verified. Failed native queries read as "unknown",
  never as loud/absent/not-a-player; fitted parts are only recorded
  when verified on the weapon. Discovery and pruning share the scan
  frame budget with rotating cursors, and perf lines break down
  discovery/prune/service. Losing the pilot guard elects a new one
  instead of stalling grants. Logs distinguish requested, accepted,
  and verified, and a tick fault is logged once.

## 0.9.0 — 2026-12-18

- Guards match your holster: holster your gun and confirmed guards
  put theirs away (fists spec selected as current; the assigned gun
  stays owned and concealed), draw and they draw. Debounced with the
  suppression flip, staggered per guard, bounded holster attempts.
  Never holsters a guard who is shooting, in melee, or in a vehicle,
  or while you're wanted — a fight starting means Kerosene's AI
  draws on its own and the mod re-checks instead of fighting it. A
  fresh squad hired while you're holstered draws briefly to get
  fitted, then puts guns away. `match_holster = false` in the ini
  restores guns-always-out. Works in every suppression mode.

## 0.8.1 — 2026-12-18

- Fixed the small hitch when swapping suppressed→loud: squad flips
  are staggered one guard per 100 ms scan, the known fitted
  suppressor part is removed directly without probing, loadout
  enforcement is skipped during flips, removal confirms in the same
  service, and the ES18 compensator refit is deferred ~1.5 s.

## 0.8.0 — 2026-12-18

- Suppression follows the player: draw a suppressed gun and guards
  get Aftermath suppressors; draw a loud gun and suppressors come off
  (ES18 stock compensator restored). Holstering is sticky; flips are
  debounced (500 ms default) and wake the squad immediately.
- Optional `bodyguard-suppressors.ini` beside the ASI: `mode`
  (follow / always_suppressed / always_loud), `guns` pool (subset,
  order, duplicates), `debounce_ms`. No file = defaults.

## 0.7.0 — 2026-12-18

First public release.

- Every Kerosene bodyguard is re-armed with one suppressed,
  concealable automatic: Girardi ES18, Klose K17 MCD, Deever Tech
  DSG, Wortham W-10, or Zhang Wu Type 9, assigned round-robin so a
  squad carries a mix.
- Aftermath suppressors fitted by exact part hash (the DSG takes
  its unbranded suppressor); the ES18's stock compensator is
  removed first.
- Works with any Kerosene Bodyguards > Weapons setting and any
  guard type; the story partner's loadout is never touched.
- Suppressors apply almost instantly after hiring, with throttled
  scans so there's no FPS hitching.
- Requires VISE and Kerosene. Game build 1.0.2.1 (the inventory
  grant route is fingerprint-gated to that build).
