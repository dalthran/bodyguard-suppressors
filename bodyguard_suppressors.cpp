// bodyguard-suppressors -- VISE native ASI companion for Kerosene bodyguards.
//
// Problem: Kerosene 0.13.5 Bodyguards > Weapons only offers the game's
// cheat collections (Basic/Gunslinger/Heavy/Stealth/Unarmed via
// LOADOUT_CHEAT_*_WEAPONS). Even "Stealth" spawns unsuppressed long guns
// (verified in game 2026-12-18). There is no stock suppressor toggle or
// custom guard loadout, and forking Kerosene would be overwritten by its
// near-daily alpha updates, so this companion runs beside it instead:
// install to vodka-win64\plugins\ next to fish-market.asi.
//
// v0.9.4 is a fresh skeptical re-review pass: unknown current-weapon
// answers no longer trigger an equip or confirm a loadout, group
// discovery only counts noted guards, transient nearby failures are
// not reject-cached, and per-weapon suppressor give-up state resets
// when the weapon (object) changes. See CHANGELOG.md.
// v0.9.3 is the R2 audit pass (H3, M2-M5, M10-M12, L1 plus fallback /
// delayed-confirm / compensator state fixes): typed tx outcomes with
// preflight before any strip, each carry class stripped at most once
// per assignment, in-flight tx slots quarantined instead of ring-
// reused, bounded deadline-once component adds, delayed discovery
// confirmation, holster grace after a guard draws, and a known group
// mismatch overriding stale relationship flags. The proven grant
// ladder and routes are kept, not deleted.
// v0.9.1 is a safety/perf pass over the 2026-12-18 review (findings
// 1,2,7,8,9,10,11,16,17): identity/membership is revalidated before
// every mutation, no strip happens without an available replacement
// route, unknown native answers are never read as loud/absent, refused
// removals are bounded with backoff, discovery/pruning share the frame
// budget, and logs only claim what was verified. Policy unchanged.
//
// Loadout policy (v0.9.0): every guard gets exactly one concealable
// automatic: a machine pistol or one of the three sidearm SMGs. Guards
// are assigned round-robin from this pool so a squad carries a mix
// rather than five copies of the same gun. Suppression follows the
// player by default: draw a suppressed gun and the squad's guns get
// Aftermath suppressors; draw a loud gun and the suppressors come off
// (the ES18's stock compensator goes back on). Holstering is sticky
// for suppression -- the last gun state stands until another gun is
// drawn -- but since v0.9.0 the squad also matches the player's
// holster: holster your gun and confirmed guards put theirs away
// (selecting the fists spec as current; the assigned gun stays owned
// and concealed), draw and they draw. Guards are never holstered
// while shooting / in melee / in a vehicle / while the player is
// wanted / responding to a threat (e.g. a Companion Overhaul
// kill order, where he must draw even if you are holstered),
// and a guard only holsters once his loadout and suppressor
// state are confirmed (fitting needs the gun in hand), so a fresh
// squad hired while you are holstered draws briefly, gets fitted,
// then puts guns away. Changes are debounced (default 500 ms) so
// weapon-wheel flicking does not churn the squad. An optional
// bodyguard-suppressors.ini beside the ASI can pin the mode
// (follow / always_suppressed / always_loud), pick the gun pool
// (subset/order/duplicates of the five below), set the debounce, and
// turn holster matching off (match_holster = false):
//   Girardi ES18 (burst machine pistol), Klose K17 MCD (full-auto machine
//   pistol), Deever Tech DSG (burst sidearm SMG), Wortham W-10 (micro
//   SMG), Zhang Wu Type 9 (machine-pistol SMG).
// Weapon keys are the verified 1.0.2.1 catalog keys from VISE
// plugins/vise-menu/src/weapon_catalog.hpp. A candidate is only used if
// WEAPON::IS_WEAPON_VALID and WEAPON::_IS_WEAPON_CONCEALABLE both pass at
// runtime (SMG entries must also pass WEAPON::_IS_WEAPON_S_M_G), so a
// catalog/data change cannot silently put a longarm back on a guard.
//
// How it works (all game natives VISE 0.8.0 / natives.1.0.2.1.json,
// signatures from VISE docs/re-deep + vise-menu natives.hpp; handles =
// 2 cells):
//   1. Find guards (discovery every 1 s):
//      a. Player's CPedGroup members (PED::GET_PED_GROUP_INDEX on the
//         player -> GET_GROUP_SIZE / GET_PED_AS_GROUP_MEMBER), when the
//         player leads or is in that group.
//      b. Fallback: nearby peds (PED::GET_PED_NEARBY_PEDS) whose
//         relationship group AND home/default group are both PLAYER
//         (0x6F0783F5) -- that is where Kerosene's makeOurs moves guards
//         (hire/recruit/reload, re-applied every 2 s).
//      The story partner (PLAYER::_GET_PARTNER_PED) is explicitly
//      excluded: replacing a guard's whole loadout is not something to
//      do to Jason/Lucia by accident. Detection source is logged per
//      guard so the first in-game test shows which path finds guards.
//   2. Enforce the assigned loadout. VISE::_GIVE_ITEM_TO_PED was
//      refused at every ladder stage in game (v0.2.0/v0.3.0,
//      accepted=0), so v0.4.0 grants via Scarlett's weapon inventory
//      transaction (vise-menu submit_weapon_acquire, fingerprint-
//      gated RVAs), one pilot guard at a time until a route is
//      proven: tx; strip longarm/class-1 (3/1) then tx; strip
//      class-2 then tx; legacy fit=2 as a last resort. Typed tx
//      outcomes + preflight gate every strip, and each carry class
//      is stripped at most once per assignment. Carry caps
//      still apply to tx validate, hence the strip staging.
//      If every route is refused (or accepted but never lands) the
//      guard enters recovery immediately: the Stealth cheat
//      collection (the proven Kerosene route,
//      _GIVE_WEAPON_COLLECTION_TO_PED) is requested, checked, and
//      verified in hand so nobody is left unarmed, his current gun
//      is suppressed as a fallback, and grants pause with backoff
//      instead of rotating forever. Once the assigned gun is owned,
//      extras are removed targeted by GUID, the gun is made current
//      and its ammo refilled.
//
//   FPS / latency: v0.2.0 scanned every 500 ms, serviced every guard,
//   ran the nearby-ped fallback and logged every give attempt --
//   17-52 ms tick hitches in vise.log. The throttles that fixed that
//   (2 guards serviced per scan round-robin, nearby fallback only
//   when the group path finds nobody and at most every 15 s,
//   reject-cached, confirmed+silenced recheck every 10 s, 1 discovery
//   trial per service, grants logged only on stage changes / success
//   / final refusal) are all still in place. v0.6.0 verified in game
//   (all suppressors fitted, FPS fine) but took a while: every stage
//   transition (grant landing, equip, stock-muzzle removal, fit
//   confirm) was quantized to a flat 4 s service delay, grants were
//   serialized 3 s apart, and discovery only ran every 5 s. v0.7.0
//   keeps the per-scan work cap but wakes pending guards after
//   ~400 ms, scans at 250 ms while any guard is unfinished (1 s
//   idle), discovers every 1 s, and serializes inventory-tx grants
//   500 ms apart (the legacy give-item route keeps its 3 s gap --
//   its token scan was the hitch). Suppressor failure counting is
//   time-gated (>=1.2 s between counted failures) so the faster
//   wake-ups cannot give up on a part sooner than v0.6.0 would in
//   wall-clock terms that matter for a lagging silenced flag.
//   3. Fit an Aftermath Suppressor to the assigned gun (exact part
//      hash per pool gun from the 1.0.2.1 item catalog via Kerosene's
//      weapon_mods_catalog.inc; DSG's only suppressor is unbranded).
//      ES18 (v0.6.0): its muzzle slot is factory-occupied by a
//      base-flagged Girardi Compensator -- the only pool gun so
//      equipped, and the only one that stayed unsuppressed in v0.5.0
//      -- so the compensator is removed first, with the Deever Tech
//      suppressor as alternate. A part is only given up after 3
//      distinct failures (v0.5.0 poisoned the route session-wide on
//      one same-frame check), and a fitted part is left in place
//      while the silenced flag is confirmed on a later service.
//      Discovery behind that is throttled hard (24 catalog entries,
//      >=1.5 s between chunks, 1 trial/service, cached catalog
//      header, batched offsets) after the
//      v0.5.0 100-entry chunks caused recurring hitching; scan time
//      over 3 ms is logged (throttled) as a perf line.
//      If the known parts won't silence a weapon type, fall back
//      to discovery: if
//      WEAPON::_IS_PED_CURRENT_WEAPON_SILENCED is already true, done.
//      Otherwise fit a suppressor component to the weapon object
//      (WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX +
//      WEAPON::_ADD_WEAPON_OBJECT_COMPONENTS). Suppressor component
//      hashes are not hardcoded anywhere in the exe (data-driven
//      catalog), so they are discovered at runtime: enumerate the
//      weapon's valid modifications
//      (WEAPON::_GET_MODIFICATIONS_OF_WEAPON_ITEM) -- which returned
//      no list in game (v0.3.0), so v0.4.0 logs the distinguishing
//      failure values and falls back to walking the mod-item catalog
//      with _CAN_WEAPON_GUID_ACCEPT_COMPONENT against the guard's
//      weapon GUID -- then try each
//      not-already-fitted mod, keep the one that makes
//      _IS_PED_CURRENT_WEAPON_SILENCED true, remove the rest
//      (WEAPON::_REMOVE_WEAPON_OBJECT_COMPONENT). The winning
//      weapon->suppressor pair is cached. A pool gun with no suppressor
//      mod is rejected for that guard and the next pool gun is assigned.
//
// scrArray layout (vise-menu scarlett_runtime.cpp, managed u32 arrays):
// count u32 @+0x08, capacity u32 @+0x0C, stride u32 @+0x10, inline data
// @+0x28. For the ADD call we copy the game-allocated modifications array
// header verbatim into our buffer, set count=1 and data[0]=candidate, so
// any unknown header fields keep game-written values. All game-memory
// reads are VirtualQuery-validated + SEH-guarded on MSVC, same pattern as
// lightsaber force.hpp nearby scan.
//
// Log lines are prefixed [bodyguard-suppressors] in vise.log.

#include <vise.h>

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace {

#if defined(_WIN32)
HMODULE module{};  // set in DllMain; config ini lives beside the ASI
#endif

using Word = uint64_t;

// ---- tunables -------------------------------------------------------------
constexpr uint64_t kScanMs = 1000;         // idle scan gate
constexpr uint64_t kActiveScanMs = 250;    // scan gate while work pending
constexpr uint64_t kTransitionScanMs = 100;  // squad flip: 1 guard / scan
constexpr uint64_t kFlipStaggerMs = 120;     // per-guard flip wake stagger
constexpr uint64_t kDiscoveryMs = 1000;    // group discovery cadence
constexpr uint64_t kNearbyMs = 15000;      // nearby fallback, group-empty only
constexpr size_t kNearbyChecksPerScan = 8;   // candidate native checks cap
constexpr size_t kDiscoveryNewPerScan = 4;   // new-guard validations / scan
constexpr size_t kPruneAlivePerRun = 8;      // alive() checks / prune run
constexpr double kScanBudgetMs = 4.0;        // defer service past this
constexpr uint64_t kNonGuardCacheMs = 30000; // nearby reject cache lifetime
constexpr float kNearbyRangeM = 40.0f;     // fallback detection radius
constexpr bool kNearbyFallback = true;     // PLAYER-group nearby peds
constexpr size_t kServicePerScan = 2;      // guards serviced per scan (RR)
constexpr uint64_t kPendingWakeMs = 400;   // wake-up while a stage settles
constexpr uint64_t kConfirmedRecheckMs = 10000;  // guard in desired state
constexpr uint64_t kFallbackRecheckMs = 15000;   // fallback guard, desired state
constexpr size_t kMaxTrialModsPerService = 1;  // discovery trial (hitch)
constexpr size_t kCatalogChunkEntries = 24;  // catalog entries / chunk (was 100)
constexpr uint64_t kCatalogChunkGapMs = 1500;  // min gap between chunks
constexpr int kSuppressorMaxFailures = 3;  // failures before a part is given up
constexpr uint64_t kSuppressorFailureGapMs = 1200;  // min gap between counted failures
constexpr uint64_t kNoSuppressorRetryMs = 60000;  // weapon w/o suppressor
constexpr uint64_t kTxGiveGapMs = 500;       // inventory-tx grants apart
constexpr uint64_t kGiveGlobalGapMs = 3000;  // legacy give-item grants apart
constexpr uint64_t kGiveRetryMs = 8000;      // per-guard grant retry base
constexpr uint64_t kGiveBackoffCapMs = 120000;
constexpr uint64_t kGrantPauseMs = 180000;   // all routes refused: pause
constexpr int kGiveAttemptsPerStage = 2;     // then next ladder stage
constexpr uint64_t kTxSlotQuarantineMs = 60000;  // in-flight tx buffer hold
constexpr uint64_t kFitConfirmMs = 1500;     // add deadline, set once
constexpr uint64_t kTrialConfirmMs = 1500;   // discovery trial confirm delay
constexpr uint64_t kHolsterGraceMs = 2500;   // after guard draws (M11)
constexpr int kMaxFallbackRotations = 2;     // then stay on fallback gun
constexpr uint32_t kPlayerGroupHash = 0x6F0783F5u;  // "PLAYER" rel group
constexpr uint32_t kWeaponUnarmed = 0xA2719263u;    // WEAPON_UNARMED (legacy)
constexpr uint32_t kWeaponSpecUnarmed = 0x5595784Fu;  // weaponspec_unarmed_default (fists)
    // v0.4.0 loop root cause: the fists spec occupies an attach slot on
    // every guard and was treated as an "extra weapon" that carry-class
    // removal can never clear (class 0/none), so enforceLoadout
    // strip/re-granted forever and never reached suppressor fitting.
// Safety-net re-arm if every grant route is refused: the same cheat
// collection Kerosene's Stealth option uses. Hashes are joaat32
// (algorithm verified against PLAYER/WEAPON_UNARMED/lo_police_officer).
constexpr uint32_t kStealthCollection = 0xDCEF21B9u;  // LOADOUT_CHEAT_STEALTH_WEAPONS
constexpr uint32_t kLoadoutReason = 0x066532DDu;      // "LoadOut"

// Concealable automatic pool, assigned round-robin. Keys verified in the
// VISE 1.0.2.1 weapon catalog; concealability (and SMG group for the SMG
// entries) is re-checked with game natives before a candidate is used.
struct LoadoutWeapon {
    uint32_t key;
    const char* name;
    bool smg;  // must also pass WEAPON::_IS_WEAPON_S_M_G
    uint32_t ammo;  // catalog default for the inventory transaction
    uint32_t aftermath;  // Aftermath Suppressor part hash for this gun
    uint32_t stockMuzzle;  // base-flagged stock muzzle part to remove first
    uint32_t altSuppressor;  // second suppressor option if Aftermath fails
};
// Aftermath hashes from Kerosene's weapon_mods_catalog.inc (generated
// from the 1.0.2.1 item catalog, muzzle slot per gun; ES18 chain
// re-verified 2026-12-18 against the compiled catalog in Kerosene
// 0.13.5 Kerosene.asi). The DSG has no branded suppressors: its only
// muzzle suppressor is the unbranded "Suppressor" 0xACC192B1.
// ES18 is the only pool gun whose muzzle slot is occupied from the
// factory: base-flagged Girardi Compensator 0x9377E92E (the ES9 shares
// the slot/parts with no base muzzle part). v0.5.0 in game: every
// other gun silenced, ES18 did not -- the object-component add
// plausibly refuses while the compensator occupies the slot, so it
// is removed before fitting. ES18's only other suppressor is the
// Deever Tech 0x42B2465F, tried if Aftermath still won't silence.
constexpr LoadoutWeapon kLoadoutPool[] = {
    {0xB46F4EFEu, "Girardi ES18", false, 150, 0x50C0E27Cu,
     0x9377E92Eu, 0x42B2465Fu},
    {0x58A6DAA2u, "Klose K17 MCD", false, 150, 0x4CDD20B8u, 0, 0},
    {0x3B209582u, "Deever Tech DSG", true, 250, 0xACC192B1u, 0, 0},
    {0x241C85A2u, "Wortham W-10", true, 250, 0xABE5BE21u, 0, 0},
    {0x817F229Bu, "Zhang Wu Type 9", true, 250, 0x724FB99Du, 0, 0},
};
const LoadoutWeapon* poolWeapon(uint32_t key) {
    for (const auto& w : kLoadoutPool)
        if (w.key == key) return &w;
    return nullptr;
}
constexpr size_t kLoadoutPoolSize =
    sizeof(kLoadoutPool) / sizeof(kLoadoutPool[0]);

// ---- natives (hashes verified against natives.1.0.2.1.json) --------------
enum Native : Word {
    nPlayerPed = 0x6471F11FF69D8A77ull,        // PLAYER::PLAYER_PED_ID () -> Ped
    nExists = 0xD1F0E9882BD42914ull,           // ENTITY::DOES_ENTITY_EXIST (E) -> b
    nDead = 0x18AFB44582A4E077ull,             // ENTITY::IS_ENTITY_DEAD (E) -> b
    nCoords = 0x6C660BB25792A0F9ull,           // ENTITY::GET_ENTITY_COORDS (E,b) -> Vec3
    nGroupIndex = 0x4B18598A0E9D1ECCull,       // PED::GET_PED_GROUP_INDEX (Ped) -> Group
    nGroupExists = 0x060BF4418394F3DDull,      // PED::DOES_GROUP_EXIST (Group) -> b
    nGroupSize = 0xA35F65BA7219601Cull,        // PED::GET_GROUP_SIZE (Group,i32*,i32*)
    nGroupMember = 0x30DC1268AEBAAB7Cull,      // PED::GET_PED_AS_GROUP_MEMBER (Group,i32) -> Ped
    nGroupLeader = 0x2A016C13A3319724ull,      // PED::GET_PED_AS_GROUP_LEADER (Group) -> Ped
    nNearbyPeds = 0x8173B594DC070A03ull,       // PED::GET_PED_NEARBY_PEDS (Ped,void*,i32 -1)
    nRelGroup = 0x9D26A0FB82422FB7ull,         // PED::GET_PED_RELATIONSHIP_GROUP_HASH (Ped) -> u32
    nRelGroupDefault = 0xE84E1C71BD022F0Full,  // PED::GET_PED_RELATIONSHIP_GROUP_DEFAULT_HASH (Ped) -> u32
    nIsPlayer = 0x73934974EDACB3CBull,         // PED::IS_PED_A_PLAYER (Ped) -> b
    nCurrentWeapon = 0x465FE2ABC5781BB4ull,    // WEAPON::GET_CURRENT_PED_WEAPON (Ped,u32*,i32 attach,b) -> b
    nWeaponEntity = 0x650F4A03C4C6F56Cull,     // WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX (Ped,i32 attach) -> Object
    nSilenced = 0x272EFAD142263DCAull,         // WEAPON::_IS_PED_CURRENT_WEAPON_SILENCED (Ped) -> b
    nWeaponMods = 0xEA6BBD45D8A1E164ull,       // WEAPON::_GET_MODIFICATIONS_OF_WEAPON_ITEM (u32, scrArray**) -> b
    nAddComponents = 0x7EB4D8252084C7E1ull,    // WEAPON::_ADD_WEAPON_OBJECT_COMPONENTS (Object, scrArray*) -> b
    nRemoveComponent = 0x097C22FBD51D88D4ull,  // WEAPON::_REMOVE_WEAPON_OBJECT_COMPONENT (Object,u32) -> b
    nModOnWeapon = 0x0BBE7D0D80981DB3ull,      // WEAPON::_IS_WEAPON_MOD_ON_WEAPON_OBJECT (Object,u32) -> b
    nPartnerPed = 0xDA47D31E9BE29968ull,       // PLAYER::_GET_PARTNER_PED () -> Ped
    nWeaponValid = 0xA30CCB4C6C838EE9ull,      // WEAPON::IS_WEAPON_VALID (u32) -> b
    nWeaponConcealable = 0x86E1DE5EAF482B6Full,  // WEAPON::_IS_WEAPON_CONCEALABLE (u32) -> b
    nWeaponSmg = 0xA3A19F618E10F58Dull,        // WEAPON::_IS_WEAPON_S_M_G (u32) -> b
    nHasWeapon = 0x770BD74372134FD0ull,        // WEAPON::HAS_PED_GOT_WEAPON (Ped,u32,i32,b) -> b
    nCarryingWeapon = 0x2BD74AAD0D65E791ull,   // WEAPON::IS_PED_CARRYING_WEAPON (Ped,u32) -> b
    nSetCurrentWeapon = 0xAB6883F352096D4Dull, // WEAPON::SET_CURRENT_PED_WEAPON (Ped,u32,b forceInHand,i32 attach,b,b,i32)
    nShooting = 0x32F80E5ECB9E97D7ull,        // PED::IS_PED_SHOOTING (Ped) -> b
    nMeleeCombat = 0xE152AEA6B1DF64D3ull,     // PED::IS_PED_IN_MELEE_COMBAT (Ped) -> b
    nRespondingThreat = 0xBCC0D32988ADA440ull,  // PED::IS_PED_RESPONDING_TO_THREAT (Ped) -> b
    nInVehicle = 0xE2DA35F466854298ull,       // PED::IS_PED_IN_ANY_VEHICLE (Ped,b,b,b) -> b
    nWanted = 0xF6740262543ACD06ull,          // PLAYER::GET_PLAYER_WANTED_LEVEL (Ped) -> i32
    nRefillAmmo = 0x543FAA0BF5D54848ull,       // WEAPON::_REFILL_AMMO_IN_CURRENT_PED_WEAPON (Ped) -> b
    nRemoveWeaponsOfCategory = 0xB6BD7F776A5B4AECull,  // WEAPON::_REMOVE_ALL_PED_WEAPONS_OF_CATEGORY (Ped,i32 carryClass,u32 unused)
    // VISE synthetic native (core/include/vise/item_give.hpp), not a game
    // native: (Ped,u32 item,i32 count,i32 fit) -> i32 accepted. fit 2 =
    // swap and remove the replaced item. The grant lands a few frames
    // later; poll HAS_PED_GOT_WEAPON / IS_PED_CARRYING_WEAPON.
    nGiveItem = 0x5649534547495631ull,         // VISE::_GIVE_ITEM_TO_PED
    nGiveCollection = 0x338DA2FB7665FB50ull,   // WEAPON::_GIVE_WEAPON_COLLECTION_TO_PED (h,u32,u32)
    nWeaponGuid = 0xC498B5E24B6DE1D7ull,      // WEAPON::_GET_CURRENT_PED_WEAPON_GUID (Ped,Guid*) -> b
    nCanAcceptComponent = 0xD7FA81D97726E299ull,  // WEAPON::_CAN_WEAPON_GUID_ACCEPT_COMPONENT (i32 invId,Guid*,u32) -> b
    nInventoryId = 0x5C09919CEC2DCB5Dull,      // INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED (Ped) -> i32
    nAmmoTypes = 0xCAFAF0FE05C5742Dull,        // WEAPON::_GET_AMMO_TYPES_FOR_WEAPON_ITEM (u32,scrArray**) -> b (probe)
    nGuidAtAttach = 0xA71ADD9A96D61DDEull,    // WEAPON::GET_PED_WEAPON_GUID_AT_ATTACH_POINT (Ped,Guid*,i32 attach,b) -> b
    nRemoveWeaponByGuid = 0x6E7EEB7AAE3C48EAull,  // WEAPON::_REMOVE_WEAPON_FROM_PED_BY_GUID (Ped,Guid*,u32 reason) -> i32
    // NOT called: 0xCAC8B3FE410DB19E (GIVE_LOADOUT_TO_PED /
    // _GIVE_WEAPON_ITEM_TO_PED) -- VISE docs conflict, ABI looks like
    // an async task native needing a task token + pinned task, which
    // a native ASI cannot supply safely. Probing it with token 0
    // risks the heap-scan crash VISE's item_give guards against.
};

struct Entity {
    Word lo{}, hi{};
    explicit operator bool() const { return lo || hi; }
    bool operator==(const Entity&) const = default;
    bool operator<(const Entity& o) const {
        return lo != o.lo ? lo < o.lo : hi < o.hi;
    }
};
struct Vec3 { float x{}, y{}, z{}; };

struct Result {
    vise_status_t status = VISE_ERR_INTERNAL;
    uint32_t count = 0;
    Word first = 0, second = 0;
    bool ok(unsigned n = 1) const { return status == VISE_OK && count >= n; }
    bool yes() const { return ok() && uint32_t(first) != 0; }
    Entity entity() const { return ok(2) ? Entity{first, second} : Entity{}; }
    std::optional<Vec3> vec() const {
        if (!ok(2)) return {};
        Vec3 v{std::bit_cast<float>(uint32_t(first)),
               std::bit_cast<float>(uint32_t(first >> 32)),
               std::bit_cast<float>(uint32_t(second))};
        if (!std::isfinite(v.x) || !std::isfinite(v.y) ||
            !std::isfinite(v.z) || std::abs(v.x) > 32768 ||
            std::abs(v.y) > 32768 || std::abs(v.z) > 2700 ||
            (v.x == 0 && v.y == 0 && v.z == 0))
            return {};
        return v;
    }
};

// Guarded copy out of game memory (same pattern as lightsaber force.hpp).
bool readable(uintptr_t addr, size_t bytes) {
    if (addr < 0x10000 || bytes == 0 || addr + bytes < addr) return false;
#if defined(_WIN32)
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(reinterpret_cast<const void*>(addr), &mbi, sizeof mbi))
        return false;
    if (mbi.State != MEM_COMMIT ||
        (mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD)))
        return false;
    const uintptr_t regionEnd =
        reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
    return addr + bytes <= regionEnd;
