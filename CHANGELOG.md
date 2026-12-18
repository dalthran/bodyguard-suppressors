# Changelog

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