#else
    return true;  // host-side tests use real buffers
#endif
}
bool copyGuarded(void* dst, uintptr_t src, size_t bytes) {
    if (!readable(src, bytes)) return false;
#if defined(_MSC_VER)
    __try {
        std::memcpy(dst, reinterpret_cast<const void*>(src), bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
#else
    std::memcpy(dst, reinterpret_cast<const void*>(src), bytes);
    return true;
#endif
}


// ---- inventory weapon transaction (vise-menu submit_weapon_acquire) -----
// v0.3.0 in game: every VISE::_GIVE_ITEM_TO_PED ladder route was refused
// for Kerosene guards (accepted=0). vise-menu's fallback for the player
// is Scarlett's weapon inventory transaction, ported here verbatim
// (scarlett_runtime.cpp:735-793,2082-2094): resolve CPed from the native
// handle, read packed ECS id at CPed+0x9C, fetch CInventory, submit a
// WeaponAcquireRequest to the embedded CWeaponInventory at inv+0x190.
// tx != invalid sentinel means enqueue accepted only; ownership is
// polled via HAS_PED_GOT_WEAPON as before. RVAs are 1.0.2.1-specific:
// callers must fingerprint-gate the image (size+timestamp) first.
constexpr uintptr_t kRvaPedResolve = 0x0526E340;
constexpr uintptr_t kRvaInventoryById = 0x004DD470;
constexpr uintptr_t kRvaWeaponTxSubmit = 0x02EE4C60;
constexpr uintptr_t kRvaWeaponInvalidTx = 0x0AB3CD80;
constexpr uintptr_t kRvaModItemCatalog = 0x0AB83EB8;
constexpr uintptr_t kRvaItemDatabaseBase = 0x0AB83EC0;
constexpr uint64_t kScarlettImageSize = 0x0B06D000ull;
constexpr uint32_t kScarlettTimestamp = 0x6AF783D4u;

struct alignas(16) WeaponAcquireRequest {
    uint8_t reserved[0x28];
    uint64_t slot_override;       // +0x28 = 0x100000001
    uint8_t context[0x34];
    uint32_t weapon_key;          // +0x64
    uint32_t source_context;      // +0x68 = 0
    uint32_t source_inventory;    // +0x6C = 0
    uint32_t reason;              // +0x70 = 0xE5191663
    uint32_t ammo_quantity;       // +0x74
    uint32_t slot_key;            // +0x78 = 0xA1212100 (SLOTID_NONE)
    uint32_t reserved_after_slot; // +0x7C = 0
    uint8_t flags[8];             // +0x80 = 0
    uint8_t pad_tail[8];
};
static_assert(sizeof(WeaponAcquireRequest) == 0x90);

// Typed transaction outcomes (H3): callers must not treat every
// failure as "strip wider". Only `refused` (submit ran, sentinel
// unchanged -- carry cap is plausible) may advance to a strip stage.
// noCped/noInventory/fault/unavailable abort strip escalation;
// slotExhausted defers without consuming an attempt.
enum class TxOutcome {
    ready,          // preflight only: target resolved, nothing submitted
    enqueued,       // submit accepted (ownership still unverified)
    refused,        // submit ran, tx sentinel unchanged
    fault,          // SEH fault: route disabled for the session
    noCped,         // guard handle did not resolve
    noInventory,    // no CInventory for this guard
    unavailable,    // route down (fingerprint/base/host build)
    slotExhausted,  // all in-flight slots quarantined: defer
};
struct TxResult {
    TxOutcome outcome = TxOutcome::unavailable;
    uint32_t tx = 0;
    int stageCode() const {  // legacy log codes
        switch (outcome) {
            case TxOutcome::enqueued: return 0;
            case TxOutcome::fault: return 1;
            case TxOutcome::noCped: return 2;
            case TxOutcome::noInventory: return 3;
            case TxOutcome::refused: return 4;
            case TxOutcome::ready: return 5;
            case TxOutcome::slotExhausted: return 6;
            case TxOutcome::unavailable: return 7;
        }
        return 7;
    }
};
const char* txOutcomeName(TxOutcome o) {
    switch (o) {
        case TxOutcome::ready: return "ready";
        case TxOutcome::enqueued: return "enqueued";
        case TxOutcome::refused: return "refused";
        case TxOutcome::fault: return "fault";
        case TxOutcome::noCped: return "no-cped";
        case TxOutcome::noInventory: return "no-inventory";
        case TxOutcome::unavailable: return "unavailable";
        case TxOutcome::slotExhausted: return "slot-exhausted";
    }
    return "?";
}

#if defined(_WIN32)
bool executableAt(uintptr_t addr) {
    MEMORY_BASIC_INFORMATION mbi{};
    if (!VirtualQuery(reinterpret_cast<const void*>(addr), &mbi, sizeof mbi))
        return false;
    return mbi.State == MEM_COMMIT &&
           (mbi.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ |
                           PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY));
}
#else
bool executableAt(uintptr_t) { return false; }
#endif

// In-flight tx slots (M3): request/callback buffers live in static
// slots, never on the stack, and a submitted slot is quarantined --
// never ring-reused -- until ownership for that guard+weapon is
// verified (releaseTxSlots) or the quarantine expires. Buffer
// lifetime past submit is unverified, so when every slot is in
// flight the grant defers (slotExhausted) instead of overwriting a
// buffer the engine may still hold.
struct TxSlot {
    alignas(16) WeaponAcquireRequest req{};
    alignas(16) uint64_t callback[13]{};
    uint32_t tx = 0;
    bool inFlight = false;
    uint64_t submittedMs = 0;
    Entity guard{};
    uint32_t weapon = 0;
};
TxSlot txSlots[8]{};
void expireTxSlots(uint64_t nowMs) {
    for (auto& slot : txSlots)
        if (slot.inFlight &&
            nowMs - slot.submittedMs >= kTxSlotQuarantineMs)
            slot = TxSlot{};
}
bool txSlotAvailable(uint64_t nowMs) {
    expireTxSlots(nowMs);
    for (const auto& slot : txSlots)
        if (!slot.inFlight) return true;
    return false;
}
void releaseTxSlots(Entity guard, uint32_t weapon) {
    for (auto& slot : txSlots)
        if (slot.inFlight && slot.guard == guard &&
            slot.weapon == weapon)
            slot = TxSlot{};
}

// POD-only so MSVC __try compiles under /EHsc (no destructors in scope).
struct TxTarget {
    void* weaponInventory = nullptr;  // inv + 0x190
    uint32_t invalidTx = 0;
    TxOutcome outcome = TxOutcome::unavailable;
};
TxTarget resolveTxTarget(uintptr_t base, Entity ped) {
    TxTarget out;
#if defined(_MSC_VER)
    __try {
        using ResolveFn = void* (*)(const Entity*);
        using InventoryFn = void* (*)(uint32_t);
        alignas(16) Entity pedCopy = ped;
        if (!copyGuarded(&out.invalidTx, base + kRvaWeaponInvalidTx, 4)) {
            out.outcome = TxOutcome::unavailable;
            return out;
        }
        void* cped = reinterpret_cast<ResolveFn>(base + kRvaPedResolve)(
            &pedCopy);
        if (!cped || (reinterpret_cast<uintptr_t>(cped) & 0xF) != 0 ||
            !readable(reinterpret_cast<uintptr_t>(cped) + 0x9C, 4)) {
            out.outcome = TxOutcome::noCped;
            return out;
        }
        uint32_t entityId = 0;
        if (!copyGuarded(&entityId,
                         reinterpret_cast<uintptr_t>(cped) + 0x9C, 4) ||
            entityId == 0) {
            out.outcome = TxOutcome::noCped;
            return out;
        }
        void* inv =
            reinterpret_cast<InventoryFn>(base + kRvaInventoryById)(entityId);
        if (!inv || (reinterpret_cast<uintptr_t>(inv) & 0xF) != 0 ||
            !readable(reinterpret_cast<uintptr_t>(inv) + 0x190, 0x10)) {
            out.outcome = TxOutcome::noInventory;
            return out;
        }
        out.weaponInventory = static_cast<char*>(inv) + 0x190;
        out.outcome = TxOutcome::ready;
        return out;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out.weaponInventory = nullptr;
        out.outcome = TxOutcome::fault;
        return out;
    }
#else
    (void)base; (void)ped;
    return out;  // host syntax-check build: route unavailable
#endif
}
// Non-mutating preflight (H3): resolve this guard's CPed/inventory
// before any strip is even considered. A guard who cannot accept the
// replacement keeps his current weapon.
TxOutcome preflightTx(uintptr_t base, Entity ped) {
    if (!base) return TxOutcome::unavailable;
    return resolveTxTarget(base, ped).outcome;
}

TxResult submitWeaponAcquire(uintptr_t base, Entity ped, uint32_t weaponKey,
                             uint32_t ammo, uint64_t nowMs) {
    TxResult out;
    if (!base) {
        out.outcome = TxOutcome::unavailable;
        return out;
    }
    expireTxSlots(nowMs);
    TxSlot* slot = nullptr;
    for (auto& candidate : txSlots)
        if (!candidate.inFlight) { slot = &candidate; break; }
    if (!slot) {
        out.outcome = TxOutcome::slotExhausted;
        return out;
    }
    *slot = TxSlot{};
    const TxTarget target = resolveTxTarget(base, ped);
    if (target.outcome != TxOutcome::ready) {
        // Nothing submitted: the slot was never handed to the engine,
        // so it does not need quarantine.
        out.outcome = target.outcome;
        return out;
    }
    slot->tx = target.invalidTx;
    slot->req.slot_override = 0x100000001ull;
    slot->req.weapon_key = weaponKey;
    slot->req.reason = 0xE5191663u;
    slot->req.ammo_quantity = ammo;
    slot->req.slot_key = 0xA1212100u;
    // Quarantine before the call: from here the engine may retain
    // pointers into this slot.
    slot->inFlight = true;
    slot->submittedMs = nowMs;
    slot->guard = ped;
    slot->weapon = weaponKey;
#if defined(_MSC_VER)
    __try {
        using SubmitFn = void (*)(void*, uint32_t*, WeaponAcquireRequest*,
                                  void*);
        reinterpret_cast<SubmitFn>(base + kRvaWeaponTxSubmit)(
            target.weaponInventory, &slot->tx, &slot->req, slot->callback);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out.outcome = TxOutcome::fault;  // slot stays quarantined
        return out;
    }
#else
    slot->inFlight = false;  // host build never submits
    out.outcome = TxOutcome::unavailable;
    return out;
#endif
    out.tx = slot->tx;
    out.outcome = slot->tx != target.invalidTx ? TxOutcome::enqueued
                                               : TxOutcome::refused;
    return out;
}

// Parse a managed scrArray of u32 hashes: count@+0x08, capacity@+0x0C,
// stride@+0x10, data@+0x28. Also returns the raw 0x28-byte header so the
// caller can clone it when building a single-element input array.
struct ModList {
    std::vector<uint32_t> hashes;
    uint8_t header[0x28]{};
    bool valid = false;
};
ModList parseModArray(uintptr_t arr) {
    ModList out;
    if (!copyGuarded(out.header, arr, sizeof out.header)) return out;
    uint32_t count{}, capacity{}, stride{};
    std::memcpy(&count, out.header + 0x08, 4);
    std::memcpy(&capacity, out.header + 0x0C, 4);
    std::memcpy(&stride, out.header + 0x10, 4);
    // Reject inconsistent headers (review #8): a readable region can
    // hold bytes past the logical array, so count must fit capacity.
    if (count == 0 || count > 512 || capacity < count || capacity > 4096 ||
        (stride != 4 && stride != 8) ||
        !readable(arr + 0x28, size_t(count) * stride))
        return out;
    out.hashes.resize(count);
    if (stride == 4) {
        if (!copyGuarded(out.hashes.data(), arr + 0x28,
                         count * sizeof(uint32_t)))
            return ModList{};
    } else {  // script-cell elements: u32 in the low half of each cell
        std::vector<uint64_t> cells(count);
        if (!copyGuarded(cells.data(), arr + 0x28, count * sizeof(uint64_t)))
            return ModList{};
        for (uint32_t i = 0; i < count; ++i)
            out.hashes[i] = uint32_t(cells[i]);
    }
    out.valid = true;
    return out;
}

struct GuardState {
    uint64_t lastSeenMs = 0;
    const char* source = "?";       // "group" | "group-eq" | "nearby"
    size_t poolStart = 0;           // round-robin assignment offset
    size_t poolOffset = 0;          // rotation after a rejected candidate
    uint32_t assignedWeapon = 0;    // concealable automatic for this guard
    uint32_t assignedAmmo = 150;
    uint32_t aftermathSuppressor = 0;  // Aftermath part for assigned gun
    uint32_t stockMuzzle = 0;    // stock muzzle part to remove before fitting
    uint32_t altSuppressor = 0;  // second suppressor option (ES18 Deever)
    bool stateConfirmed = false;  // gun matches desired suppressed/loud
    bool drawStateConfirmed = true;  // gun in hand/holstered matches player
    int holsterAttempts = 0;         // bounded holster attempts per flip
    uint64_t lastHolsterMs = 0;
    bool holsterAccepted = false;    // holster won't take; stop fighting
    int loudFailures = 0;         // bounded loud-removal failures
    uint64_t lastLoudFailMs = 0;
    uint32_t loudFailPart = 0;    // part the loud failures are counted for
    bool loudAccepted = false;    // removal refused at cap: stop retrying
    int stockRemoveAttempts = 0;  // bounded stock-muzzle removals
    uint64_t lastStockRemoveMs = 0;
    int stockRestoreAttempts = 0;  // bounded ES18 compensator refits
    uint64_t stockRestoreAtMs = 0;  // deferred compensator refit (hitch)
    bool stockRestoreVerify = false;  // refit added, presence unconfirmed
    bool stockRestoreGaveUpLogged = false;  // restore cap logged once
    bool stockMuzzleRemoved = false;  // we verified the compensator off
    int equipAttempts = 0;        // bounded equip retries
    uint64_t lastEquipMs = 0;
    int ammoAttempts = 0;         // bounded ammo-refill retries
    // Per-guard suppressor-part failures (review #10: one guard's
    // refused part must not poison the weapon type squad-wide).
    int aftermathFailCount = 0;
    bool aftermathGaveUp = false;
    int altFailCount = 0;
    bool altGaveUp = false;
    int cachedFailCount = 0;    // discovered/cached suppressor part
    bool cachedGaveUp = false;
    bool identityLost = false;    // revalidation failed definitively
    int identityUnknown = 0;      // consecutive ambiguous revalidations
    uint32_t fittedPart = 0;  // suppressor part known fitted (loud fast path)
    uint64_t nextExtraCheckMs = 0;   // confirmed guards: extra scan cadence
    uint32_t loggedNoWeaponObjFor = 0;
    uint32_t loggedEquipFor = 0;
    size_t catalogTrial = 0;        // cursor into catalog-accepted mods
    const char* assignedName = "?";
    bool loadoutConfirmed = false;  // assigned gun owned, nothing else seen
    int extraRemovalAttempts = 0;   // bounded targeted extra removals
    uint32_t extraWeaponSeen = 0;   // extra hash attempts are counted for
    uint64_t lastExtraRemovalMs = 0;
    uint32_t extraAcceptedWeapon = 0;  // extra hash accepted for good
    bool ammoRefilled = false;
    int giveAttempts = 0;        // attempts within the current stage
    int grantStage = 0;          // grant ladder stage (see giveAssigned)
    bool stageStripped = false;  // any strip applied for this assignment
    uint32_t strippedMask = 0;   // carry classes stripped (once each)
    TxOutcome lastTxOutcome = TxOutcome::unavailable;
    bool fallback = false;       // grants refused: suppress current gun
    int fallbackCycles = 0;      // recovery entries (cycle cap, N-B1)
    bool fallbackExhaustedLogged = false;
    bool fallbackArmed = false;  // fallback collection verified in hand
    int fallbackArmAttempts = 0; // bounded collection re-arm attempts
    bool fallbackArmGaveUpLogged = false;  // exhaustion logged once
    uint64_t nextFallbackArmMs = 0;
    uint32_t originalWeapon = 0; // held before first strip (recovery log)
    uint64_t nextGiveMs = 0;
    bool grantPending = false;   // accepted grant not yet seen owned
    bool grantVerifyFinal = false;  // last accepted grant: verify or recover
    uint64_t wakeInMs = kPendingWakeMs;  // enforceLoadout's next wake-up
    uint64_t nextServiceMs = 0;  // per-guard service throttle
    uint32_t weapon = 0;            // current weapon being worked on
    size_t trialIndex = 0;          // discovery cursor into mod list
    uint32_t announcedWeapon = 0;   // last weapon logged as silenced
    uint32_t fitPendingPart = 0;    // suppressor part awaiting confirm
    uint64_t fitPendingSinceMs = 0; // when that part was fitted / last counted
    uint64_t fitPendingDeadlineMs = 0;  // confirm deadline, set once (M4)
    uint32_t fitAddPart = 0;        // part the add attempts belong to
    int fitAddAttempts = 0;         // adds for fitAddPart, capped at 3
    Entity fitWeaponObj{};          // object the add attempts belong to
    Entity weaponObj{};             // last seen weapon object (state reset)
    // Discovery trial awaiting delayed confirmation (N-B3): the part
    // stays fitted until the deadline, then silenced/presence decide.
    uint32_t trialPendingMod = 0;
    uint32_t trialPendingWeapon = 0;
    Entity trialPendingObj{};
    uint64_t trialPendingDeadlineMs = 0;
    int trialPendingUnknown = 0;    // bounded unknown confirm checks
    // Holster grace (M11): when this guard was last seen transition
    // holstered -> drawn. A kill order draws him before the threat
    // flag necessarily lands; do not re-holster inside the grace.
    bool drawnSeen = false;
    bool lastSeenDrawn = false;
    uint64_t drawnTransitionMs = 0;
};

struct Plugin {
    const vise_host_api_v1* host{};
    vise_handle_t tick{};
    bool fault = false;
    uint64_t nowMs = 0;
    uint64_t nextScanMs = 1500;  // let the world settle after load
    uint64_t nextDiscoveryMs = 0;
    uint64_t nextNearbyMs = 0;
    uint64_t nextPruneMs = 0;
    size_t serviceCursor = 0;    // round-robin guard servicing
    uint64_t globalNextGiveMs = 0;   // serialize grant attempts (hitch)
    uint64_t grantPausedUntilMs = 0; // all routes refused: long pause
    bool grantRouteProven = false;   // a grant has landed for someone
    Entity pilotGuard{};             // only guard allowed past stage 0
    std::map<Entity, uint64_t> nonGuardUntil;  // nearby reject cache
    std::map<Entity, GuardState> guards;
    std::map<uint32_t, uint32_t> suppressorFor;   // weapon -> mod hash
    std::map<uint32_t, uint64_t> noSuppressorAt;  // weapon -> retry time
    std::set<uint32_t> modsLogged;
    std::set<uint32_t> modsFailLogged;                // weapons already dumped
    uint64_t lastCatalogChunkMs = 0;
    std::map<uint32_t, uint64_t> catalogRetryAt;  // transient catalog fails
    uintptr_t catalogPtr = 0, catalogHeap = 0, catalogOffsets = 0;
    uint32_t catalogCount = 0;  // cached catalog header (hitch: no re-probe)
    uint64_t nextBaseResolveMs = 0;
    uint64_t lastPerfLogMs = 0;
    std::map<uint32_t, uint64_t> modsFailedUntil;  // mod-list fail, expiring
    std::map<uint32_t, ModList> modsCache;        // weapon -> mod list
    std::map<uint32_t, bool> candidateOk;         // pool weapon -> usable
    size_t nextPoolStart = 0;                     // round-robin cursor
    Entity partner{};                             // story partner, excluded
    bool partnerKnown = false;   // partner query answered this scan
    Entity currentPlayer{};      // protagonist this scan (identity gate)
    Entity playerGroup{};        // player's CPedGroup this scan
    bool playerGroupKnown = false;
    Entity lastPlayer{};         // protagonist-change detection
    size_t discoveryCursor = 0;  // group-member rotation (frame budget)
    size_t nearbyCursor = 0;     // nearby-candidate rotation
    size_t pruneCursor = 0;      // prune alive-check rotation
    double phaseDiscoveryMs = 0, phasePruneMs = 0, phaseServiceMs = 0;
    uintptr_t gameBase = 0;      // fingerprint-gated, for tx/catalog
    bool baseLogged = false;
    bool txDisabled = false;     // SEH fault in tx: off for the session
    // ---- config (bodyguard-suppressors.ini beside the ASI) -----------
    enum class Mode { follow, alwaysSuppressed, alwaysLoud };
    Mode mode = Mode::follow;
    std::vector<size_t> pool;  // indices into kLoadoutPool, config order
    uint64_t debounceMs = 500;
    // Desired squad suppression. Follow mode: mirrors the player's
    // current gun (sticky while unarmed); default suppressed until the
    // first gun is observed, which applies immediately.
    bool desiredSilenced = true;
    bool desiredKnown = false;
    std::optional<bool> pendingDesired;
    uint64_t pendingDesiredSinceMs = 0;
    // Desired squad draw state (v0.9.0): mirrors whether the player
    // has a weapon out. Independent of suppression mode; first
    // observation applies immediately, flips debounced like above.
    bool matchHolster = true;
    bool desiredDrawn = true;
    bool drawnKnown = false;
    std::optional<bool> pendingDrawn;
    uint64_t pendingDrawnSinceMs = 0;
    int playerWanted = 0;  // refreshed per scan; holster gate
    std::map<uint32_t, std::vector<uint32_t>> acceptedMods;  // weapon->mods
    std::map<uint32_t, size_t> catalogCursor;   // weapon->catalog index
    std::set<uint32_t> catalogDone;             // weapons fully scanned
    bool catalogLogged = false;

    explicit Plugin(const vise_host_api_v1* h) : host(h) { loadConfig(); }
    size_t poolSize() const { return pool.size(); }

    template <typename... Args>
    void log(const char* format, Args... args) const {
        char message[640];
        std::snprintf(message, sizeof message, format, args...);
        host->log(host->ctx, VISE_LOG_INFO, {message, std::strlen(message)});
    }
    Result call(Native name, std::initializer_list<Word> args = {}) const {
        vise_native_ctx_v1 ctx{};
        if (args.size() > VISE_NATIVE_MAX_ARGS)
            return {VISE_ERR_INVALID_ARG, 0, 0, 0};
        ctx.size = sizeof ctx;
        ctx.arg_count = static_cast<uint32_t>(args.size());
        std::copy(args.begin(), args.end(), ctx.args);
        const auto s = host->invoke_native(host->ctx, name, &ctx);
        return {s, ctx.return_count, ctx.returns[0], ctx.returns[1]};
    }
    // Tri-state native answer (review #1/#10): a failed query is
    // "unknown", never a negative. Callers that mutate equipment must
    // fail closed on nullopt instead of reading it as loud/absent/
    // not-a-player.
    std::optional<bool> queryBool(Native name, Entity e) const {
        const Result r = call(name, {e.lo, e.hi});
        if (!r.ok()) return std::nullopt;
        return uint32_t(r.first) != 0;
    }
    // Positive evidence only: exists answered yes AND dead answered no.
    bool alive(Entity e) const {
        if (!e) return false;
        const auto exists = queryBool(nExists, e);
        if (!exists || !*exists) return false;
        const auto dead = queryBool(nDead, e);
        return dead && !*dead;
    }

    // ---- config file ---------------------------------------------------
    // Optional bodyguard-suppressors.ini beside the ASI (same folder).
    // Absent/unreadable = defaults (follow player, full pool, 500 ms).
    //   mode = follow | always_suppressed | always_loud
    //   follow_player = true | false   (false = always_suppressed;
    //                                   mode wins if both are set)
    //   guns = ES18, K17, DSG, W10, TYPE9   (subset/order/duplicates
    //                                   allowed; "all" = full pool)
    //   debounce_ms = 500              (0..5000)
    //   match_holster = true           (guards holster/draw with you)
    // Read once at load; restart the game to apply edits.
    static std::string normKey(std::string v) {
        std::string out;
        for (char c : v) {
            if (c == ' ' || c == '-' || c == '_' || c == '\t') continue;
            out += char(std::tolower((unsigned char)c));
        }
        return out;
    }
    static std::string trim(const std::string& v) {
        const size_t a = v.find_first_not_of(" \t\r\n");
        if (a == std::string::npos) return {};
        const size_t b = v.find_last_not_of(" \t\r\n");
        return v.substr(a, b - a + 1);
    }
    void loadConfig() {
        for (size_t i = 0; i < kLoadoutPoolSize; ++i) pool.push_back(i);
        std::filesystem::path path = "bodyguard-suppressors.ini";
#if defined(_WIN32)
        if (module) {
            wchar_t buf[MAX_PATH]{};
            if (GetModuleFileNameW(module, buf, MAX_PATH))
                path = std::filesystem::path(buf).parent_path() /
                       "bodyguard-suppressors.ini";
        }
#endif
        std::ifstream in(path);
        if (!in) {
            log("%s", "[bodyguard-suppressors] no config ini; defaults "
                      "(follow player, full pool)");
            return;
        }
        std::optional<Mode> modeSet;
        std::optional<bool> followSet;
        std::vector<size_t> guns;
        bool gunsSet = false;
        std::string line;
        while (std::getline(in, line)) {
            // Strip comments and section headers. A ';' or '#' only
            // starts a comment at line start or after whitespace:
            // ';' is also a guns-list separator, and the old
            // strip-at-first-';' silently truncated a list such as
            // "guns = ES18; K17" to just ES18.
            for (size_t at = 0; at < line.size(); ++at) {
                if ((line[at] == ';' || line[at] == '#') &&
                    (at == 0 || line[at - 1] == ' ' ||
                     line[at - 1] == '\t')) {
                    line.erase(at);
                    break;
                }
            }
            line = trim(line);
            if (line.empty() || line.front() == '[') continue;
            const size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            const std::string key = normKey(trim(line.substr(0, eq)));
            const std::string value = trim(line.substr(eq + 1));
            const std::string nvalue = normKey(value);
            if (key == "mode") {
                if (nvalue == "follow") modeSet = Mode::follow;
                else if (nvalue == "alwayssuppressed" ||
                         nvalue == "suppressed")
                    modeSet = Mode::alwaysSuppressed;
                else if (nvalue == "alwaysloud" || nvalue == "loud")
                    modeSet = Mode::alwaysLoud;
                else
                    log("[bodyguard-suppressors] config: unknown mode "
                        "'%s', keeping follow", value.c_str());
            } else if (key == "followplayer") {
                if (nvalue == "true" || nvalue == "1" || nvalue == "yes")
                    followSet = true;
                else if (nvalue == "false" || nvalue == "0" ||
                         nvalue == "no")
                    followSet = false;
                else
                    log("[bodyguard-suppressors] config: bad "
                        "follow_player '%s'", value.c_str());
            } else if (key == "guns" || key == "pool" ||
                       key == "loadout") {
                gunsSet = true;
                guns.clear();
                if (nvalue == "all") {
                    for (size_t i = 0; i < kLoadoutPoolSize; ++i)
                        guns.push_back(i);
                    continue;
                }
                // Split on commas/whitespace/semicolons.
                std::string token;
                auto flush = [&] {
                    if (token.empty()) return;
                    const std::string t = normKey(token);
                    token.clear();
                    if (t == "all") {
                        for (size_t i = 0;
                             i < kLoadoutPoolSize && guns.size() < 32; ++i)
                            guns.push_back(i);
                        return;
                    }
                    size_t idx = kLoadoutPoolSize;
                    if (t == "es18" || t == "girardies18") idx = 0;
                    else if (t == "k17" || t == "klosek17" ||
                             t == "klosek17mcd") idx = 1;
                    else if (t == "dsg" || t == "deevertechdsg") idx = 2;
                    else if (t == "w10" || t == "worthamw10") idx = 3;
                    else if (t == "type9" || t == "zhangwutype9") idx = 4;
                    if (idx < kLoadoutPoolSize && guns.size() < 32)
                        guns.push_back(idx);
                    else if (idx < kLoadoutPoolSize)
                        log("[bodyguard-suppressors] config: gun list "
                            "full (32), '%s' ignored", t.c_str());
                    else
                        log("[bodyguard-suppressors] config: unknown gun "
                            "'%s' ignored", t.c_str());
                };
                for (char c : value) {
                    if (c == ',' || c == ';' || c == ' ' || c == '\t')
                        flush();
                    else
                        token += c;
                }
                flush();
            } else if (key == "matchholster" || key == "holster") {
                if (nvalue == "true" || nvalue == "1" || nvalue == "yes" ||
                    nvalue == "on")
                    matchHolster = true;
                else if (nvalue == "false" || nvalue == "0" ||
                         nvalue == "no" || nvalue == "off")
                    matchHolster = false;
                else
                    log("[bodyguard-suppressors] config: bad "
                        "match_holster '%s'", value.c_str());
            } else if (key == "debouncems" || key == "followdebouncems") {
                char* end = nullptr;
                const long v = std::strtol(value.c_str(), &end, 10);
                if (end != value.c_str())
                    debounceMs = uint64_t(std::clamp<long>(v, 0, 5000));
                else
                    log("[bodyguard-suppressors] config: bad debounce_ms "
                        "'%s'", value.c_str());
            } else {
                log("[bodyguard-suppressors] config: unknown key '%s' "
                    "ignored", key.c_str());
            }
        }
        if (modeSet) mode = *modeSet;
        else if (followSet && !*followSet) mode = Mode::alwaysSuppressed;
        if (gunsSet && !guns.empty()) pool = guns;
        else if (gunsSet)
            log("%s", "[bodyguard-suppressors] config: guns empty/"
                      "invalid, keeping full pool");
        if (mode == Mode::alwaysSuppressed) {
            desiredSilenced = true;
            desiredKnown = true;
        } else if (mode == Mode::alwaysLoud) {
            desiredSilenced = false;
            desiredKnown = true;
        }
        char names[256]{};
        int off = 0;
        for (size_t idx : pool) {
            if (off > int(sizeof names) - 32) break;
            off += std::snprintf(names + off, sizeof names - off, "%s%s",
                                 off ? ", " : "", kLoadoutPool[idx].name);
        }
        log("[bodyguard-suppressors] config loaded: mode=%s guns=[%s] "
            "debounce=%llums match_holster=%s",
            mode == Mode::follow ? "follow"
            : mode == Mode::alwaysSuppressed ? "always_suppressed"
                                             : "always_loud",
            names, (unsigned long long)debounceMs,
            matchHolster ? "on" : "off");
    }

    // ---- follow the player's suppressed state --------------------------
    void applyDesired(bool silenced, uint32_t playerWeapon) {
        desiredSilenced = silenced;
        desiredKnown = true;
        pendingDesired.reset();
        log("[bodyguard-suppressors] player weapon %08X %s; guards -> %s",
            playerWeapon, silenced ? "suppressed" : "loud",
            silenced ? "suppressed" : "loud");
        // Wake the squad staggered, one guard per transition scan.
        // v0.8.0 woke everyone at once and serviced 2 per 250 ms scan:
        // two weapon-object component removals (+ ES18 compensator
        // refit) in one tick was the small hitch on suppressed->loud.
        size_t flipIndex = 0;
        for (auto& [guard, st] : guards) {
            (void)guard;
            st.stateConfirmed = false;
            st.announcedWeapon = 0;
            st.fitPendingPart = 0;
            st.fitPendingDeadlineMs = 0;
            st.fitAddPart = 0;
            st.fitAddAttempts = 0;
            st.trialPendingMod = 0;
            st.trialPendingUnknown = 0;
            st.loudFailures = 0;
            st.loudFailPart = 0;
            st.loudAccepted = false;
            st.stockRemoveAttempts = 0;
            // Compensator restore is a loud-state job (N-B4): a flip
            // to suppressed cancels any pending restore; a flip to
            // loud re-arms the bounded restore from zero.
            st.stockRestoreAttempts = 0;
            st.stockRestoreAtMs = 0;
            st.stockRestoreVerify = false;
            st.stockRestoreGaveUpLogged = false;
            st.nextServiceMs = std::min(
                st.nextServiceMs, nowMs + flipIndex++ * kFlipStaggerMs);
        }
    }
    static bool isUnarmedWeapon(uint32_t weapon) {
        return weapon == 0 || weapon == kWeaponUnarmed ||
               weapon == kWeaponSpecUnarmed;
    }
    void applyDrawn(bool drawn, uint32_t playerWeapon) {
        desiredDrawn = drawn;
        drawnKnown = true;
        pendingDrawn.reset();
        log("[bodyguard-suppressors] player %s (%08X); guards -> %s",
            drawn ? "drew" : "holstered", playerWeapon,
            drawn ? "draw" : "holster");
        size_t flipIndex = 0;
        for (auto& [guard, st] : guards) {
            (void)guard;
            st.drawStateConfirmed = false;
            st.holsterAttempts = 0;
            st.holsterAccepted = false;
            st.nextServiceMs = std::min(
                st.nextServiceMs, nowMs + flipIndex++ * kFlipStaggerMs);
        }
    }
    void updateDesiredFromPlayer(Entity player) {
        const auto weaponOpt = weaponAtOpt(player, 0);
        if (!weaponOpt) return;  // unknown: never read as holstered/loud
        const uint32_t weapon = *weaponOpt;
        // Draw/holster matching runs in every suppression mode.
        if (matchHolster) {
            const bool drawn = !isUnarmedWeapon(weapon);
            if (!drawnKnown)
                applyDrawn(drawn, weapon);  // first observation: immediate
            else if (drawn == desiredDrawn)
                pendingDrawn.reset();
            else if (!pendingDrawn || *pendingDrawn != drawn) {
                pendingDrawn = drawn;
                pendingDrawnSinceMs = nowMs;
            } else if (nowMs - pendingDrawnSinceMs >= debounceMs)
                applyDrawn(drawn, weapon);
        }
        if (mode != Mode::follow) return;
        if (isUnarmedWeapon(weapon)) {
            pendingDesired.reset();  // holstered: sticky, keep last state
            return;
        }
        const auto silencedOpt = queryBool(nSilenced, player);
        if (!silencedOpt) return;  // unknown is not loud (review #10)
        const bool silenced = *silencedOpt;
        if (!desiredKnown) {  // first gun observed: apply immediately
            applyDesired(silenced, weapon);
            return;
        }
        if (silenced == desiredSilenced) {
            pendingDesired.reset();
            return;
        }
        if (!pendingDesired || *pendingDesired != silenced) {
            pendingDesired = silenced;
            pendingDesiredSinceMs = nowMs;
            return;
        }
        if (nowMs - pendingDesiredSinceMs >= debounceMs)
            applyDesired(silenced, weapon);
    }
    // Game base via host target_image, fingerprint-gated: the tx and
    // catalog RVAs are 1.0.2.1-specific, never use them on another build.
    uintptr_t resolveBase() {
        if (gameBase) return gameBase;
        if (nowMs < nextBaseResolveMs) return 0;  // failure backoff (hitch)
        nextBaseResolveMs = nowMs + 30000;
        if (host->size < offsetof(vise_host_api_v1, target_image) +
                             sizeof(host->target_image) ||
            !host->target_image)
            return 0;
        vise_target_image_info_v1 img{};
        img.size = sizeof img;
        if (host->target_image(host->ctx, &img) != VISE_OK) return 0;
        if (img.image_size != kScarlettImageSize ||
            img.coff_timestamp != kScarlettTimestamp) {
            if (!baseLogged) {
                baseLogged = true;
                log("[bodyguard-suppressors] target image fingerprint "
                    "mismatch size=%llX ts=%08X; tx/catalog routes off",
                    (unsigned long long)img.image_size, img.coff_timestamp);
            }
            return 0;
        }
        const uintptr_t base = uintptr_t(img.base_address);
        if (!executableAt(base + kRvaPedResolve) ||
            !executableAt(base + kRvaInventoryById) ||
            !executableAt(base + kRvaWeaponTxSubmit))
            return 0;
        gameBase = base;
        log("[bodyguard-suppressors] game base %llX fingerprint ok; "
            "inventory-tx route armed",
            (unsigned long long)base);
        return gameBase;
    }

    // ---- guard discovery --------------------------------------------------
    // Returns true if e is (now) a tracked guard. Known guards cost no
    // natives here (group enumeration itself is membership evidence);
    // new guards need positive alive + explicit not-a-player answers,
    // and validations are budgeted per scan (review #1/#11) -- a
    // deferred candidate is retried next discovery, not rejected.
    bool noteGuard(Entity e, const char* source, Entity player,
                   size_t& newBudget) {
        if (!e || e == player || e == partner || !partnerKnown)
            return false;
        if (const auto it = guards.find(e); it != guards.end()) {
            it->second.lastSeenMs = nowMs;
            it->second.source = source;
            return true;
        }
        if (newBudget == 0) return false;  // deferred to next discovery
        --newBudget;
        const auto isPlayer = queryBool(nIsPlayer, e);
        if (!isPlayer || *isPlayer || !alive(e)) return false;
        auto [it, inserted] = guards.try_emplace(e);
        it->second.lastSeenMs = nowMs;
        it->second.source = source;
        // Stagger first service so a fresh squad does not all hit the
        // grant/suppressor paths in one tick (the per-scan service cap
        // spreads them anyway; this just breaks ties).
        it->second.nextServiceMs = nowMs + (nextPoolStart % 5) * 100;
        it->second.poolStart = nextPoolStart++ % poolSize();
        log("[bodyguard-suppressors] guard %016llX via %s",
            (unsigned long long)e.hi, source);
        return inserted;
    }
    void discoverGuards(Entity player, Vec3 playerPos) {
        if (!partnerKnown) return;  // cannot exclude the partner: no adds
        size_t newBudget = kDiscoveryNewPerScan;
        size_t groupMembers = 0;
        const auto discoveryT0 = std::chrono::steady_clock::now();
        auto overDiscoveryBudget = [&] {
            return std::chrono::duration<double, std::milli>(
                       std::chrono::steady_clock::now() - discoveryT0)
                       .count() > kScanBudgetMs;
        };
        // (a) player's ped group (playerGroup refreshed by scan()).
        if (playerGroupKnown && playerGroup) {
            const auto exists = queryBool(nGroupExists, playerGroup);
            const Result leaderR =
                call(nGroupLeader, {playerGroup.lo, playerGroup.hi});
            // L1: GET_GROUP_SIZE is a void native with output
            // parameters. Initialize outputs to invalid sentinels,
            // require a successful invocation status plus a written,
            // in-range count -- not a return cell (a valid count of
            // one with zero return cells discovered nobody). The
            // hasLeader output may stay unwritten on some shapes;
            // that reads as unknown, while a written value must be
            // 0/1 and consistent with the leader query.
            int32_t hasLeader = -1, count = -1;
            const Result sizeR = call(
                nGroupSize,
                {playerGroup.lo, playerGroup.hi,
                 Word(reinterpret_cast<uintptr_t>(&hasLeader)),
                 Word(reinterpret_cast<uintptr_t>(&count))});
            const Entity leader = leaderR.entity();
            // Ambiguous answers (failed query, untouched/implausible
            // outputs, leader flag without a leader, someone else's
            // group) admit nobody.
            if (exists && *exists && leaderR.ok(2) &&
                sizeR.status == VISE_OK && count > 0 && count <= 32 &&
                (hasLeader == -1 || hasLeader == 0 || hasLeader == 1) &&
                (hasLeader != 1 || leader) &&
                (!leader || leader == player)) {
                const size_t startAt =
                    discoveryCursor % size_t(count);
                const int32_t examine =
                    std::min<int32_t>(count, 16);  // frame budget
                for (int32_t n = 0; n < examine; ++n) {
                    if (n > 0 && overDiscoveryBudget()) break;
                    const int32_t i =
                        int32_t((startAt + size_t(n)) % size_t(count));
                    const Entity member =
                        call(nGroupMember,
                             {playerGroup.lo, playerGroup.hi,
                              Word(uint32_t(i))})
                            .entity();
                    // Only a noted guard counts: a non-guard ped in
                    // the player's group (mission NPC, story ally)
                    // must not suppress the nearby fallback forever.
                    if (noteGuard(member, "group", player, newBudget))
                        ++groupMembers;
                }
                discoveryCursor = startAt + size_t(examine);
            }
        }
        // (b) nearby PLAYER-group peds (Kerosene makeOurs marker).
        // Expensive (array walk + per-ped natives), and in game the
        // group path finds Kerosene guards -- so only run it when the
        // group path found nobody, at most every kNearbyMs.
        if (!kNearbyFallback || groupMembers > 0 || nowMs < nextNearbyMs)
            return;
        nextNearbyMs = nowMs + kNearbyMs;
        size_t checks = 0;
        alignas(16) Word buf[8]{};
        const auto r = call(nNearbyPeds, {player.lo, player.hi,
                                          Word(reinterpret_cast<uintptr_t>(buf)),
                                          Word(uint32_t(-1))});
        if (r.status != VISE_OK || buf[0] == 0) return;
        const uintptr_t arr = static_cast<uintptr_t>(buf[0]);
        Word header[6]{};
        if (!copyGuarded(header, arr, sizeof header)) return;
        const Word count = header[2];  // entity array: header[2]=count
        // Validate the whole record span up front (review #8): a
        // readable header does not make count records logical.
        if (count > 512 || !readable(arr + 0x28, size_t(count) * 16))
            return;
        const size_t startAt =
            count ? nearbyCursor % size_t(count) : 0;
        const Word examine = std::min<Word>(count, 128);
        size_t nextCursor = startAt + size_t(examine);
        for (Word n = 0; n < examine; ++n) {
            if (n > 0 && overDiscoveryBudget()) {
                nextCursor = size_t((startAt + size_t(n)) %
                                    size_t(count));
                break;
            }
            const Word i = (startAt + size_t(n)) % size_t(count);
            Word pair[2]{};
            if (!copyGuarded(pair, arr + 0x28 + uintptr_t(i) * 16,
                             sizeof pair))
                break;
            const Entity e{pair[0], pair[1]};
            if (!e || e == player || e == partner) continue;
            // Mere nearby presence never refreshes a known guard
            // (review #1): only group enumeration or a passed service
            // revalidation proves he is still ours.
            if (guards.contains(e)) continue;
            if (const auto it = nonGuardUntil.find(e);
                it != nonGuardUntil.end() && nowMs < it->second)
                continue;  // recently rejected: no natives spent
            if (++checks > kNearbyChecksPerScan) {
                nextCursor = size_t(i);  // resume here next run
                break;  // spread the cost
            }
            bool noted = false;
            // Strongest marker: same CPedGroup as the player.
            const Result groupR = call(nGroupIndex, {e.lo, e.hi});
            if (playerGroupKnown && playerGroup && groupR.ok(2) &&
                groupR.entity() && groupR.entity() != playerGroup) {
                // M2: a known group mismatch overrides the PLAYER
                // relationship flags -- a dismissed guard (or story
                // ally) in another group is not ours, however stale
                // his flags are. Relationship-only discovery remains
                // for when the group answer is unknown/absent.
                nonGuardUntil[e] = nowMs + kNonGuardCacheMs;
                continue;
            }
            if (playerGroupKnown && playerGroup && groupR.ok(2) &&
                groupR.entity() == playerGroup) {
                const auto pos = call(nCoords, {e.lo, e.hi, 1}).vec();
                if (pos) {
                    const float dx = pos->x - playerPos.x,
                                dy = pos->y - playerPos.y,
                                dz = pos->z - playerPos.z;
                    if (dx * dx + dy * dy + dz * dz <=
                        kNearbyRangeM * kNearbyRangeM)
                        noted = noteGuard(e, "group-eq", player,
                                          newBudget);
                }
                // Unknown coords authorize no reject either: only
                // cache when the position was known (out of range,
                // or in range but validation rejected him).
                if (!noted && newBudget > 0 && pos)
                    nonGuardUntil[e] = nowMs + kNonGuardCacheMs;
                continue;
            }
            const Result relR = call(nRelGroup, {e.lo, e.hi});
            const Result relDefR = call(nRelGroupDefault, {e.lo, e.hi});
            if (!relR.ok() || !relDefR.ok())
                continue;  // unknown is not a mismatch: no reject
                           // cache, retry on the next nearby run
            if (uint32_t(relR.first) != kPlayerGroupHash ||
                uint32_t(relDefR.first) != kPlayerGroupHash) {
                nonGuardUntil[e] = nowMs + kNonGuardCacheMs;
                continue;
            }
            const auto pos = call(nCoords, {e.lo, e.hi, 1}).vec();
            if (!pos) continue;
            const float dx = pos->x - playerPos.x, dy = pos->y - playerPos.y,
                        dz = pos->z - playerPos.z;
            if (dx * dx + dy * dy + dz * dz > kNearbyRangeM * kNearbyRangeM)
                continue;
            if (!noteGuard(e, "nearby", player, newBudget) &&
                newBudget > 0)
                nonGuardUntil[e] = nowMs + kNonGuardCacheMs;
        }
        nearbyCursor = nextCursor;
    }

    // ---- suppressor fitting ----------------------------------------------
    // Add one component via a 1-element scrArray. A game-written
    // mod-list header is cloned only when it is self-consistent with
    // the 4-byte element we are about to write (review #8: never copy
    // unknown header bytes and rewrite their stride); otherwise a
    // zeroed header with count/capacity/stride is what v0.5.0/v0.6.0
    // proved in game.
    bool addMod(Entity weaponObj, uint32_t modHash,
                const ModList* mods = nullptr) {
        // Static rotating storage, not stack (M3): if the native
        // retains the scrArray pointer past the call, it must not
        // dangle, and rotation keeps the next add from overwriting
        // the buffer immediately.
        alignas(16) static uint8_t storages[32][0x28 + 4]{};
        static size_t storageCursor = 0;
        uint8_t* storage = storages[storageCursor++ % 32];
        std::memset(storage, 0, 0x28 + 4);
        if (mods && mods->valid) {
            uint32_t count{}, capacity{}, stride{};
            std::memcpy(&count, mods->header + 0x08, 4);
            std::memcpy(&capacity, mods->header + 0x0C, 4);
            std::memcpy(&stride, mods->header + 0x10, 4);
            if (stride == 4 && capacity >= count && count <= 512 &&
                capacity <= 4096)
                std::memcpy(storage, mods->header, 0x28);
        }
        const uint32_t one = 1, stride = 4;
        std::memcpy(storage + 0x08, &one, 4);     // count
        std::memcpy(storage + 0x0C, &one, 4);     // capacity
        std::memcpy(storage + 0x10, &stride, 4);  // stride
        std::memcpy(storage + 0x28, &modHash, 4); // data[0]
        return call(nAddComponents,
                    {weaponObj.lo, weaponObj.hi,
                     Word(reinterpret_cast<uintptr_t>(storage))})
            .yes();
    }
    std::optional<ModList> weaponMods(uint32_t weapon) {
        if (const auto it = modsCache.find(weapon); it != modsCache.end())
            return it->second;
        // Negative results expire (review #10): a transient failure
        // must not disable enumeration for the whole session.
        if (const auto it = modsFailedUntil.find(weapon);
            it != modsFailedUntil.end() && nowMs < it->second)
            return {};
        alignas(16) Word buf[8]{};
        const auto r = call(nWeaponMods,
                            {Word(weapon),
                             Word(reinterpret_cast<uintptr_t>(buf))});
        ModList mods;
        if (r.yes() && buf[0] != 0)
            mods = parseModArray(static_cast<uintptr_t>(buf[0]));
        if (!mods.valid) {
            // v0.3.0 conflated native-false / null array / parse reject
            // into one 'no mod list' line. Dump the distinguishing
            // values once per weapon, plus the sibling ammo-types
            // probe (same shape): ammo ok + mods fail = item has no
            // mods / wrong hash kind; both fail = enumeration context.
            if (modsFailLogged.insert(weapon).second) {
                uint32_t hdr[4]{};
                if (buf[0])
                    copyGuarded(hdr, uintptr_t(buf[0]) + 0x08, sizeof hdr);
                alignas(16) Word abuf[8]{};
                const auto ar = call(nAmmoTypes,
                                     {Word(weapon),
                                      Word(reinterpret_cast<uintptr_t>(
                                          abuf))});
                log("[bodyguard-suppressors] weapon %08X mod-list fail: "
                    "status=%d ret=%llu buf=%llX hdr[count=%u cap=%u "
                    "stride=%u] ammo-probe ret=%llu buf=%llX",
                    weapon, int(r.status), (unsigned long long)r.first,
                    (unsigned long long)buf[0], hdr[0], hdr[1], hdr[2],
                    (unsigned long long)ar.first,
                    (unsigned long long)abuf[0]);
            }
            modsFailedUntil[weapon] = nowMs + kNoSuppressorRetryMs;
            return {};
        }
        if (modsLogged.insert(weapon).second) {
            char line[512];
            int off = std::snprintf(
                line, sizeof line,
                "[bodyguard-suppressors] weapon %08X mods(%zu):", weapon,
                mods.hashes.size());
            for (uint32_t h : mods.hashes) {
                if (off > int(sizeof line) - 12) break;
                off += std::snprintf(line + off, sizeof line - off, " %08X", h);
            }
            log("%s", line);
        }
        modsCache[weapon] = mods;
        return mods;
    }

    // ---- concealable-automatic loadout ------------------------------------
    bool candidateUsable(const LoadoutWeapon& w) {
        if (const auto it = candidateOk.find(w.key); it != candidateOk.end())
            return it->second;
        auto ask = [&](Native n) -> std::optional<bool> {
            const Result r = call(n, {Word(w.key)});
            if (!r.ok()) return std::nullopt;
            return uint32_t(r.first) != 0;
        };
        // M5: an unavailable validity answer is unknown, never an
        // engaged false that then gets cached as a rejection. Cache
        // only definitive answers; unknowns are re-asked later.
        const auto valid = ask(nWeaponValid);
        if (!valid) return false;
        if (!*valid) {
            candidateOk[w.key] = false;
            return false;
        }
        const auto concealable = ask(nWeaponConcealable);
        if (!concealable) return false;
        const auto smgOk =
            w.smg ? ask(nWeaponSmg) : std::optional<bool>{true};
        if (!smgOk) return false;
        const bool ok = *concealable && *smgOk;
        candidateOk[w.key] = ok;
        log("[bodyguard-suppressors] pool %s %08X valid=%d concealable=%d "
            "smg=%d usable=%d",
            w.name, w.key, *valid ? 1 : 0, *concealable ? 1 : 0,
            w.smg ? (*smgOk ? 1 : 0) : -1, ok ? 1 : 0);
        return ok;
    }
    // Pick this guard's assigned gun, rotating past unusable candidates
    // and any pool gun already proven to have no suppressor.
    bool assignWeapon(Entity guard, GuardState& st) {
        for (size_t i = 0; i < poolSize(); ++i) {
            const LoadoutWeapon& w = kLoadoutPool[pool[(
                st.poolStart + st.poolOffset + i) % poolSize()]];
            if (const auto it = noSuppressorAt.find(w.key);
                it != noSuppressorAt.end() && nowMs < it->second)
                continue;  // expiry honored (was a session ban)
            if (!candidateUsable(w)) continue;
            if (st.assignedWeapon != w.key) {
                st.assignedWeapon = w.key;
                st.assignedAmmo = w.ammo;
                st.aftermathSuppressor = w.aftermath;
                st.stockMuzzle = w.stockMuzzle;
                st.altSuppressor = w.altSuppressor;
                st.extraAcceptedWeapon = 0;
                st.extraRemovalAttempts = 0;
                st.extraWeaponSeen = 0;
                st.lastExtraRemovalMs = 0;
                st.fallbackArmGaveUpLogged = false;
                st.assignedName = w.name;
                st.loadoutConfirmed = false;
                st.ammoRefilled = false;
                st.giveAttempts = 0;
                st.grantStage = 0;
                st.stageStripped = false;
                st.strippedMask = 0;
                st.lastTxOutcome = TxOutcome::unavailable;
                st.nextGiveMs = 0;
                st.grantPending = false;
                st.grantVerifyFinal = false;
                st.weapon = 0;
                st.trialIndex = 0;
                st.catalogTrial = 0;
                st.stateConfirmed = false;
                st.nextExtraCheckMs = 0;
                st.loggedNoWeaponObjFor = 0;
                st.loggedEquipFor = 0;
                st.announcedWeapon = 0;
                st.fitPendingPart = 0;
                st.fitPendingDeadlineMs = 0;
                st.fitAddPart = 0;
                st.fitAddAttempts = 0;
                st.fitWeaponObj = {};
                st.weaponObj = {};
                st.trialPendingMod = 0;
                st.trialPendingUnknown = 0;
                st.fittedPart = 0;
                st.loudFailures = 0;
                st.loudFailPart = 0;
                st.loudAccepted = false;
                st.stockRemoveAttempts = 0;
                st.stockRestoreAttempts = 0;
                st.stockRestoreAtMs = 0;
                st.stockRestoreVerify = false;
                st.stockRestoreGaveUpLogged = false;
                st.stockMuzzleRemoved = false;
                st.equipAttempts = 0;
                st.ammoAttempts = 0;
                st.aftermathFailCount = 0;
                st.aftermathGaveUp = false;
                st.altFailCount = 0;
                st.altGaveUp = false;
                st.cachedFailCount = 0;
                st.cachedGaveUp = false;
                st.fallbackArmed = false;
                st.fallbackArmAttempts = 0;
                st.originalWeapon = 0;
                log("[bodyguard-suppressors] guard %016llX assigned %s "
                    "(%08X)",
                    (unsigned long long)guard.hi, w.name, w.key);
            }
            return true;
        }
        return false;
    }
    void rotateAssignment(Entity guard, GuardState& st, const char* why) {
        log("[bodyguard-suppressors] guard %016llX rotating off %s: %s",
            (unsigned long long)guard.hi, st.assignedName, why);
        ++st.poolOffset;
        st.assignedWeapon = 0;
        st.loadoutConfirmed = false;
        st.giveAttempts = 0;
        st.grantStage = 0;
        st.stageStripped = false;
        st.strippedMask = 0;  // new assignment: strip budget resets
        st.lastTxOutcome = TxOutcome::unavailable;
        st.fitPendingPart = 0;
        st.fitPendingDeadlineMs = 0;
        st.fitAddPart = 0;
        st.fitAddAttempts = 0;
        st.trialPendingMod = 0;
        st.trialPendingUnknown = 0;
        st.nextGiveMs = nowMs + kGiveRetryMs;
    }
    // nullopt = the query itself failed (review #10): callers that
    // mutate must not read that as "unarmed". An OK status with a
    // false return is a definitive empty attach point (weapon 0).
    std::optional<uint32_t> weaponAtOpt(Entity guard, int32_t attach) {
        uint32_t weapon = 0xFFFFFFFFu;  // sentinel (L1)
        const Result r = call(nCurrentWeapon,
                              {guard.lo, guard.hi,
                               Word(reinterpret_cast<uintptr_t>(&weapon)),
                               Word(uint32_t(attach)), 0});
        if (!r.ok()) return std::nullopt;
        if (uint32_t(r.first) == 0) return 0;
        if (weapon == 0xFFFFFFFFu) return std::nullopt;  // unwritten
        return weapon;
    }
    uint32_t weaponAt(Entity guard, int32_t attach) {
        return weaponAtOpt(guard, attach).value_or(0);
    }
    // nullopt = ownership unknown: never strip/grant on it (#2/#10).
    std::optional<bool> ownsWeapon(Entity guard, uint32_t weapon) {
        const Result has =
            call(nHasWeapon, {guard.lo, guard.hi, Word(weapon), 0, 0});
        if (has.yes()) return true;
        const Result carrying =
            call(nCarryingWeapon, {guard.lo, guard.hi, Word(weapon)});
        if (carrying.yes()) return true;
        if (has.ok() && carrying.ok()) return false;
        return std::nullopt;
    }
    // Any attached weapon that is not the assigned gun (hand +
    // holsters). An already-accepted extra is skipped so it cannot
    // mask later pickups (review #7).
    struct ExtraWeapon { uint32_t weapon = 0; int32_t attach = -1; };
    // nullopt = an attach query failed: "unknown" must not be read
    // as "no extra" (that confirmed loadouts on a failed query).
    std::optional<ExtraWeapon> extraWeapon(Entity guard,
                                           uint32_t assigned,
                                           uint32_t acceptedExtra) {
        for (int32_t attach : {0, 1, 2, 3, 9, 10}) {
            const auto weapon = weaponAtOpt(guard, attach);
            if (!weapon) return std::nullopt;
            if (*weapon != 0 && *weapon != kWeaponUnarmed &&
                *weapon != kWeaponSpecUnarmed && *weapon != assigned &&
                *weapon != acceptedExtra)
                return ExtraWeapon{*weapon, attach};
        }
        return ExtraWeapon{};
    }
    // Targeted removal of one extra weapon by its inventory GUID.
    // v0.4.0 in game: _REMOVE_ALL_PED_WEAPONS_OF_CATEGORY {1,3} then
    // {1,2,3}+re-grant never cleared the extra sidearm (0x5595784F on
    // nearly every guard) -- enforceLoadout strip/re-granted forever,
    // never reached suppressor fitting, and the constant tx/strip/log
    // churn tanked FPS. Remove just the extra, bounded attempts, then
    // accept it and move on to the suppressor.
    bool removeExtraByGuid(Entity guard, ExtraWeapon extra, int32_t& outRet) {
        alignas(16) uint8_t guid[16]{};
        outRet = -999;
        // Verified item identity throughout (review #7): the slot
        // must still hold the extra we selected, the GUID read must
        // succeed and be non-zero, and the slot must still hold the
        // same weapon immediately before the removal call -- if the
        // engine re-equipped the assigned sidearm into this slot, we
        // abort instead of removing it. No broad category removal
        // happens on this path at all.
        if (weaponAt(guard, extra.attach) != extra.weapon) return false;
        if (!call(nGuidAtAttach,
                  {guard.lo, guard.hi,
                   Word(reinterpret_cast<uintptr_t>(guid)),
                   Word(uint32_t(extra.attach)), 0})
                 .yes())
            return false;
        bool guidNonZero = false;
        for (uint8_t b : guid) guidNonZero |= b != 0;
        if (!guidNonZero) return false;
        if (weaponAt(guard, extra.attach) != extra.weapon) return false;
        const Result r = call(nRemoveWeaponByGuid,
                              {guard.lo, guard.hi,
                               Word(reinterpret_cast<uintptr_t>(guid)),
                               Word(kLoadoutReason)});
        outRet = int32_t(r.first);
        return r.ok();
    }
    void removeCarryClasses(Entity guard, std::initializer_list<int32_t> cs) {
        for (int32_t carryClass : cs)
            call(nRemoveWeaponsOfCategory,
                 {guard.lo, guard.hi, Word(uint32_t(carryClass)), 0});
    }
    // Grant ladder. v0.2.0's single route (fit=2, never strip first)
    // was refused every time in game (accepted=0): the game will not
    // create the give task for these NPCs with full cheat-collection
    // carry slots, and VISE only documents _GIVE_ITEM_TO_PED for the
    // player / script-spawned peds. So walk stages, serialized
    // globally (inventory-tx attempts kTxGiveGapMs apart; the legacy
    // give-item route keeps kGiveGlobalGapMs -- the token scan behind
    // the synthetic native is the hitch), and only one pilot guard
    // may go past stage 0 until a grant is verified owned:
    //   0: inventory tx (no strip)
    //   1: strip longarm/class-1 (1/3), tx
    //   2: strip remaining class-2, tx (once per assignment)
    //   3: legacy fit=2 swap-remove
    // Review #2 rules: a strip stage is entered only when the tx
    // route is actually available (fingerprint base resolved, not
    // fault-disabled) -- otherwise the ladder jumps straight to the
    // legacy swap, which removes nothing without replacing it.
    // "Accepted" (enqueued) never proves the route; only verified
    // ownership after an accepted grant does. Accepted-but-never-
    // landed stops destructive escalation and goes to recovery
    // instead of stripping wider. Exhausting the last real stage
    // enters recovery immediately (no empty stage burning attempts
    // and backoff): re-arm via the Stealth collection, check the
    // result, verify a gun is in hand, bounded retries, and only
    // then claim re-armed in the log.
    bool txRouteAvailable() {
        return !txDisabled && resolveBase() != 0;
    }
    // Elect a pilot before anyone is gated on one (review #16):
    // losing the pilot must not stall every remaining grant. Prefer
    // a guard already past stage 0 (he is the one waiting), else any
    // unconfirmed, non-fallback guard.
    void electPilot() {
        if (grantRouteProven) return;
        const auto cur = guards.find(pilotGuard);
        if (cur != guards.end() && !cur->second.loadoutConfirmed &&
            !cur->second.fallback)
            return;  // current pilot still eligible
        pilotGuard = {};
        for (const auto& [guard, st] : guards)
            if (st.grantStage > 0 && !st.loadoutConfirmed &&
                !st.fallback) {
                pilotGuard = guard;
                return;
            }
        for (const auto& [guard, st] : guards)
            if (!st.loadoutConfirmed && !st.fallback) {
                pilotGuard = guard;
                return;
            }
    }
    // Recovery: every grant route refused (or accepted but never
    // landed). Preserve what he still holds if anything; otherwise
    // request the Stealth collection and verify, bounded.
    void enterFallback(Entity guard, GuardState& st, const char* why) {
        st.fallback = true;
        ++st.fallbackCycles;  // N-B1: bounded recovery rotations
        st.grantPending = false;
        st.weapon = 0;
        st.trialIndex = 0;
        st.trialPendingMod = 0;
        st.trialPendingUnknown = 0;
        st.announcedWeapon = 0;
        st.fallbackArmed = false;
        st.fallbackArmAttempts = 0;
        st.fallbackArmGaveUpLogged = false;
        st.nextFallbackArmMs = 0;
        grantPausedUntilMs = nowMs + kGrantPauseMs;
        st.nextGiveMs = grantPausedUntilMs;
        log("[bodyguard-suppressors] guard %016llX grant recovery for "
            "%s (%s, original weapon %08X); grants paused %llus "
            "(recovery %d/%d)",
            (unsigned long long)guard.hi, st.assignedName, why,
            st.originalWeapon,
            (unsigned long long)(kGrantPauseMs / 1000),
            st.fallbackCycles, kMaxFallbackRotations + 1);
        serviceFallbackArm(guard, st);
    }
    void serviceFallbackArm(Entity guard, GuardState& st) {
        if (!st.fallback || st.fallbackArmed) return;
        // H3: unknown equipped weapon defers -- never request the
        // collection over a gun we cannot see (weaponAtOpt, not the
        // 0-conflating weaponAt).
        const auto currentOpt = weaponAtOpt(guard, 0);
        if (!currentOpt) return;
        const uint32_t current = *currentOpt;
        if (!isUnarmedWeapon(current)) {
            st.fallbackArmed = true;
            log("[bodyguard-suppressors] guard %016llX fallback armed: "
                "holding %08X", (unsigned long long)guard.hi, current);
            return;
        }
        // Holstered but carrying a firearm in another attach slot:
        // equip it instead of requesting a collection over it.
        for (int32_t attach : {1, 2, 3, 9, 10}) {
            const auto carried = weaponAtOpt(guard, attach);
            if (!carried) return;  // unknown slot: defer, no edit
            if (!isUnarmedWeapon(*carried)) {
                call(nSetCurrentWeapon,
                     {guard.lo, guard.hi, Word(*carried), 1, 0, 0, 0, 4});
                st.nextFallbackArmMs = nowMs + kPendingWakeMs;
                return;  // verify in hand next service
            }
        }
        if (nowMs < st.nextFallbackArmMs) return;
        if (st.fallbackArmAttempts >= 3) {
            // Bounded attempts spent and still no gun in hand: say
            // so once instead of going silent (the old code only
            // logged when the 3rd call itself had failed).
            if (!st.fallbackArmGaveUpLogged) {
                st.fallbackArmGaveUpLogged = true;
                log("[bodyguard-suppressors] guard %016llX fallback "
                    "collection did not arm him after %d attempts; "
                    "staying unarmed until grant pause ends",
                    (unsigned long long)guard.hi,
                    st.fallbackArmAttempts);
            }
            return;
        }
        ++st.fallbackArmAttempts;
        st.nextFallbackArmMs = nowMs + 4000;
        const Result r = call(nGiveCollection,
                              {guard.lo, guard.hi,
                               Word(kStealthCollection),
                               Word(kLoadoutReason)});
        log("[bodyguard-suppressors] guard %016llX fallback Stealth "
            "collection requested attempt %d/3 status=%d ret=%llu; "
            "verifying next service",
            (unsigned long long)guard.hi, st.fallbackArmAttempts,
            int(r.status), (unsigned long long)r.first);
        if (st.fallbackArmAttempts >= 3 && !r.ok())
            log("[bodyguard-suppressors] guard %016llX fallback "
                "collection calls failing; guard may stay unarmed "
                "until grant pause ends",
                (unsigned long long)guard.hi);
    }
    bool giveAssigned(Entity guard, GuardState& st) {
        if (st.fallback || nowMs < st.nextGiveMs ||
            nowMs < globalNextGiveMs || nowMs < grantPausedUntilMs)
            return false;
        electPilot();
        if (st.grantVerifyFinal) {
            // The last accepted grant had its ownership-poll window
            // (enforceLoadout checked and still does not own it):
            // unknown ownership stops here, in recovery.
            st.grantVerifyFinal = false;
            enterFallback(guard, st,
                          "grant accepted but never landed");
            return false;
        }
        if (st.grantStage > 0 && !grantRouteProven && guard != pilotGuard)
            return false;  // pilot only past stage 0 until proven
        // No strip without a working replacement route (review #2):
        // tx stages are skipped entirely when the route is down.
        if (st.grantStage < 3 && !txRouteAvailable()) {
            log("[bodyguard-suppressors] guard %016llX tx route "
                "unavailable at stage %d; skipping to legacy swap "
                "(no strip)", (unsigned long long)guard.hi,
                st.grantStage);
            st.grantStage = 3;
            st.giveAttempts = 0;
            // The skip lands past stage 0, so the pilot gate applies
            // to this attempt too.
            if (!grantRouteProven && guard != pilotGuard)
                return false;
        }
        // H3: only a refused submit (carry cap plausible) may enter
        // a strip stage. A guard whose CPed/inventory did not
        // resolve, or a faulted route, keeps his weapon and goes
        // straight to the legacy swap / recovery.
        if ((st.grantStage == 1 || st.grantStage == 2) &&
            (st.lastTxOutcome == TxOutcome::noCped ||
             st.lastTxOutcome == TxOutcome::noInventory ||
             st.lastTxOutcome == TxOutcome::fault ||
             st.lastTxOutcome == TxOutcome::unavailable)) {
            log("[bodyguard-suppressors] guard %016llX tx outcome %s "
                "cannot be fixed by stripping; skipping strip stages "
                "to legacy swap (weapon kept)",
                (unsigned long long)guard.hi,
                txOutcomeName(st.lastTxOutcome));
            st.grantStage = 3;
            st.giveAttempts = 0;
            if (!grantRouteProven && guard != pilotGuard)
                return false;
        }
        // Preflight before strip (H3): at a strip stage, prove this
        // guard can accept a replacement -- identity still ours,
        // current weapon known, tx target resolves, a tx slot is
        // free -- before removing anything. Slot exhaustion and
        // unknown identity/weapon defer without consuming an
        // attempt; a failed preflight skips to the legacy swap.
        uint32_t wantedStripMask = 0;
        if (st.grantStage == 1) wantedStripMask = (1u << 1) | (1u << 3);
        if (st.grantStage == 2) wantedStripMask = (1u << 2);
        const uint32_t stripMaskWanted = wantedStripMask & ~st.strippedMask;
        uint32_t stripMask = stripMaskWanted;
        if (stripMask != 0) {
            if (!txSlotAvailable(nowMs)) {
                st.nextGiveMs = nowMs + 5000;
                return false;  // quarantined slots: defer, no strip
            }
            const Identity identity = revalidateGuard(guard, st);
            const auto currentOpt = weaponAtOpt(guard, 0);
            if (identity == Identity::unknown || !currentOpt) {
                st.nextGiveMs = nowMs + 2000;
                return false;  // unknown: no edit, retry
            }
            if (identity == Identity::lost) {
                st.identityLost = true;
                return false;
            }
            if (st.originalWeapon == 0 &&
                !isUnarmedWeapon(*currentOpt))
                st.originalWeapon = *currentOpt;
            const TxOutcome pre = preflightTx(resolveBase(), guard);
            if (pre != TxOutcome::ready) {
                st.lastTxOutcome = pre;
                if (pre == TxOutcome::fault) {
                    txDisabled = true;
                    log("%s", "[bodyguard-suppressors] inventory-tx "
                              "FAULT in preflight; route disabled "
                              "for session");
                }
                log("[bodyguard-suppressors] guard %016llX tx "
                    "preflight %s at stage %d; no strip, skipping to "
                    "legacy swap (weapon kept)",
                    (unsigned long long)guard.hi, txOutcomeName(pre),
                    st.grantStage);
                st.grantStage = 3;
                st.giveAttempts = 0;
                stripMask = 0;
                if (!grantRouteProven && guard != pilotGuard)
                    return false;
            }
        }
        const uint64_t giveGapMs =
            st.grantStage < 3 ? kTxGiveGapMs : kGiveGlobalGapMs;
        globalNextGiveMs = nowMs + giveGapMs;
        // Exponential-ish per-guard backoff, capped.
        const uint64_t backoff = std::min(
            kGiveBackoffCapMs,
            kGiveRetryMs << std::min(st.grantStage, 4));
        st.nextGiveMs = nowMs + backoff;
        ++st.giveAttempts;
        if (st.originalWeapon == 0) {
            if (const auto currentOpt = weaponAtOpt(guard, 0);
                currentOpt && !isUnarmedWeapon(*currentOpt))
                st.originalWeapon = *currentOpt;
        }

        bool accepted = false;
        const char* route = "?";
        TxOutcome txOutcome = TxOutcome::unavailable;
        bool txUsed = false;
        Result legacy{};
        auto giveTx = [&](const char* name) {
            route = name;
            txUsed = true;
            const TxResult tr = submitWeaponAcquire(
                resolveBase(), guard, st.assignedWeapon,
                st.assignedAmmo, nowMs);
            txOutcome = tr.outcome;
            st.lastTxOutcome = tr.outcome;
            accepted = tr.outcome == TxOutcome::enqueued;
            if (tr.outcome == TxOutcome::fault) {
                txDisabled = true;
                log("%s", "[bodyguard-suppressors] inventory-tx FAULT; "
                          "route disabled for session");
            }
        };
        switch (st.grantStage) {
            case 0: giveTx("tx"); break;
            case 1:
            case 2: {
                // Strip once per assignment (H3): each carry class
                // is removed at most once for this assigned gun --
                // stage 1 frees longarm/class-1, stage 2 only the
                // remaining class 2, never a repeat blanket strip.
                if (stripMask != 0) {
                    for (int32_t c : {1, 2, 3})
                        if (stripMask & (1u << c))
                            call(nRemoveWeaponsOfCategory,
                                 {guard.lo, guard.hi,
                                  Word(uint32_t(c)), 0});
                    st.strippedMask |= stripMask;
                    st.stageStripped = true;
                    log("[bodyguard-suppressors] guard %016llX stripped "
                        "carry classes mask=%X for %s grant "
                        "(preflight ready, once per assignment)",
                        (unsigned long long)guard.hi, stripMask,
                        st.assignedName);
                }
                giveTx(st.grantStage == 1 ? "strip13+tx"
                                          : "strip2+tx");
                break;
            }
            default:  // stage 3: legacy fit=2 swap-remove
                route = "fit2-swap-remove";
                legacy = call(nGiveItem, {guard.lo, guard.hi,
                                          Word(st.assignedWeapon), 1, 2});
                accepted = legacy.ok() &&
                           uint32_t(legacy.first) != 0;
                break;
        }
        // Slot exhaustion is a deferral, not a failed attempt: the
        // quarantined buffers may still be engine-held, so wait and
        // retry the same stage without burning the ladder.
        if (txUsed && txOutcome == TxOutcome::slotExhausted) {
            --st.giveAttempts;
            st.nextGiveMs = nowMs + 5000;
            globalNextGiveMs = nowMs + kTxGiveGapMs;
            return false;
        }
        // Log first attempt per stage only, with only the selected
        // route's result fields (review #17). Accepted = enqueued
        // only; ownership is verified separately in enforceLoadout.
        if (st.giveAttempts == 1) {
            if (txUsed)
                log("[bodyguard-suppressors] guard %016llX give %s "
                    "stage %d %s enqueued=%d txOutcome=%s "
                    "(ownership unverified)",
                    (unsigned long long)guard.hi, st.assignedName,
                    st.grantStage, route, accepted ? 1 : 0,
                    txOutcomeName(txOutcome));
            else
                log("[bodyguard-suppressors] guard %016llX give %s "
                    "stage %d %s accepted=%d status=%d (ownership "
                    "unverified)", (unsigned long long)guard.hi,
                    st.assignedName, st.grantStage, route,
                    accepted ? 1 : 0, int(legacy.status));
        }
        st.grantPending = accepted;
        if (accepted) {
            // Ownership is polled on the pending wake-up (~400 ms);
            // this only gates a duplicate grant if it hasn't landed.
            // The route is NOT proven yet (review #2/#16).
            st.nextGiveMs = nowMs + 2000;
            if (st.giveAttempts >= kGiveAttemptsPerStage) {
                // Accepted at the attempt cap: give this grant its
                // ownership-poll window, then recover if it still
                // has not landed -- no wider strip, no empty stage.
                st.grantVerifyFinal = true;
            }
            return true;
        }
        // Typed abort outcomes (H3): stripping cannot fix a missing
        // CPed/inventory or a faulted route, so do not burn the
        // remaining stage attempts or escalate -- legacy next.
        if (txUsed && st.grantStage < 3 &&
            (txOutcome == TxOutcome::noCped ||
             txOutcome == TxOutcome::noInventory ||
             txOutcome == TxOutcome::fault ||
             txOutcome == TxOutcome::unavailable)) {
            st.grantStage = 3;
            st.giveAttempts = 0;
            st.nextGiveMs = nowMs + giveGapMs;
            return false;
        }
        if (st.giveAttempts < kGiveAttemptsPerStage) return false;
        // Stage exhausted: advance, or recover immediately after the
        // last real stage.
        st.giveAttempts = 0;
        if (st.grantStage < 3) {
            ++st.grantStage;
            st.nextGiveMs = nowMs + giveGapMs;
            return false;
        }
        enterFallback(guard, st, "all grant routes refused");
        return false;
    }
    // Returns true when the guard owns only the assigned gun and it is
    // current, so suppressor fitting may run.
    bool enforceLoadout(Entity guard, GuardState& st) {
        if (st.fallback) {
            if (nowMs < grantPausedUntilMs) return false;
            if (st.fallbackCycles > kMaxFallbackRotations) {
                // N-B1: break the fallback -> rotate -> strip ->
                // fallback cycle. After the bounded rotations this
                // guard stays on his fallback gun (suppressed/loud
                // following still applies) for the session instead
                // of churning the ladder every pause.
                if (!st.fallbackExhaustedLogged) {
                    st.fallbackExhaustedLogged = true;
                    log("[bodyguard-suppressors] guard %016llX grant "
                        "recovery exhausted after %d cycles; staying "
                        "on fallback weapon, no more grant ladder",
                        (unsigned long long)guard.hi,
                        st.fallbackCycles);
                }
                st.wakeInMs = kFallbackRecheckMs;
                return false;
            }
            // Pause over: retry the ladder on the next pool gun.
            st.fallback = false;
            rotateAssignment(guard, st, "grant pause over, retrying");
        }
        if (!assignWeapon(guard, st)) {
            st.wakeInMs = kScanMs * 4;  // no usable candidate: slow retry
            return false;
        }
        const uint32_t assigned = st.assignedWeapon;
        const auto owns = ownsWeapon(guard, assigned);
        if (!owns) {
            // Ownership unknown (review #2/#10): no grant, no strip.
            st.wakeInMs = kPendingWakeMs;
            return false;
        }
        if (!*owns) {
            st.loadoutConfirmed = false;
            giveAssigned(guard, st);
            // Accepted grant: poll ownership promptly. Refused /
            // backoff / pilot-gated: wake when a retry is due
            // (capped, so pause/pilot state is rechecked regularly).
            st.wakeInMs = st.grantPending
                              ? kPendingWakeMs
                              : std::clamp<uint64_t>(
                                    st.nextGiveMs > nowMs
                                        ? st.nextGiveMs - nowMs
                                        : kPendingWakeMs,
                                    kPendingWakeMs, kScanMs * 4);
            return false;
        }
        // Only verified ownership following an accepted grant proves
        // the route (review #2/#16); pre-owning the assigned gun
        // proves nothing about grants for the rest of the squad.
        if (st.grantPending && !grantRouteProven) {
            grantRouteProven = true;
            log("[bodyguard-suppressors] grant route proven: guard "
                "%016llX verified owning %s after accepted grant",
                (unsigned long long)guard.hi, st.assignedName);
        }
        st.grantPending = false;
        st.grantVerifyFinal = false;
        st.fallback = false;
        st.fallbackCycles = 0;  // verified ownership resets recovery
        st.fallbackExhaustedLogged = false;
        releaseTxSlots(guard, assigned);  // M3: proven completion
        st.giveAttempts = 0;
        st.grantStage = 0;
        // Confirmed guards: attach-point extra scan (6 natives) at most
        // every 20 s instead of every service (hitch profile).
        const bool extraDue = !st.loadoutConfirmed ||
                              nowMs >= st.nextExtraCheckMs;
        if (extraDue) st.nextExtraCheckMs = nowMs + 20000;
        const std::optional<ExtraWeapon> extraOpt =
            extraDue ? extraWeapon(guard, assigned,
                                   st.extraAcceptedWeapon)
                     : ExtraWeapon{};
        if (extraDue && !extraOpt) {
            // Attach query failed: do not confirm the loadout on an
            // unknown extra scan; retry on the pending wake.
            st.wakeInMs = kPendingWakeMs;
            return false;
        }
        const ExtraWeapon extra = extraOpt.value_or(ExtraWeapon{});
        if (extra.weapon != 0) {
            if (st.extraWeaponSeen != extra.weapon) {
                st.extraWeaponSeen = extra.weapon;
                st.extraRemovalAttempts = 0;
            }
            // Bounded, spaced targeted removals. Never strip the
            // assigned gun again (that was the v0.4.0 loop).
            if (st.extraRemovalAttempts < 3 &&
                nowMs - st.lastExtraRemovalMs >= 4000) {
                // Targeted GUID removal only -- no broad category
                // strip that could invalidate the target (review #7).
                int32_t ret = -999;
                const bool called = removeExtraByGuid(guard, extra, ret);
                ++st.extraRemovalAttempts;
                st.lastExtraRemovalMs = nowMs;
                log("[bodyguard-suppressors] guard %016llX extra weapon "
                    "%08X attach=%d remove-by-guid attempt %d called=%d "
                    "ret=%d",
                    (unsigned long long)guard.hi, extra.weapon,
                    extra.attach, st.extraRemovalAttempts, called ? 1 : 0,
                    ret);
                st.wakeInMs = kPendingWakeMs;
                return false;  // let the async removal land
            }
            if (st.extraRemovalAttempts >= 3) {
                // Removal isn't taking (or Kerosene re-arms him):
                // accept the holstered extra for good (until the
                // assignment changes) and get on with equipping +
                // suppressing the assigned gun. No retry churn.
                st.extraAcceptedWeapon = extra.weapon;
                st.extraRemovalAttempts = 0;
                log("[bodyguard-suppressors] guard %016llX extra weapon "
                    "%08X persists; accepting it, suppressing "
                    "%s anyway",
                    (unsigned long long)guard.hi, extra.weapon,
                    st.assignedName);
            } else {
                // Spacing between removal attempts: wake when due.
                const uint64_t elapsed = nowMs - st.lastExtraRemovalMs;
                st.wakeInMs = elapsed >= 4000 ? kPendingWakeMs
                                              : 4000 - elapsed;
                return false;
            }
        }
        if (!st.loadoutConfirmed) {
            // No belt-and-braces category strip (review #7): the
            // attach-point scan above is the extra check, and a
            // broad removal could take a weapon we just verified.
            st.loadoutConfirmed = true;
            if (st.extraAcceptedWeapon)
                log("[bodyguard-suppressors] guard %016llX loadout "
                    "confirmed: %s + accepted extra %08X",
                    (unsigned long long)guard.hi, st.assignedName,
                    st.extraAcceptedWeapon);
            else
                log("[bodyguard-suppressors] guard %016llX loadout "
                    "confirmed: %s only",
                    (unsigned long long)guard.hi, st.assignedName);
        }
        const auto currentOpt = weaponAtOpt(guard, 0);
        const bool holstered = currentOpt &&
                               isUnarmedWeapon(*currentOpt);
        if (!currentOpt) {
            // Unknown current weapon is not "not current": no equip
            // mutation and no equip-attempt budget burned on a
            // failed query; retry on the pending wake.
            st.wakeInMs = kPendingWakeMs;
            return false;
        }
        if (*currentOpt != assigned) {
            // Holstered on purpose (player holstered, loadout already
            // confirmed): fitting waits for the draw, do not fight
            // serviceHolster by re-equipping.
            if (holstered && matchHolster && !desiredDrawn &&
                st.stateConfirmed) {
                st.wakeInMs = kConfirmedRecheckMs;
                return false;
            }
            // Bounded, spaced equip retries (review #9): a refused
            // equip must not repeat every service forever.
            if (st.equipAttempts >= 5) {
                if (st.loggedEquipFor != assigned) {
                    st.loggedEquipFor = assigned;
                    log("[bodyguard-suppressors] guard %016llX equip "
                        "%s refused %d times; backing off",
                        (unsigned long long)guard.hi, st.assignedName,
                        st.equipAttempts);
                }
                st.equipAttempts = 0;
                st.lastEquipMs = nowMs;
                st.wakeInMs = 30000;
                return false;
            }
            if (nowMs - st.lastEquipMs < 1000 && st.equipAttempts > 0) {
                st.wakeInMs = 1000 - (nowMs - st.lastEquipMs);
                return false;
            }
            ++st.equipAttempts;
            st.lastEquipMs = nowMs;
            if (st.loggedEquipFor != assigned) {
                st.loggedEquipFor = assigned;
                log("[bodyguard-suppressors] guard %016llX %s not "
                    "current; equipping attempt %d/5 (fitting waits)",
                    (unsigned long long)guard.hi, st.assignedName,
                    st.equipAttempts);
            }
            call(nSetCurrentWeapon,
                 {guard.lo, guard.hi, Word(assigned), 1, 0, 0, 0, 4});
            st.wakeInMs = kPendingWakeMs;
            return false;  // let the equip land before fitting
        }
        st.equipAttempts = 0;
        st.loggedEquipFor = 0;
        if (!st.ammoRefilled) {
            // Check the result (review #17); bounded retries.
            const Result r = call(nRefillAmmo, {guard.lo, guard.hi});
            if (r.yes()) {
                st.ammoRefilled = true;
            } else if (++st.ammoAttempts >= 3) {
                st.ammoRefilled = true;  // give up quietly, no churn
                log("[bodyguard-suppressors] guard %016llX ammo "
                    "refill refused %d times (status=%d); giving up",
                    (unsigned long long)guard.hi, st.ammoAttempts,
                    int(r.status));
            }
        }
        return true;
    }

    // Catalog fallback when _GET_MODIFICATIONS_OF_WEAPON_ITEM yields no
    // list (v0.3.0 in game): walk the mod-item catalog directly
    // (vise-menu read_mod_item_index: catalog ptr @base+0x0AB83EB8,
    // heap @base+0x0AB83EC0, capacity@+0x10 count@+0x14 offsets@+0x18,
    // entry=heap+offsets[i], valid byte +0x19==1, key +0x20) and keep
    // hashes the game itself says this guard's weapon GUID accepts.
    // Chunked (24 entries, >=1.5 s apart) so a multi-thousand-entry catalog
    // never lands in one tick; cursor/candidates cached per weapon.
    void catalogScanChunk(Entity guard, uint32_t weapon) {
        if (catalogDone.contains(weapon)) return;
        // Hitch profile (v0.5.0): 100 entries/service, up to 3
        // VirtualQuery-guarded copies + a can-accept native per entry,
        // repeated every ~2 s for the one unsilenced gun -- that was
        // the recurring hitch. Now: 24 entries, >=1.5 s between
        // chunks globally, cached catalog header, batched offsets.
        if (nowMs - lastCatalogChunkMs < kCatalogChunkGapMs) return;
        if (const auto it = catalogRetryAt.find(weapon);
            it != catalogRetryAt.end() && nowMs < it->second)
            return;
        const uintptr_t base = resolveBase();
        if (!base) {  // transient: retry, don't truncate discovery
            catalogRetryAt[weapon] = nowMs + 30000;
            return;
        }
        alignas(16) uint8_t guid[16]{};
        const bool guidOk = call(nWeaponGuid,
                                 {guard.lo, guard.hi,
                                  Word(reinterpret_cast<uintptr_t>(guid))})
                                .yes();
        const Result invR = call(nInventoryId, {guard.lo, guard.hi});
        const int32_t invId = int32_t(invR.first);
        bool guidNonZero = false;
        for (uint8_t b : guid) guidNonZero |= b != 0;
        // Failed inventory-ID / GUID reads abort the route (review
        // #8): never feed a default id into the accept test.
        if (!guidOk || !guidNonZero || !invR.ok()) {
            log("[bodyguard-suppressors] weapon %08X catalog route: no "
                "weapon GUID (invId=%d); retry in 30s",
                weapon, invId);
            catalogRetryAt[weapon] = nowMs + 30000;
            return;
        }
        if (!catalogPtr) {  // read + cache the header once
            uint32_t capacity = 0;
            if (!copyGuarded(&catalogPtr, base + kRvaModItemCatalog, 8) ||
                !copyGuarded(&catalogHeap, base + kRvaItemDatabaseBase, 8) ||
                catalogPtr < 0x10000 || catalogHeap < 0x10000 ||
                !copyGuarded(&capacity, catalogPtr + 0x10, 4) ||
                !copyGuarded(&catalogCount, catalogPtr + 0x14, 4) ||
                !copyGuarded(&catalogOffsets, catalogPtr + 0x18, 8) ||
                catalogCount > capacity || catalogCount > (1u << 20) ||
                capacity > (1u << 20) || catalogOffsets < 0x10000 ||
                !readable(catalogOffsets, size_t(catalogCount) * 4)) {
                log("[bodyguard-suppressors] mod catalog unreadable "
                    "catalog=%llX heap=%llX count=%u cap=%u; retry in 30s",
                    (unsigned long long)catalogPtr,
                    (unsigned long long)catalogHeap, catalogCount, capacity);
                catalogPtr = catalogHeap = catalogOffsets = 0;
                catalogCount = 0;
                catalogRetryAt[weapon] = nowMs + 30000;
                return;
            }
        }
        if (!catalogLogged) {
            catalogLogged = true;
            log("[bodyguard-suppressors] mod catalog count=%u; GUID "
                "accept-test discovery for %08X (invId=%d)",
                catalogCount, weapon, invId);
        }
        lastCatalogChunkMs = nowMs;
        size_t& cursor = catalogCursor[weapon];
        const size_t end =
            std::min<size_t>(catalogCount, cursor + kCatalogChunkEntries);
        // Batch the offsets for this chunk: one guarded copy.
        uint32_t offs[kCatalogChunkEntries]{};
        const size_t n = end - cursor;
        if (!copyGuarded(offs, catalogOffsets + cursor * 4, n * 4)) {
            catalogRetryAt[weapon] = nowMs + 30000;
            return;
        }
        for (size_t i = 0; i < n; ++i, ++cursor) {
            if (offs[i] == 0 || offs[i] > (64u << 20)) continue;
            const uintptr_t item = catalogHeap + offs[i];
            // valid byte @+0x19, key @+0x20: one 12-byte guarded copy.
            uint8_t fields[12]{};
            if (!copyGuarded(fields, item + 0x19, sizeof fields) ||
                fields[0] != 1)
                continue;
            uint32_t key = 0;
            std::memcpy(&key, fields + 7, 4);
            if (key == 0 || key == weapon) continue;
            if (call(nCanAcceptComponent,
                     {Word(uint32_t(invId)),
                      Word(reinterpret_cast<uintptr_t>(guid)), Word(key)})
                    .yes())
                acceptedMods[weapon].push_back(key);
        }
        if (cursor >= catalogCount) {
            catalogDone.insert(weapon);
            log("[bodyguard-suppressors] weapon %08X catalog scan done: "
                "%zu accepted mods",
                weapon, acceptedMods[weapon].size());
        }
    }

    // Returns false only when the assigned gun has no suppressor mod and
    // the guard should rotate to the next pool candidate.
    // assignedOnly=false is the fallback path: suppress whatever the
    // guard currently holds when grants are being refused.
    enum class FitResult { silenced, pending, failedFinal };
    // Fit one known suppressor part. v0.5.0 poisoned the route for the
    // whole session on a single same-frame failure (add -> immediate
    // silenced check -> remove + aftermathFailed). Now: remove any
    // stock muzzle occupant first (ES18 compensator), leave a fitted
    // part in place and confirm silenced on a later service, and only
    // give up on a part after kSuppressorMaxFailures distinct failures,
    // counted at most once per kSuppressorFailureGapMs so v0.7.0's
    // ~400 ms pending wake-ups can't burn the failure budget before a
    // lagging silenced flag has had time to land.
    FitResult tryFitSuppressor(Entity guard, GuardState& st, uint32_t weapon,
                               Entity weaponObj, uint32_t part,
                               uint32_t stockMuzzle, const char* label,
                               const char* gunName, int& failCount,
                               bool& gaveUp) {
        auto modOn = [&](uint32_t mod) -> std::optional<bool> {
            const Result r = call(nModOnWeapon,
                                  {weaponObj.lo, weaponObj.hi, Word(mod)});
            if (!r.ok()) return std::nullopt;
            return uint32_t(r.first) != 0;
        };
        // Candidate identity (M4): add attempts belong to one
        // guard+weapon-object+part. A different part or a replaced
        // weapon object starts a fresh bounded candidate.
        if (st.fitAddPart != part || !(st.fitWeaponObj == weaponObj)) {
            st.fitAddPart = part;
            st.fitWeaponObj = weaponObj;
            st.fitAddAttempts = 0;
            if (st.fitPendingPart != part) {
                st.fitPendingPart = 0;
                st.fitPendingDeadlineMs = 0;
            }
        }
        if (stockMuzzle != 0) {
            const auto stockOn = modOn(stockMuzzle);
            if (!stockOn) return FitResult::pending;  // unknown: no edit
            if (*stockOn) {
                // Bounded, spaced, verified removal (review #9): a
                // refused stock-muzzle removal used to log success
                // and repeat every service forever.
                if (st.stockRemoveAttempts >= kSuppressorMaxFailures) {
                    log("[bodyguard-suppressors] guard %016llX stock "
                        "muzzle %08X on %s removal refused %d times; "
                        "giving up on %s suppressor for this guard",
                        (unsigned long long)guard.hi, stockMuzzle,
                        gunName, st.stockRemoveAttempts, label);
                    gaveUp = true;
                    return FitResult::failedFinal;
                }
                if (st.stockRemoveAttempts > 0 &&
                    nowMs - st.lastStockRemoveMs <
                        kSuppressorFailureGapMs)
                    return FitResult::pending;
                ++st.stockRemoveAttempts;
                st.lastStockRemoveMs = nowMs;
                const Result r = call(nRemoveComponent,
                                      {weaponObj.lo, weaponObj.hi,
                                       Word(stockMuzzle)});
                const auto stillOn = modOn(stockMuzzle);
                if (stillOn && !*stillOn) {
                    st.stockRemoveAttempts = 0;
                    st.stockMuzzleRemoved = true;
                    // N-B4: a fresh suppressed period re-arms the
                    // loud-state compensator restore from zero.
                    st.stockRestoreAttempts = 0;
                    st.stockRestoreAtMs = 0;
                    st.stockRestoreVerify = false;
                    st.stockRestoreGaveUpLogged = false;
                    log("[bodyguard-suppressors] guard %016llX removed "
                        "stock muzzle %08X from %s before fitting %s "
                        "suppressor (verified absent)",
                        (unsigned long long)guard.hi, stockMuzzle,
                        gunName, label);
                } else {
                    log("[bodyguard-suppressors] guard %016llX stock "
                        "muzzle %08X removal attempt %d/%d on %s "
                        "status=%d stillOn=%d",
                        (unsigned long long)guard.hi, stockMuzzle,
                        st.stockRemoveAttempts, kSuppressorMaxFailures,
                        gunName, int(r.status),
                        stillOn ? (*stillOn ? 1 : 0) : -1);
                }
                return FitResult::pending;  // confirm / retry spaced
            }
            st.stockRemoveAttempts = 0;
            st.stockMuzzleRemoved = true;
        }
        const auto alreadyOn = modOn(part);
        if (!alreadyOn) return FitResult::pending;  // unknown: no edit
        if (*alreadyOn) {
            if (st.fitPendingPart != part) {
                // First sighting of this fitted part: start the
                // confirm deadline once instead of counting a
                // failure or re-adding.
                st.fitPendingPart = part;
                st.fitPendingSinceMs = nowMs;
                st.fitPendingDeadlineMs = nowMs + kFitConfirmMs;
                return FitResult::pending;
            }
            if (nowMs < st.fitPendingDeadlineMs)
                return FitResult::pending;  // silenced flag may lag
            // Deadline passed, fitted, still not silenced
            // (servicePrimary checked explicitly): count this
            // candidate failure once and clear the pending state so
            // the next check starts a fresh deadline.
            st.fitPendingPart = 0;
            st.fitPendingDeadlineMs = 0;
            if (++failCount >= kSuppressorMaxFailures) {
                call(nRemoveComponent,
                     {weaponObj.lo, weaponObj.hi, Word(part)});
                gaveUp = true;
                log("[bodyguard-suppressors] %s suppressor %08X on %s "
                    "fitted but never silenced after %d checks; "
                    "giving up on this part for this guard",
                    label, part, gunName, failCount);
                return FitResult::failedFinal;
            }
            log("[bodyguard-suppressors] %s suppressor %08X on %s "
                "fitted, not silenced yet (check %d/%d)",
                label, part, gunName, failCount,
                kSuppressorMaxFailures);
            return FitResult::pending;
        }
        // Part verified absent.
        if (st.fitPendingPart == part) {
            if (nowMs < st.fitPendingDeadlineMs)
                return FitResult::pending;  // M4: accepted add may
                                            // still land; no re-add
            // Deadline passed and the part never materialized:
            // count the attempt once (the old code reset the
            // timestamp on every accepted add and retried forever).
            st.fitPendingPart = 0;
            st.fitPendingDeadlineMs = 0;
            ++failCount;
            log("[bodyguard-suppressors] %s suppressor %08X on %s "
                "add %d/%d never materialized; counted once",
                label, part, gunName, st.fitAddAttempts,
                kSuppressorMaxFailures);
            if (st.fitAddAttempts >= kSuppressorMaxFailures ||
                failCount >= kSuppressorMaxFailures) {
                gaveUp = true;
                log("[bodyguard-suppressors] %s suppressor %08X on "
                    "%s giving up on this part for this guard",
                    label, part, gunName);
                return FitResult::failedFinal;
            }
            // Fall through to the next bounded add.
        }
        if (st.fitAddAttempts >= kSuppressorMaxFailures) {
            gaveUp = true;
            return FitResult::failedFinal;
        }
        ++st.fitAddAttempts;
        const bool added = addMod(weaponObj, part);
        // Deadline set once for this attempt; later services wait
        // for it instead of resetting it (M4).
        st.fitPendingPart = part;
        st.fitPendingSinceMs = nowMs;
        st.fitPendingDeadlineMs = nowMs + kFitConfirmMs;
        const auto silenced = queryBool(nSilenced, guard);
        const auto onNow = modOn(part);
        if (added && silenced && *silenced && onNow && *onNow) {
            // Cache/attribute only a verified fitted part (#10).
            suppressorFor[weapon] = part;
            failCount = 0;
            st.fitAddAttempts = 0;
            st.fittedPart = part;
            st.fitPendingPart = 0;
            st.fitPendingDeadlineMs = 0;
            st.stateConfirmed = true;
            // N-B4: verified suppression re-arms compensator restore.
            st.stockRestoreAttempts = 0;
            st.stockRestoreAtMs = 0;
            st.stockRestoreVerify = false;
            st.stockRestoreGaveUpLogged = false;
            log("[bodyguard-suppressors] guard %016llX %s suppressor "
                "%08X fitted on %s (verified)",
                (unsigned long long)guard.hi, label, part, gunName);
            st.announcedWeapon = 0;  // announce silenced next service
            return FitResult::silenced;
        }
        log("[bodyguard-suppressors] guard %016llX %s suppressor %08X "
            "add %d/%d on %s (accepted=%d); awaiting confirm deadline",
            (unsigned long long)guard.hi, label, part,
            st.fitAddAttempts, kSuppressorMaxFailures, gunName,
            added ? 1 : 0);
        return FitResult::pending;
    }


    // Desired state is loud (player's gun is unsuppressed, or config
    // always_loud): take the suppressor off. Known parts only -- pool
    // Aftermath/alt and the cached discovered suppressor; we never
    // strip unknown mods hunting for one. ES18 gets its stock
    // compensator back. Review #9/#10: unknown silenced/presence
    // answers change nothing; a removal only counts (and only logs
    // success) when the part is verified absent afterwards; refused
    // removals are capped per guard+part with backoff, then accepted
    // instead of repeating every service.
    bool serviceLoud(Entity guard, GuardState& st, uint32_t weapon) {
        const LoadoutWeapon* pw = poolWeapon(weapon);
        const auto silenced = queryBool(nSilenced, guard);
        if (!silenced) {  // unknown is not loud
            st.wakeInMs = kPendingWakeMs;
            return true;
        }
        if (!*silenced) {
            st.fitPendingPart = 0;
            st.fitPendingDeadlineMs = 0;
            st.fitAddPart = 0;
            st.fitAddAttempts = 0;
            st.trialPendingMod = 0;
            st.trialPendingUnknown = 0;
            st.fittedPart = 0;
            st.loudFailures = 0;
            st.loudFailPart = 0;
            st.loudAccepted = false;
            // Restore the stock muzzle part (ES18 compensator) if the
            // suppressor fit took it off -- deferred ~1.5 s past the
            // flip so the refit (another weapon-object rebuild) never
            // lands in the same tick as the suppressor removal. The
            // refit is verified present on a later service before it
            // counts as done.
            if (pw && pw->stockMuzzle != 0 &&
                st.stockRestoreAttempts < kSuppressorMaxFailures) {
                if (st.stockRestoreAtMs == 0)
                    st.stockRestoreAtMs = nowMs + 1500;
                if (nowMs >= st.stockRestoreAtMs) {
                    const Entity weaponObj =
                        call(nWeaponEntity, {guard.lo, guard.hi, 0})
                            .entity();
                    if (weaponObj) {
                        const Result onR = call(
                            nModOnWeapon,
                            {weaponObj.lo, weaponObj.hi,
                             Word(pw->stockMuzzle)});
                        if (onR.ok() && uint32_t(onR.first) != 0) {
                            if (st.stockRestoreVerify)
                                log("[bodyguard-suppressors] guard "
                                    "%016llX stock muzzle %08X on %s "
                                    "restore verified",
                                    (unsigned long long)guard.hi,
                                    pw->stockMuzzle, pw->name);
                            st.stockRestoreVerify = false;
                            st.stockMuzzleRemoved = false;
                            st.stockRestoreAttempts =
                                kSuppressorMaxFailures;  // done
                        } else if (onR.ok()) {
                            ++st.stockRestoreAttempts;
                            const bool added =
                                addMod(weaponObj, pw->stockMuzzle);
                            st.stockRestoreVerify = added;
                            st.stockRestoreAtMs = nowMs + 1500;
                            log("[bodyguard-suppressors] guard %016llX "
                                "stock muzzle %08X restore on %s "
                                "requested (add=%d, attempt %d/%d); "
                                "verifying next service",
                                (unsigned long long)guard.hi,
                                pw->stockMuzzle, pw->name,
                                added ? 1 : 0,
                                st.stockRestoreAttempts,
                                kSuppressorMaxFailures);
                            st.stateConfirmed = false;
                            st.wakeInMs = 1500;
                            return true;
                        }
                        // Presence unknown: change nothing, and
                        // wake promptly to verify instead of
                        // settling into the confirmed recheck with
                        // a restore still unverified (N-B4).
                        st.stateConfirmed = false;
                        st.wakeInMs = 1500;
                        return true;
                    }
                    // No weapon object yet: restore still pending.
                    st.stateConfirmed = false;
                    st.wakeInMs = 1500;
                    return true;
                }
            }
            if (pw && pw->stockMuzzle != 0 && st.stockMuzzleRemoved &&
                st.stockRestoreAttempts >= kSuppressorMaxFailures &&
                !st.stockRestoreGaveUpLogged) {
                // Bounded restore exhausted: say so once, then
                // settle loud without the compensator (N-B4).
                st.stockRestoreGaveUpLogged = true;
                st.stockRestoreVerify = false;
                log("[bodyguard-suppressors] guard %016llX stock "
                    "muzzle %08X restore on %s gave up after %d "
                    "attempts; staying loud without it",
                    (unsigned long long)guard.hi, pw->stockMuzzle,
                    pw->name, st.stockRestoreAttempts);
            }
            st.stateConfirmed = true;
            st.wakeInMs = (pw && pw->stockMuzzle != 0 &&
                           st.stockRestoreAttempts <
                               kSuppressorMaxFailures &&
                           st.stockRestoreAtMs > nowMs)
                              ? st.stockRestoreAtMs - nowMs
                              : kConfirmedRecheckMs;
            if (st.announcedWeapon != weapon) {
                st.announcedWeapon = weapon;
                log("[bodyguard-suppressors] guard %016llX weapon %08X "
                    "loud (%s)", (unsigned long long)guard.hi, weapon,
                    st.source);
            }
            return true;
        }
        // Explicitly silenced, desired loud.
        if (st.loudAccepted) {
            st.stateConfirmed = true;  // capped out earlier; no churn
            st.wakeInMs = kConfirmedRecheckMs;
            return true;
        }
        st.stateConfirmed = false;
        const Entity weaponObj =
            call(nWeaponEntity, {guard.lo, guard.hi, 0}).entity();
        if (!weaponObj) return true;  // fitting waits, as suppressed path
        uint32_t parts[5]{};
        size_t nParts = 0;
        auto addPart = [&](uint32_t part) {
            if (!part) return;
            for (size_t i = 0; i < nParts; ++i)
                if (parts[i] == part) return;
            parts[nParts++] = part;
        };
        addPart(st.fittedPart);  // verified fitted part first
        if (pw) {
            addPart(pw->aftermath);
            addPart(pw->altSuppressor);
        }
        if (const auto it = suppressorFor.find(weapon);
            it != suppressorFor.end())
            addPart(it->second);
        addPart(st.fitPendingPart);
        bool anyUnknown = false;
        for (size_t i = 0; i < nParts; ++i) {
            const uint32_t part = parts[i];
            const Result onR = call(nModOnWeapon,
                                    {weaponObj.lo, weaponObj.hi,
                                     Word(part)});
            if (!onR.ok()) { anyUnknown = true; continue; }
            if (uint32_t(onR.first) == 0) continue;  // verified absent
            // Present: attempt removal, spaced after a prior refusal
            // of this same part.
            if (st.loudFailPart == part && st.loudFailures > 0 &&
                nowMs - st.lastLoudFailMs < kSuppressorFailureGapMs) {
                st.wakeInMs =
                    kSuppressorFailureGapMs - (nowMs - st.lastLoudFailMs);
                return true;
            }
            const Result r = call(nRemoveComponent,
                                  {weaponObj.lo, weaponObj.hi,
                                   Word(part)});
            const Result afterR = call(nModOnWeapon,
                                       {weaponObj.lo, weaponObj.hi,
                                        Word(part)});
            const auto silencedAfter = queryBool(nSilenced, guard);
            if (afterR.ok() && uint32_t(afterR.first) == 0) {
                log("[bodyguard-suppressors] guard %016llX removed "
                    "suppressor %08X from weapon %08X (verified "
                    "absent, following player)",
                    (unsigned long long)guard.hi, part, weapon);
                if (st.fittedPart == part) st.fittedPart = 0;
                if (st.fitPendingPart == part) {
                    st.fitPendingPart = 0;
                    st.fitPendingDeadlineMs = 0;
                }
                st.fitAddPart = 0;
                st.fitAddAttempts = 0;
                st.loudFailures = 0;
                st.loudFailPart = 0;
                if (silencedAfter && !*silencedAfter) {
                    st.stateConfirmed = true;
                    st.announcedWeapon = weapon;
                    if (pw && pw->stockMuzzle != 0 &&
                        st.stockRestoreAttempts <
                            kSuppressorMaxFailures) {
                        st.stockRestoreAtMs = nowMs + 1500;
                        st.wakeInMs = 1500;
                    }
                }
                return true;  // confirm unsilenced next service
            }
            // Refused / still present / unverifiable: count it for
            // this guard+part, back off, cap, then accept.
            if (st.loudFailPart != part) {
                st.loudFailPart = part;
                st.loudFailures = 0;
            }
            st.lastLoudFailMs = nowMs;
            ++st.loudFailures;
            log("[bodyguard-suppressors] guard %016llX suppressor "
                "%08X removal on weapon %08X refused/still present "
                "(%d/%d, status=%d)",
                (unsigned long long)guard.hi, part, weapon,
                st.loudFailures, kSuppressorMaxFailures, int(r.status));
            if (st.loudFailures >= kSuppressorMaxFailures) {
                st.loudAccepted = true;
                st.stateConfirmed = true;
                st.wakeInMs = kConfirmedRecheckMs;
                log("[bodyguard-suppressors] guard %016llX weapon %08X "
                    "suppressor %08X will not come off; accepting "
                    "silenced until next flip",
                    (unsigned long long)guard.hi, weapon, part);
            } else {
                st.wakeInMs = kSuppressorFailureGapMs
                              << std::min(st.loudFailures, 3);
            }
            return true;
        }
        if (anyUnknown) {  // presence unknown: not a failure
            st.wakeInMs = kPendingWakeMs;
            return true;
        }
        // Silenced but no known suppressor part is on it (e.g. a
        // fallback gun that spawned silenced): bounded, time-gated
        // failures, then accept it rather than churn.
        if (nowMs - st.lastLoudFailMs < kSuppressorFailureGapMs &&
            st.loudFailures > 0) {
            st.wakeInMs =
                kSuppressorFailureGapMs - (nowMs - st.lastLoudFailMs);
            return true;
        }
        st.lastLoudFailMs = nowMs;
        st.loudFailPart = 0;
        if (++st.loudFailures >= kSuppressorMaxFailures) {
            log("[bodyguard-suppressors] guard %016llX weapon %08X "
                "stays silenced, no known suppressor part; accepting",
                (unsigned long long)guard.hi, weapon);
            st.loudAccepted = true;
            st.stateConfirmed = true;
            st.wakeInMs = kConfirmedRecheckMs;
        } else {
            st.wakeInMs = kSuppressorFailureGapMs
                          << std::min(st.loudFailures, 3);
        }
        return true;
    }

    // Per-object state reset (N-B4): a replaced weapon object --
    // even with the same weapon hash -- invalidates fitted-part,
    // pending-fit/trial, loud-failure and compensator state recorded
    // against the old object.
    void noteWeaponObject(GuardState& st, Entity weaponObj) {
        if (!weaponObj) return;
        if (st.weaponObj && !(st.weaponObj == weaponObj)) {
            st.stateConfirmed = false;
            st.fitPendingPart = 0;
            st.fitPendingDeadlineMs = 0;
            st.fitAddPart = 0;
            st.fitAddAttempts = 0;
            st.fitWeaponObj = {};
            st.trialPendingMod = 0;
            st.trialPendingUnknown = 0;
            st.fittedPart = 0;
            // Per-object fit verdicts die with the object: a part
            // that never silenced the OLD object gets its bounded
            // 3-failure budget on the new one instead of staying
            // given-up for the rest of the guard's assignment.
            st.aftermathFailCount = 0;
            st.aftermathGaveUp = false;
            st.altFailCount = 0;
            st.altGaveUp = false;
            st.cachedFailCount = 0;
            st.cachedGaveUp = false;
            st.loudFailures = 0;
            st.loudFailPart = 0;
            st.loudAccepted = false;
            st.stockRemoveAttempts = 0;
            st.stockRestoreAttempts = 0;
            st.stockRestoreAtMs = 0;
            st.stockRestoreVerify = false;
            st.stockRestoreGaveUpLogged = false;
            st.announcedWeapon = 0;
        }
        st.weaponObj = weaponObj;
    }

    bool servicePrimary(Entity guard, GuardState& st,
                        bool assignedOnly = true) {
        const auto weaponOpt = weaponAtOpt(guard, 0);
        if (!weaponOpt) {  // unknown is not unarmed (H3/#10)
            st.wakeInMs = kPendingWakeMs;
            return true;
        }
        const uint32_t weapon = *weaponOpt;
        if (weapon == 0 || weapon == kWeaponUnarmed ||
            weapon == kWeaponSpecUnarmed)
            return true;
        if (assignedOnly && weapon != st.assignedWeapon)
            return true;  // enforceLoadout's job
        if (weapon != st.weapon) {
            // Weapon switch: reset every per-object field (review
            // #10) so the old gun's fitted part / restore schedule /
            // failure counts never describe the new gun.
            st.weapon = weapon;
            st.weaponObj = {};
            st.trialIndex = 0;
            st.catalogTrial = 0;
            st.stateConfirmed = false;
            st.fitPendingPart = 0;
            st.fitPendingDeadlineMs = 0;
            st.fitAddPart = 0;
            st.fitAddAttempts = 0;
            st.fitWeaponObj = {};
            st.trialPendingMod = 0;
            st.trialPendingUnknown = 0;
            st.fittedPart = 0;
            st.loudFailures = 0;
            st.loudFailPart = 0;
            st.loudAccepted = false;
            st.stockRemoveAttempts = 0;
            st.stockRestoreAttempts = 0;
            st.stockRestoreAtMs = 0;
            st.stockRestoreVerify = false;
            st.stockRestoreGaveUpLogged = false;
            st.stockMuzzleRemoved = false;
            st.cachedFailCount = 0;
            st.cachedGaveUp = false;
            // Known-part verdicts are per weapon, not per guard:
            // a different gun (e.g. a fallback pickup) must not
            // inherit the previous gun's exhausted Aftermath/alt
            // parts and skip straight to discovery.
            st.aftermathFailCount = 0;
            st.aftermathGaveUp = false;
            st.altFailCount = 0;
            st.altGaveUp = false;
            st.announcedWeapon = 0;
            st.loggedNoWeaponObjFor = 0;
        }
        if (!desiredSilenced) return serviceLoud(guard, st, weapon);
        const auto silenced = queryBool(nSilenced, guard);
        if (!silenced) {  // unknown is neither loud nor silenced
            st.wakeInMs = kPendingWakeMs;
            return true;
        }
        if (*silenced) {
            st.wakeInMs = kConfirmedRecheckMs;
            // Attribute a fitted part only when that exact part is
            // verified on the weapon object (review #10): a positive
            // silenced flag alone must not populate fittedPart or
            // the suppressor cache with a guessed hash. A pending
            // discovery trial confirmed here is cached (N-B3).
            const Entity weaponObj =
                call(nWeaponEntity, {guard.lo, guard.hi, 0}).entity();
            noteWeaponObject(st, weaponObj);
            st.stateConfirmed = true;
            if (!st.fittedPart && weaponObj) {
                uint32_t candidates[5]{};
                size_t nCand = 0;
                auto addCand = [&](uint32_t part) {
                    if (!part) return;
                    for (size_t i = 0; i < nCand; ++i)
                        if (candidates[i] == part) return;
                    candidates[nCand++] = part;
                };
                addCand(st.trialPendingMod);
                addCand(st.fitPendingPart);
                if (const LoadoutWeapon* pw = poolWeapon(weapon)) {
                    addCand(pw->aftermath);
                    addCand(pw->altSuppressor);
                }
                if (const auto it = suppressorFor.find(weapon);
                    it != suppressorFor.end())
                    addCand(it->second);
                for (size_t i = 0; i < nCand; ++i) {
                    const Result onR = call(
                        nModOnWeapon,
                        {weaponObj.lo, weaponObj.hi,
                         Word(candidates[i])});
                    if (onR.ok() && uint32_t(onR.first) != 0) {
                        st.fittedPart = candidates[i];
                        suppressorFor[weapon] = candidates[i];
                        if (st.trialPendingMod == candidates[i])
                            log("[bodyguard-suppressors] discovered "
                                "suppressor %08X for %08X "
                                "(delayed confirm, verified)",
                                candidates[i], weapon);
                        break;
                    }
                }
            }
            st.fitPendingPart = 0;
            st.fitPendingDeadlineMs = 0;
            st.fitAddPart = 0;
            st.fitAddAttempts = 0;
            if (st.trialPendingMod &&
                (st.fittedPart == st.trialPendingMod ||
                 nowMs >= st.trialPendingDeadlineMs)) {
                st.trialPendingMod = 0;
                st.trialPendingUnknown = 0;
            }
            // Verified suppression re-arms compensator restore.
            st.stockRestoreAttempts = 0;
            st.stockRestoreAtMs = 0;
            st.stockRestoreVerify = false;
            st.stockRestoreGaveUpLogged = false;
            if (st.announcedWeapon != weapon) {
                st.announcedWeapon = weapon;
                log("[bodyguard-suppressors] guard %016llX weapon %08X "
                    "silenced (%s%s)",
                    (unsigned long long)guard.hi, weapon, st.source,
                    assignedOnly ? "" : ", fallback");
            }
            return true;
        }
        st.stateConfirmed = false;
        const Entity weaponObj =
            call(nWeaponEntity, {guard.lo, guard.hi, 0}).entity();
        if (!weaponObj) {
            if (st.loggedNoWeaponObjFor != weapon) {
                st.loggedNoWeaponObjFor = weapon;
                log("[bodyguard-suppressors] guard %016llX weapon %08X has "
                    "no weapon object yet; fitting waits",
                    (unsigned long long)guard.hi, weapon);
            }
            return true;
        }
        noteWeaponObject(st, weaponObj);
        // Delayed discovery confirmation (N-B3): a trial part stays
        // fitted until its deadline. Still loud at the deadline
        // means it is not the suppressor: remove only that part,
        // then move on next service. No same-tick add/check/remove.
        if (st.trialPendingMod != 0) {
            if (st.trialPendingWeapon != weapon ||
                !(st.trialPendingObj == weaponObj)) {
                st.trialPendingMod = 0;  // object replaced; do not
                st.trialPendingUnknown = 0;  // edit the new object
            } else if (nowMs < st.trialPendingDeadlineMs) {
                st.wakeInMs = std::min<uint64_t>(
                    kPendingWakeMs,
                    st.trialPendingDeadlineMs - nowMs);
                return true;
            } else {
                const uint32_t mod = st.trialPendingMod;
                const Result onR = call(nModOnWeapon,
                                        {weaponObj.lo, weaponObj.hi,
                                         Word(mod)});
                if (!onR.ok()) {
                    // Unknown presence authorizes no edit; bounded.
                    if (++st.trialPendingUnknown >= 3) {
                        log("[bodyguard-suppressors] trial mod %08X "
                            "on %08X confirm unknown %d times; "
                            "abandoning trial without edit",
                            mod, weapon, st.trialPendingUnknown);
                        st.trialPendingMod = 0;
                        st.trialPendingUnknown = 0;
                    }
                    st.wakeInMs = kPendingWakeMs;
                    return true;
                }
                if (uint32_t(onR.first) != 0)
                    call(nRemoveComponent,
                         {weaponObj.lo, weaponObj.hi, Word(mod)});
                st.trialPendingMod = 0;
                st.trialPendingUnknown = 0;
                st.wakeInMs = kPendingWakeMs;
                return true;  // next candidate next service
            }
        }
        // Known suppressor first: exact part hash per pool gun (looked
        // up by weapon key, so the fallback path gets it too -- v0.5.0
        // gated this on assignedOnly). ES18: stock compensator comes
        // off first, Deever Tech part is the alternate. Only when both
        // known parts are exhausted do we fall back to discovery.
        if (const LoadoutWeapon* pw = poolWeapon(weapon)) {
            if (!st.aftermathGaveUp) {
                const FitResult r = tryFitSuppressor(
                    guard, st, weapon, weaponObj, pw->aftermath,
                    pw->stockMuzzle, "Aftermath", pw->name,
                    st.aftermathFailCount, st.aftermathGaveUp);
                if (r != FitResult::failedFinal) return true;
            }
            if (pw->altSuppressor != 0 && !st.altGaveUp) {
                const FitResult r = tryFitSuppressor(
                    guard, st, weapon, weaponObj, pw->altSuppressor,
                    pw->stockMuzzle, "Deever Tech", pw->name,
                    st.altFailCount, st.altGaveUp);
                if (r != FitResult::failedFinal) return true;
            }
        }
        // Cached discovered suppressor: same bounded, deadline-once
        // fit as known parts (M4) -- never an unbounded re-add or a
        // same-tick cache eviction on a lagging flag.
        if (const auto it = suppressorFor.find(weapon);
            it != suppressorFor.end() && !st.cachedGaveUp) {
            const uint32_t part = it->second;
            const LoadoutWeapon* pw = poolWeapon(weapon);
            if (!pw || (part != pw->aftermath &&
                        part != pw->altSuppressor)) {
                const FitResult r = tryFitSuppressor(
                    guard, st, weapon, weaponObj, part,
                    pw ? pw->stockMuzzle : 0, "cached",
                    pw ? pw->name : st.assignedName,
                    st.cachedFailCount, st.cachedGaveUp);
                if (r == FitResult::failedFinal) {
                    suppressorFor.erase(it);
                    st.cachedFailCount = 0;
                    st.cachedGaveUp = false;
                    log("[bodyguard-suppressors] cached suppressor "
                        "%08X on %08X exhausted; rediscovering",
                        part, weapon);
                }
                return true;
            }
        }
        auto startTrial = [&](uint32_t mod, const ModList* mods) {
            const bool added = addMod(weaponObj, mod, mods);
            st.trialPendingMod = mod;
            st.trialPendingWeapon = weapon;
            st.trialPendingObj = weaponObj;
            st.trialPendingDeadlineMs = nowMs + kTrialConfirmMs;
            st.trialPendingUnknown = 0;
            st.wakeInMs = kPendingWakeMs;
            log("[bodyguard-suppressors] trial mod %08X on %08X "
                "(add=%d); awaiting delayed confirm",
                mod, weapon, added ? 1 : 0);
        };
        const auto mods = weaponMods(weapon);
        if (!mods) {
            // Native enumeration failed: catalog + GUID accept-test.
            catalogScanChunk(guard, weapon);
            const auto& cand = acceptedMods[weapon];
            // M12: debit the probe budget before each presence
            // probe, including candidates skipped as already
            // fitted -- one generic trial probe per service.
            size_t probeBudget = kMaxTrialModsPerService;
            while (st.catalogTrial < cand.size()) {
                if (probeBudget == 0) return true;
                --probeBudget;
                const uint32_t mod = cand[st.catalogTrial];
                const Result onR = call(nModOnWeapon,
                                        {weaponObj.lo, weaponObj.hi,
                                         Word(mod)});
                if (!onR.ok()) return true;  // unknown: retry candidate
                ++st.catalogTrial;
                if (uint32_t(onR.first) != 0)
                    continue;  // already fitted, not silencing: not it
                startTrial(mod, nullptr);
                return true;
            }
            if (catalogDone.contains(weapon) &&
                st.catalogTrial >= cand.size()) {
                log("[bodyguard-suppressors] weapon %08X: no suppressor "
                    "via catalog (%zu accepted)",
                    weapon, cand.size());
                noSuppressorAt[weapon] = nowMs + kNoSuppressorRetryMs;
                st.catalogTrial = 0;
                return assignedOnly ? false : true;
            }
            return true;  // scan/trials continue next service
        }
        // Discovery: trial mods until one silences the weapon, with
        // delayed confirmation and debit-before-probe budgeting.
        size_t probeBudget = kMaxTrialModsPerService;
        while (st.trialIndex < mods->hashes.size()) {
            if (probeBudget == 0) return true;
            --probeBudget;
            const uint32_t mod = mods->hashes[st.trialIndex];
            const Result onR = call(nModOnWeapon,
                                    {weaponObj.lo, weaponObj.hi,
                                     Word(mod)});
            if (!onR.ok()) return true;  // unknown: retry candidate
            ++st.trialIndex;
            if (uint32_t(onR.first) != 0)
                continue;  // already fitted and not silencing: not it
            startTrial(mod, &*mods);
            return true;
        }
        if (st.trialIndex >= mods->hashes.size()) {
            log("[bodyguard-suppressors] weapon %08X: no suppressor among "
                "%zu mods",
                weapon, mods->hashes.size());
            noSuppressorAt[weapon] = nowMs + kNoSuppressorRetryMs;
            st.trialIndex = 0;
            return assignedOnly ? false : true;
        }
        return true;
    }

    // Desired holstered and this guard is fully settled (loadout +
    // suppressor state confirmed, fitting needs the gun in hand):
    // put his gun away by selecting the fists spec as current. The
    // assigned gun stays owned/carried (concealable, so it vanishes
    // like the player's holstered sidearm); drawing again is just
    // enforceLoadout's equip step. Never holster a guard who is
    // shooting, in melee, in a vehicle, or while the player is
    // wanted -- if a fight starts Kerosene's AI draws on its own and
    // we re-check instead of fighting it. Bounded attempts per flip
    // in case Kerosene keeps re-drawing him at idle.
    // Returns true when the holster state owns this service.
    bool serviceHolster(Entity guard, GuardState& st) {
        // Observe drawn transitions even when holstering is not
        // currently due (M11): a Companion kill order draws the
        // guard while the player is holstered, and the threat flag
        // may land a few scans later. The transition timestamp
        // starts the grace window below.
        const auto observedOpt = weaponAtOpt(guard, 0);
        if (observedOpt) {
            const bool drawn = !isUnarmedWeapon(*observedOpt);
            if (drawn && (!st.drawnSeen || !st.lastSeenDrawn))
                st.drawnTransitionMs = nowMs;
            st.drawnSeen = true;
            st.lastSeenDrawn = drawn;
        }
        if (!matchHolster || desiredDrawn || !st.loadoutConfirmed ||
            !st.stateConfirmed)
            return false;
        const auto currentOpt = observedOpt;
        if (!currentOpt) {  // unknown is not holstered
            st.nextServiceMs = nowMs + kPendingWakeMs;
            return true;
        }
        const uint32_t current = *currentOpt;
        if (isUnarmedWeapon(current)) {
            if (!st.drawStateConfirmed)
                log("[bodyguard-suppressors] guard %016llX holstered",
                    (unsigned long long)guard.hi);
            st.drawStateConfirmed = true;
            st.holsterAttempts = 0;
            st.holsterAccepted = false;
            // Recheck sooner than drawn guards: if Kerosene re-draws
            // him at idle we put it away again within ~5 s.
            st.nextServiceMs = nowMs + 5000;
            return true;
        }
        if (st.holsterAccepted) {
            st.drawStateConfirmed = true;
            st.nextServiceMs = nowMs + kConfirmedRecheckMs;
            return true;
        }
        // M11 grace: a guard who just drew (kill order, fight
        // starting) gets 2.5 s before holster matching may act,
        // then the threat/shooting/melee checks below re-run. A
        // guard drawn long before the player holstered has an old
        // transition and holsters without the delay.
        if (st.drawnTransitionMs != 0 &&
            nowMs - st.drawnTransitionMs < kHolsterGraceMs) {
            st.drawStateConfirmed = false;
            st.nextServiceMs =
                st.drawnTransitionMs + kHolsterGraceMs;
            return true;
        }
        const auto shooting = queryBool(nShooting, guard);
        const auto melee = queryBool(nMeleeCombat, guard);
        // A guard under a Companion Overhaul kill order is in
        // combat before he fires: never re-holster him then
        // (player holstered + guard drawn for the order was
        // being undone here). Threat response is the
        // target-less combat signal available to this mod.
        const auto threat = queryBool(nRespondingThreat, guard);
        const Result vehicleR =
            call(nInVehicle, {guard.lo, guard.hi, 0, 0, 0});
        const bool inVehicle =
            vehicleR.ok() && uint32_t(vehicleR.first) != 0;
        // Unknown combat state also blocks holstering (fail closed).
        if (playerWanted > 0 || !shooting || *shooting || !melee ||
            *melee || !threat || *threat || !vehicleR.ok() ||
            inVehicle) {
            st.drawStateConfirmed = true;  // settled for now; recheck
            st.nextServiceMs = nowMs + 2000;
            return true;
        }
        if (st.holsterAttempts >= 3) {
            st.holsterAccepted = true;
            st.drawStateConfirmed = true;
            log("[bodyguard-suppressors] guard %016llX holster won't "
                "take after %d attempts; accepting gun out",
                (unsigned long long)guard.hi, st.holsterAttempts);
            st.nextServiceMs = nowMs + kConfirmedRecheckMs;
            return true;
        }
        if (nowMs - st.lastHolsterMs < 1500) {
            st.nextServiceMs = st.lastHolsterMs + 1500;
            return true;
        }
        ++st.holsterAttempts;
        st.lastHolsterMs = nowMs;
        call(nSetCurrentWeapon,
             {guard.lo, guard.hi, Word(kWeaponSpecUnarmed), 1, 0, 0, 0, 4});
        log("[bodyguard-suppressors] guard %016llX holstering %s "
            "(attempt %d/3)",
            (unsigned long long)guard.hi, st.assignedName,
            st.holsterAttempts);
        st.nextServiceMs = nowMs + kPendingWakeMs;  // confirm it landed
        return true;
    }

    // Identity/membership revalidation immediately before any
    // equipment mutation (review #1). Discovery-time checks are not
    // enough: a cached entry can become the current player, the
    // partner, or a dismissed follower. Positive evidence required:
    // explicit not-a-player, explicit alive, and fresh recruited-
    // guard evidence (player's CPedGroup OR Kerosene's PLAYER
    // relationship+default marker). Ambiguous answers fail closed
    // (no mutation, retry); definitive loss drops the entry.
    enum class Identity { ok, lost, unknown };
    Identity revalidateGuard(Entity guard, GuardState& st) {
        if (!partnerKnown) return Identity::unknown;
        if (guard == currentPlayer || guard == partner)
            return Identity::lost;
        const auto isPlayer = queryBool(nIsPlayer, guard);
        if (!isPlayer) return Identity::unknown;
        if (*isPlayer) return Identity::lost;
        const auto exists = queryBool(nExists, guard);
        const auto dead = queryBool(nDead, guard);
        if (!exists || !dead) return Identity::unknown;
        if (!*exists || *dead) return Identity::lost;
        bool groupMatch = false, groupKnown = false;
        bool groupMismatch = false;
        if (playerGroupKnown && playerGroup) {
            const Result groupR = call(nGroupIndex, {guard.lo, guard.hi});
            if (groupR.ok(2)) {
                groupKnown = true;
                groupMatch = groupR.entity() == playerGroup;
                // Known mismatch = positively in a different group.
                // No group at all is not a mismatch: relationship
                // flags may still authorize (Kerosene route).
                groupMismatch = groupR.entity() && !groupMatch;
            }
        } else if (playerGroupKnown) {
            groupKnown = true;  // player has no group: no group match
        }
        bool relMatch = false, relKnown = false;
        const Result relR = call(nRelGroup, {guard.lo, guard.hi});
        const Result relDefR = call(nRelGroupDefault, {guard.lo, guard.hi});
        if (relR.ok() && relDefR.ok()) {
            relKnown = true;
            relMatch = uint32_t(relR.first) == kPlayerGroupHash &&
                       uint32_t(relDefR.first) == kPlayerGroupHash;
        }
        // M2: a known group mismatch overrides stale PLAYER
        // relationship flags (dismissed guard / story ally in
        // another group). This is not group-only authorization:
        // relationship flags still authorize when the group answer
        // is unknown or the player has no group, which is the
        // proven Kerosene nearby-discovery route.
        if (groupMismatch) return Identity::lost;
        if (groupMatch || relMatch) {
            st.lastSeenMs = nowMs;
            st.identityUnknown = 0;
            return Identity::ok;
        }
        if (groupKnown && relKnown) return Identity::lost;
        return Identity::unknown;
    }

    void serviceGuard(Entity guard, GuardState& st) {
        if (nowMs < st.nextServiceMs) return;
        const Identity identity = revalidateGuard(guard, st);
        if (identity == Identity::lost) {
            st.identityLost = true;
            log("[bodyguard-suppressors] guard %016llX no longer a "
                "current guard (player/partner/dismissed/dead); "
                "dropping without touching equipment",
                (unsigned long long)guard.hi);
            return;
        }
        if (identity == Identity::unknown) {
            ++st.identityUnknown;
            st.nextServiceMs = nowMs + 2000;  // fail closed, retry
            return;
        }
        electPilot();  // before any pilot gate (review #16)
        const bool waitingOnGrant =
            (st.fallback &&
             (nowMs < grantPausedUntilMs ||
              st.fallbackCycles > kMaxFallbackRotations)) ||
            (nowMs < grantPausedUntilMs && !st.loadoutConfirmed) ||
            (st.grantStage > 0 && !grantRouteProven &&
             guard != pilotGuard && !st.loadoutConfirmed);
        if (waitingOnGrant) {
            // Grants refused/paused/pilot-gated: at least match the
            // desired suppressed/loud state on what he holds instead
            // of burning grant natives. Fallback re-arm is verified
            // here too (bounded collection retries).
            serviceFallbackArm(guard, st);
            st.wakeInMs = kPendingWakeMs;
            servicePrimary(guard, st, /*assignedOnly=*/false);
            st.drawStateConfirmed = true;  // fallback: no holster match
            st.nextServiceMs = nowMs + (st.stateConfirmed
                                            ? kFallbackRecheckMs
                                            : std::max(kScanMs,
                                                       st.wakeInMs));
            return;
        }
        if (serviceHolster(guard, st)) return;
        // Flip fast path: loadout already confirmed and he still holds
        // his assigned gun -- skip loadout enforcement entirely and go
        // straight to the suppressor fit/remove (hitch: fewer natives
        // in the tick that rebuilds the weapon object).
        const bool flipFastPath = st.loadoutConfirmed &&
                                  !st.stateConfirmed &&
                                  weaponAt(guard, 0) == st.assignedWeapon;
        if (!flipFastPath && !enforceLoadout(guard, st)) {
            // Wake when the pending stage should have settled
            // (grant landing / equip / removal), not a flat 4 s.
            st.nextServiceMs = nowMs + st.wakeInMs;
            return;
        }
        st.wakeInMs = kPendingWakeMs;
        if (!servicePrimary(guard, st)) {
            rotateAssignment(guard, st, "no suppressor mod");
            st.nextServiceMs = nowMs + kScanMs;
            return;
        }
        // In desired state: slow recheck (pickup enforcement still
        // lands within ~10 s; a player flip wakes everyone at once).
        // Otherwise wake per the stage's own backoff (refused
        // removals space out instead of repeating at 400 ms). A
        // just-fitted guard whose player is holstered also wakes
        // promptly, to put his gun away instead of standing drawn
        // for a full recheck cycle.
        const uint32_t curWeapon = weaponAt(guard, 0);  // once, not 3x
        const bool holsterDue = matchHolster && !desiredDrawn &&
                                st.stateConfirmed &&
                                !isUnarmedWeapon(curWeapon);
        if (desiredDrawn && curWeapon == st.assignedWeapon)
            st.drawStateConfirmed = true;
        st.nextServiceMs =
            nowMs + (holsterDue ? kPendingWakeMs
                     : st.stateConfirmed
                         ? std::clamp<uint64_t>(st.wakeInMs,
                                                kPendingWakeMs,
                                                kConfirmedRecheckMs)
                         : std::clamp<uint64_t>(st.wakeInMs,
                                                kPendingWakeMs, 10000));
    }

    void scan() {
        const auto scanT0 = std::chrono::steady_clock::now();
        auto elapsedMs = [&] {
            return std::chrono::duration<double, std::milli>(
                       std::chrono::steady_clock::now() - scanT0)
                .count();
        };
        phaseDiscoveryMs = phasePruneMs = phaseServiceMs = 0;
        const Result playerR = call(nPlayerPed);
        if (!playerR.ok(2)) return;
        const Entity player = playerR.entity();
        if (!alive(player)) return;
        if (lastPlayer && player != lastPlayer) {
            // Protagonist change: every cached guard entry is stale
            // (review #1). Drop the squad; discovery re-adds whoever
            // is actually recruited to the new protagonist.
            log("[bodyguard-suppressors] protagonist changed; "
                "dropping %zu cached guards", guards.size());
            guards.clear();
            nonGuardUntil.clear();
            pilotGuard = {};
            pendingDesired.reset();
            pendingDrawn.reset();
        }
        lastPlayer = player;
        currentPlayer = player;
        const Result partnerR = call(nPartnerPed);
        partnerKnown = partnerR.ok(2);
        partner = partnerKnown ? partnerR.entity() : Entity{};
        const Result wantedR = call(nWanted, {player.lo, player.hi});
        playerWanted = wantedR.ok() ? int32_t(wantedR.first) : 1;
        const Result groupR = call(nGroupIndex, {player.lo, player.hi});
        playerGroupKnown = groupR.ok(2);
        playerGroup = playerGroupKnown ? groupR.entity() : Entity{};
        updateDesiredFromPlayer(player);
        if (nowMs >= nextDiscoveryMs) {
            const double t = elapsedMs();
            nextDiscoveryMs = nowMs + kDiscoveryMs;
            if (const auto pos =
                    call(nCoords, {player.lo, player.hi, 1}).vec())
                discoverGuards(player, *pos);
            phaseDiscoveryMs = elapsedMs() - t;
        }
        // Prune at most every 10 s, with alive() checks capped and
        // rotated across runs (review #11); stale lastSeen, player
        // and partner exclusions are the cheap signals. lastSeen is
        // refreshed only by group enumeration or a passed service
        // revalidation, never by mere nearby presence.
        if (nowMs >= nextPruneMs) {
            const double t = elapsedMs();
            nextPruneMs = nowMs + 10000;
            size_t aliveChecks = 0;
            bool deferred = false;
            const size_t total = guards.size();
            auto it = guards.begin();
            if (total) std::advance(it, pruneCursor % total);
            for (size_t n = 0; n < total && !guards.empty(); ++n) {
                if (it == guards.end()) it = guards.begin();
                const bool cheapDrop =
                    nowMs - it->second.lastSeenMs > 30000 ||
                    it->first == partner || it->first == player ||
                    it->second.identityLost;
                bool drop = cheapDrop;
                if (!drop) {
                    if (aliveChecks < kPruneAlivePerRun) {
                        ++aliveChecks;
                        drop = !alive(it->first);
                    } else {
                        deferred = true;  // checked next prune run
                    }
                }
                if (drop) {
                    if (it->first == partner || it->first == player)
                        log("[bodyguard-suppressors] guard %016llX "
                            "dropped in prune: now player/partner",
                            (unsigned long long)it->first.hi);
                    if (it->first == pilotGuard) pilotGuard = {};
                    it = guards.erase(it);
                } else {
                    ++it;
                }
            }
            pruneCursor += kPruneAlivePerRun;
            if (deferred) nextPruneMs = nowMs + 1000;
            for (auto nit = nonGuardUntil.begin();
                 nit != nonGuardUntil.end();)
                nit = nowMs >= nit->second ? nonGuardUntil.erase(nit)
                                           : std::next(nit);
            phasePruneMs = elapsedMs() - t;
        }
        if (guards.empty()) return;
        // Shared frame budget (review #11): discovery/pruning are
        // inside the budget now; if they already spent it, service
        // waits for the next scan instead of stacking onto the tick.
        if (elapsedMs() > kScanBudgetMs) return;
        const double serviceT = elapsedMs();
        electPilot();
        // Service at most kServicePerScan guards, round-robin with a
        // carried iterator (no repeated std::advance from begin --
        // that made scans quadratic when few guards were due).
        // During a suppression flip cap at 1 per scan and scan
        // faster: one weapon-object rebuild per tick.
        const size_t cap = flipPending() ? 1 : kServicePerScan;
        size_t serviced = 0;
        const size_t total = guards.size();
        auto it = guards.begin();
        std::advance(it, serviceCursor % total);
        size_t visited = 0;
        while (visited < total && serviced < cap && !guards.empty()) {
            if (it == guards.end()) it = guards.begin();
            ++visited;
            if (nowMs < it->second.nextServiceMs) {
                ++it;
                continue;
            }
            const Entity guard = it->first;
            ++serviced;  // debit before the work (M12)
            serviceGuard(guard, it->second);
            if (it->second.identityLost) {
                if (guard == pilotGuard) pilotGuard = {};
                it = guards.erase(it);
            } else {
                ++it;
            }
            if (elapsedMs() > kScanBudgetMs && serviced >= 1) break;
        }
        serviceCursor = total ? (serviceCursor + visited) % total : 0;
        phaseServiceMs = elapsedMs() - serviceT;
    }

    // Any guard still being armed / not in the desired state? Drives
    // the scan rate:
    // fast while a squad is settling, idle otherwise. A fallback
    // guard whose current gun is already silenced counts as settled.
    bool flipPending() const {
        for (const auto& [guard, st] : guards) {
            (void)guard;
            if (st.loadoutConfirmed && !st.stateConfirmed) return true;
            if (st.loadoutConfirmed && !st.drawStateConfirmed)
                return true;
        }
        return false;
    }
    bool workPending() const {
        for (const auto& [guard, st] : guards) {
            (void)guard;
            if (!st.stateConfirmed) return true;
            if (!st.drawStateConfirmed) return true;
            if (!st.loadoutConfirmed && !st.fallback) return true;
        }
        return false;
    }

    void run(double dtSeconds) {
        if (fault) return;
        // A NaN/negative dt cast to uint64_t is UB and a huge dt
        // after a suspend would expire every timer at once: ignore
        // non-finite/negative deltas, clamp one tick to 60 s.
        if (!std::isfinite(dtSeconds) || dtSeconds < 0) dtSeconds = 0;
        nowMs += uint64_t(std::min(dtSeconds, 60.0) * 1000.0);
        if (nowMs < nextScanMs) return;
        bool menu = false;
        if (host->is_menu_open) {
            int32_t m = 0;
            if (host->is_menu_open(host->ctx, &m) == VISE_OK) menu = m != 0;
        }
        if (!menu) {
            const auto t0 = std::chrono::steady_clock::now();
            scan();
            const double ms = std::chrono::duration<double, std::milli>(
                                  std::chrono::steady_clock::now() - t0)
                                  .count();
            if (ms > 3.0 && nowMs - lastPerfLogMs >= 10000) {
                lastPerfLogMs = nowMs;
                log("[bodyguard-suppressors] perf scan %.2fms "
                    "(discovery %.2f prune %.2f service %.2f) "
                    "guards=%zu",
                    ms, phaseDiscoveryMs, phasePruneMs,
                    phaseServiceMs, guards.size());
            }
        }
        // Follow/holster matching polls at the active rate even when
        // settled, so a player weapon swap or holster is noticed
        // within ~250 ms (+ debounce).
        nextScanMs = nowMs + (flipPending() ? kTransitionScanMs
                              : workPending() || mode == Mode::follow ||
                                        matchHolster
                                  ? kActiveScanMs
                                  : kScanMs);
    }
};

std::unique_ptr<Plugin> plugin;

void VISE_CALL onTick(void* user, double dt) {
    auto& p = *static_cast<Plugin*>(user);
    try {
        p.run(dt);
    } catch (...) {
        if (!p.fault) {
            p.fault = true;
            p.log("%s", "[bodyguard-suppressors] FAULT: unexpected "
                        "exception in tick; plugin disabled for "
                        "session");
        }
    }
}
}  // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    if (!vise_host_compatible(host) || !host->log || !host->register_tick ||
        !host->unregister_tick || !host->invoke_native || !host->is_menu_open)
        return VISE_ERR_ABI_MISMATCH;
    if (!info) return VISE_ERR_INVALID_ARG;
    if (plugin) return VISE_ERR_ALREADY_REGISTERED;
    *info = {sizeof(*info), VISE_ABI_MAJOR, VISE_ABI_MINOR,
             {"bodyguard-suppressors", 21}, {"0.9.4", 5}, {"Christopher", 11}};
    try {
        auto p = std::make_unique<Plugin>(host);
        const auto s = host->register_tick(host->ctx, onTick, p.get(), &p->tick);
        if (s != VISE_OK) return s;
        plugin = std::move(p);
        plugin->log("%s", "[bodyguard-suppressors] v0.9.4 ready: concealable "
                          "machine-pistol/SMG loadouts, suppression + "
                          "holster follow player");
        return VISE_OK;
    } catch (...) {
        return VISE_ERR_INTERNAL;
    }
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    if (!plugin) return;
    if (host && host->unregister_tick)
        host->unregister_tick(host->ctx, plugin->tick);
    plugin.reset();
}
#if defined(_WIN32)
BOOL APIENTRY DllMain(HMODULE i, DWORD r, LPVOID) {
    if (r == DLL_PROCESS_ATTACH) module = i;
    return TRUE;
}
#endif
