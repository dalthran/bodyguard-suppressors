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
// Loadout policy (v0.8.1): every guard gets exactly one concealable
// automatic: a machine pistol or one of the three sidearm SMGs. Guards
// are assigned round-robin from this pool so a squad carries a mix
// rather than five copies of the same gun. Suppression follows the
// player by default: draw a suppressed gun and the squad's guns get
// Aftermath suppressors; draw a loud gun and the suppressors come off
// (the ES18's stock compensator goes back on). Holstering / going
// unarmed is sticky -- it does not flip the squad; the last gun state
// stands until another gun is drawn. Changes are debounced (default
// 500 ms) so weapon-wheel flicking does not churn the squad. An
// optional bodyguard-suppressors.ini beside the ASI can pin the mode
// (follow / always_suppressed / always_loud), pick the gun pool
// (subset/order/duplicates of the five below), and set the debounce:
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
//      proven: tx; strip longarm/class-1 (3/1) then tx; strip all
//      classes then tx; legacy fit=2 as a last resort. Carry caps
//      still apply to tx validate, hence the strip staging.
//      If every route is refused the guard is
//      re-armed with the Stealth cheat collection (the proven Kerosene
//      route, _GIVE_WEAPON_COLLECTION_TO_PED) so nobody is left
//      unarmed, his current gun is suppressed as a fallback, and
//      grants pause with backoff instead of rotating forever. Once the
//      assigned gun is owned, other carry classes are removed, the
//      gun is made current and its ammo refilled.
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
constexpr size_t kNearbyChecksPerScan = 24;  // candidate native checks cap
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
    nSetCurrentWeapon = 0xAB6883F352096D4Dull, // WEAPON::SET_CURRENT_PED_WEAPON (Ped,u32,b,i32,b,b,i32)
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
        if (std::abs(v.x) > 32768 || std::abs(v.y) > 32768 ||
            std::abs(v.z) > 2700 || (v.x == 0 && v.y == 0 && v.z == 0))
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

// Stage codes for logging: 0 ok(enqueued), 1 fault, 2 no cped,
// 3 no inventory, 4 tx refused (sentinel unchanged).
struct TxResult { int stage; uint32_t tx; };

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

// POD-only so MSVC __try compiles under /EHsc (no destructors in scope).
TxResult submitWeaponAcquire(uintptr_t base, Entity ped, uint32_t weaponKey,
                             uint32_t ammo) {
    TxResult out{1, 0};
#if defined(_MSC_VER)
    __try {
        using ResolveFn = void* (*)(const Entity*);
        using InventoryFn = void* (*)(uint32_t);
        using SubmitFn = void (*)(void*, uint32_t*, WeaponAcquireRequest*,
                                  void*);
        alignas(16) Entity pedCopy = ped;
        alignas(16) uint64_t emptyCallback[13]{};
        uint32_t invalidTx = 0;
        if (!copyGuarded(&invalidTx, base + kRvaWeaponInvalidTx, 4))
            return out;
        uint32_t tx = invalidTx;
        void* cped = reinterpret_cast<ResolveFn>(base + kRvaPedResolve)(
            &pedCopy);
        if (!cped) { out.stage = 2; return out; }
        uint32_t entityId = 0;
        if (!copyGuarded(&entityId,
                         reinterpret_cast<uintptr_t>(cped) + 0x9C, 4)) {
            out.stage = 2;
            return out;
        }
        void* inv =
            reinterpret_cast<InventoryFn>(base + kRvaInventoryById)(entityId);
        if (!inv) { out.stage = 3; return out; }
        WeaponAcquireRequest req{};
        req.slot_override = 0x100000001ull;
        req.weapon_key = weaponKey;
        req.reason = 0xE5191663u;
        req.ammo_quantity = ammo;
        req.slot_key = 0xA1212100u;
        reinterpret_cast<SubmitFn>(base + kRvaWeaponTxSubmit)(
            static_cast<char*>(inv) + 0x190, &tx, &req, emptyCallback);
        out.tx = tx;
        out.stage = tx != invalidTx ? 0 : 4;
        return out;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out.stage = 1;
        return out;
    }
#else
    (void)base; (void)ped; (void)weaponKey; (void)ammo;
    return out;  // host syntax-check build: route unavailable
#endif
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
    if (count == 0 || count > 512 || (stride != 4 && stride != 8))
        return out;
    (void)capacity;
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
    int loudFailures = 0;         // bounded loud-removal failures
    uint64_t lastLoudFailMs = 0;
    int stockRestoreAttempts = 0;  // bounded ES18 compensator refits
    uint64_t stockRestoreAtMs = 0;  // deferred compensator refit (hitch)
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
    bool stageStripped = false;  // this stage's strip already applied
    bool fallback = false;       // grants refused: suppress current gun
    uint64_t nextGiveMs = 0;
    bool grantPending = false;   // accepted grant not yet seen owned
    uint64_t wakeInMs = kPendingWakeMs;  // enforceLoadout's next wake-up
    uint64_t nextServiceMs = 0;  // per-guard service throttle
    uint32_t weapon = 0;            // current weapon being worked on
    size_t trialIndex = 0;          // discovery cursor into mod list
    uint32_t announcedWeapon = 0;   // last weapon logged as silenced
    uint32_t fitPendingPart = 0;    // suppressor part awaiting confirm
    uint64_t fitPendingSinceMs = 0; // when that part was fitted / last counted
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
    std::set<uint32_t> aftermathFailed;  // weapon types Aftermath won't fit
    std::map<uint32_t, int> aftermathFailures;  // per-weapon failure count
    std::set<uint32_t> altFailed;        // weapon types alt part won't fit
    std::map<uint32_t, int> altFailures;
    uint64_t lastCatalogChunkMs = 0;
    std::map<uint32_t, uint64_t> catalogRetryAt;  // transient catalog fails
    uintptr_t catalogPtr = 0, catalogHeap = 0, catalogOffsets = 0;
    uint32_t catalogCount = 0;  // cached catalog header (hitch: no re-probe)
    uint64_t nextBaseResolveMs = 0;
    uint64_t lastPerfLogMs = 0;
    std::set<uint32_t> modsFailed;  // weapon types w/ no native mod list
    std::map<uint32_t, ModList> modsCache;        // weapon -> mod list
    std::map<uint32_t, bool> candidateOk;         // pool weapon -> usable
    size_t nextPoolStart = 0;                     // round-robin cursor
    Entity partner{};                             // story partner, excluded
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
    bool alive(Entity e) const {
        return e && call(nExists, {e.lo, e.hi}).yes() &&
               !call(nDead, {e.lo, e.hi}).yes();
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
            // Strip comments and section headers.
            for (char mark : {';', '#'})
                if (const size_t at = line.find(mark);
                    at != std::string::npos)
                    line.erase(at);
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
                    size_t idx = kLoadoutPoolSize;
                    if (t == "es18" || t == "girardies18") idx = 0;
                    else if (t == "k17" || t == "klosek17" ||
                             t == "klosek17mcd") idx = 1;
                    else if (t == "dsg" || t == "deevertechdsg") idx = 2;
                    else if (t == "w10" || t == "worthamw10") idx = 3;
                    else if (t == "type9" || t == "zhangwutype9") idx = 4;
                    if (idx < kLoadoutPoolSize && guns.size() < 32) guns.push_back(idx);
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
            "debounce=%llums",
            mode == Mode::follow ? "follow"
            : mode == Mode::alwaysSuppressed ? "always_suppressed"
                                             : "always_loud",
            names, (unsigned long long)debounceMs);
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
            st.loudFailures = 0;
            st.stockRestoreAttempts = 0;
            st.stockRestoreAtMs = 0;
            st.nextServiceMs = std::min(
                st.nextServiceMs, nowMs + flipIndex++ * kFlipStaggerMs);
        }
    }
    void updateDesiredFromPlayer(Entity player) {
        if (mode != Mode::follow) return;
        const uint32_t weapon = weaponAt(player, 0);
        if (weapon == 0 || weapon == kWeaponUnarmed ||
            weapon == kWeaponSpecUnarmed) {
            pendingDesired.reset();  // holstered: sticky, keep last state
            return;
        }
        const bool silenced = call(nSilenced, {player.lo, player.hi}).yes();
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
    // natives here -- v0.2.0 paid alive+isPlayer for every member on
    // every 500 ms scan.
    bool noteGuard(Entity e, const char* source, Entity player) {
        if (!e || e == player || e == partner) return false;
        if (const auto it = guards.find(e); it != guards.end()) {
            it->second.lastSeenMs = nowMs;
            it->second.source = source;
            return true;
        }
        if (!alive(e) || call(nIsPlayer, {e.lo, e.hi}).yes()) return false;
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
        size_t groupFound = 0;
        Entity playerGroup{};
        // (a) player's ped group
        const Entity group = call(nGroupIndex, {player.lo, player.hi}).entity();
        playerGroup = group;
        if (group && call(nGroupExists, {group.lo, group.hi}).yes()) {
            const Entity leader =
                call(nGroupLeader, {group.lo, group.hi}).entity();
            int32_t hasLeader = 0, count = 0;
            call(nGroupSize, {group.lo, group.hi,
                              Word(reinterpret_cast<uintptr_t>(&hasLeader)),
                              Word(reinterpret_cast<uintptr_t>(&count))});
            if (count > 0 && count <= 32 && (!leader || leader == player)) {
                for (int32_t i = 0; i < count; ++i) {
                    const Entity member =
                        call(nGroupMember,
                             {group.lo, group.hi, Word(uint32_t(i))})
                            .entity();
                    if (noteGuard(member, "group", player)) ++groupFound;
                }
            }
        }
        // (b) nearby PLAYER-group peds (Kerosene makeOurs marker).
        // Expensive (array walk + per-ped natives), and in game the
        // group path finds Kerosene guards -- so only run it when the
        // group path found nobody, at most every kNearbyMs.
        if (!kNearbyFallback || groupFound > 0 || nowMs < nextNearbyMs)
            return;
        nextNearbyMs = nowMs + kNearbyMs;
        size_t checks = 0;
        alignas(16) Word buf[8]{};
        const auto r = call(nNearbyPeds, {player.lo, player.hi,
                                          Word(reinterpret_cast<uintptr_t>(buf)),
                                          Word(uint32_t(-1))});
        if (r.status != VISE_OK) return;
        const uintptr_t arr = static_cast<uintptr_t>(buf[0]);
        Word header[6]{};
        if (!copyGuarded(header, arr, sizeof header)) return;
        const Word count = header[2];  // entity array: header[2]=count
        if (count > 512) return;
        for (Word i = 0; i < count; ++i) {
            Word pair[2]{};
            if (!copyGuarded(pair, arr + 0x28 + uintptr_t(i) * 16, sizeof pair))
                break;
            const Entity e{pair[0], pair[1]};
            if (!e || e == player || e == partner) continue;
            if (guards.contains(e)) {
                guards[e].lastSeenMs = nowMs;
                continue;
            }
            if (const auto it = nonGuardUntil.find(e);
                it != nonGuardUntil.end() && nowMs < it->second)
                continue;  // recently rejected: no natives spent
            if (++checks > kNearbyChecksPerScan) break;  // spread the cost
            bool noted = false;
            // Strongest marker: same CPedGroup as the player.
            if (playerGroup &&
                call(nGroupIndex, {e.lo, e.hi}).entity() == playerGroup) {
                const auto pos = call(nCoords, {e.lo, e.hi, 1}).vec();
                if (pos) {
                    const float dx = pos->x - playerPos.x,
                                dy = pos->y - playerPos.y,
                                dz = pos->z - playerPos.z;
                    if (dx * dx + dy * dy + dz * dz <=
                        kNearbyRangeM * kNearbyRangeM)
                        noted = noteGuard(e, "group-eq", player);
                }
                if (!noted) nonGuardUntil[e] = nowMs + kNonGuardCacheMs;
                continue;
            }
            if (uint32_t(call(nRelGroup, {e.lo, e.hi}).first) !=
                    kPlayerGroupHash ||
                uint32_t(call(nRelGroupDefault, {e.lo, e.hi}).first) !=
                    kPlayerGroupHash) {
                nonGuardUntil[e] = nowMs + kNonGuardCacheMs;
                continue;
            }
            const auto pos = call(nCoords, {e.lo, e.hi, 1}).vec();
            if (!pos) continue;
            const float dx = pos->x - playerPos.x, dy = pos->y - playerPos.y,
                        dz = pos->z - playerPos.z;
            if (dx * dx + dy * dy + dz * dz > kNearbyRangeM * kNearbyRangeM)
                continue;
            if (!noteGuard(e, "nearby", player))
                nonGuardUntil[e] = nowMs + kNonGuardCacheMs;
        }
    }

    // ---- suppressor fitting ----------------------------------------------
    // Add one component via a 1-element scrArray. With a game-written
    // mod-list header, clone it so unknown fields keep game values;
    // without one (known-part / catalog routes, where the native mod
    // list failed), a zeroed header with count/capacity/stride is what
    // v0.5.0/v0.6.0 proved in game.
    bool addMod(Entity weaponObj, uint32_t modHash,
                const ModList* mods = nullptr) {
        alignas(16) uint8_t storage[0x28 + 4]{};
        if (mods) std::memcpy(storage, mods->header, 0x28);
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
        if (modsFailed.contains(weapon)) return {};  // don't re-ask (FPS)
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
            modsFailed.insert(weapon);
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
        const bool valid = call(nWeaponValid, {Word(w.key)}).yes();
        const bool concealable =
            valid && call(nWeaponConcealable, {Word(w.key)}).yes();
        const bool smgOk =
            !w.smg || call(nWeaponSmg, {Word(w.key)}).yes();
        const bool ok = valid && concealable && smgOk;
        candidateOk[w.key] = ok;
        log("[bodyguard-suppressors] pool %s %08X valid=%d concealable=%d "
            "smg=%d usable=%d",
            w.name, w.key, valid ? 1 : 0, concealable ? 1 : 0,
            w.smg ? (smgOk ? 1 : 0) : -1, ok ? 1 : 0);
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
                st.assignedName = w.name;
                st.loadoutConfirmed = false;
                st.ammoRefilled = false;
                st.giveAttempts = 0;
                st.grantStage = 0;
                st.stageStripped = false;
                st.nextGiveMs = 0;
                st.grantPending = false;
                st.weapon = 0;
                st.trialIndex = 0;
                st.catalogTrial = 0;
                st.stateConfirmed = false;
                st.nextExtraCheckMs = 0;
                st.loggedNoWeaponObjFor = 0;
                st.loggedEquipFor = 0;
                st.announcedWeapon = 0;
                st.fitPendingPart = 0;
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
        st.nextGiveMs = nowMs + kGiveRetryMs;
    }
    uint32_t weaponAt(Entity guard, int32_t attach) {
        uint32_t weapon = 0;
        if (!call(nCurrentWeapon,
                  {guard.lo, guard.hi,
                   Word(reinterpret_cast<uintptr_t>(&weapon)),
                   Word(uint32_t(attach)), 0})
                 .yes())
            return 0;
        return weapon;
    }
    bool ownsWeapon(Entity guard, uint32_t weapon) {
        return call(nHasWeapon, {guard.lo, guard.hi, Word(weapon), 0, 0})
                   .yes() ||
               call(nCarryingWeapon, {guard.lo, guard.hi, Word(weapon)})
                   .yes();
    }
    // Any attached weapon that is not the assigned gun (hand + holsters).
    struct ExtraWeapon { uint32_t weapon = 0; int32_t attach = -1; };
    ExtraWeapon extraWeapon(Entity guard, uint32_t assigned) {
        for (int32_t attach : {0, 1, 2, 3, 9, 10}) {
            const uint32_t weapon = weaponAt(guard, attach);
            if (weapon != 0 && weapon != kWeaponUnarmed &&
                weapon != kWeaponSpecUnarmed && weapon != assigned)
                return {weapon, attach};
        }
        return {};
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
        if (!call(nGuidAtAttach,
                  {guard.lo, guard.hi,
                   Word(reinterpret_cast<uintptr_t>(guid)),
                   Word(uint32_t(extra.attach)), 0})
                 .yes())
            return false;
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
    // may go past stage 0 until some grant actually lands:
    //   0: inventory tx (no strip)
    //   1: strip longarm/class-1 (3/1), tx
    //   2: strip all classes (1/2/3), tx
    //   3: legacy fit=2 swap-remove
    //   4: every route refused -> re-arm Stealth collection (proven
    //      NPC route), suppress current gun as fallback, pause grants
    //      globally with backoff, retry the ladder later on the next
    //      pool gun. No endless rotation, no per-attempt log spam.
    bool giveAssigned(Entity guard, GuardState& st) {
        if (st.fallback || nowMs < st.nextGiveMs ||
            nowMs < globalNextGiveMs || nowMs < grantPausedUntilMs)
            return false;
        if (st.grantStage > 0 && !grantRouteProven && guard != pilotGuard)
            return false;  // pilot only past stage 0 until proven
        if (!pilotGuard) pilotGuard = guard;
        const uint64_t giveGapMs =
            st.grantStage < 3 && !txDisabled ? kTxGiveGapMs
                                             : kGiveGlobalGapMs;
        globalNextGiveMs = nowMs + giveGapMs;
        // Exponential-ish per-guard backoff, capped.
        const uint64_t backoff = std::min(
            kGiveBackoffCapMs,
            kGiveRetryMs << std::min(st.grantStage, 4));
        st.nextGiveMs = nowMs + backoff;
        ++st.giveAttempts;

        bool accepted = false;
        const char* route = "?";
        int txStage = -1;
        auto giveTx = [&](const char* name) {
            route = name;
            const uintptr_t base = txDisabled ? 0 : resolveBase();
            if (!base) { txStage = 5; return; }  // route unavailable
            const TxResult tr = submitWeaponAcquire(
                base, guard, st.assignedWeapon, st.assignedAmmo);
            txStage = tr.stage;
            accepted = tr.stage == 0;
            if (tr.stage == 1) {  // SEH fault: never retry tx this session
                txDisabled = true;
                log("%s", "[bodyguard-suppressors] inventory-tx FAULT; route "
                    "disabled for session");
            }
        };
        auto giveItem = [&](Word fit, const char* name) {
            route = name;
            const Result r = call(nGiveItem, {guard.lo, guard.hi,
                                              Word(st.assignedWeapon), 1,
                                              fit});
            accepted = r.ok() && uint32_t(r.first) != 0;
            return r;
        };
        Result r{};
        // v0.4.0 ladder: inventory transaction first (the give-item
        // task route was refused at every stage in v0.3.0), strip
        // staging kept because carry caps still apply to tx validate.
        switch (st.grantStage) {
            case 0: giveTx("tx"); break;
            case 1:
                if (!st.stageStripped) {
                    removeCarryClasses(guard, {1, 3});
                    st.stageStripped = true;
                    log("[bodyguard-suppressors] guard %016llX stripped "
                        "longarm/class-1 for %s grant",
                        (unsigned long long)guard.hi, st.assignedName);
                }
                giveTx("strip13+tx");
                break;
            case 2:
                if (!st.stageStripped) {
                    removeCarryClasses(guard, {1, 2, 3});
                    st.stageStripped = true;
                    log("[bodyguard-suppressors] guard %016llX stripped "
                        "all carry classes for %s grant",
                        (unsigned long long)guard.hi, st.assignedName);
                }
                giveTx("strip-all+tx");
                break;
            case 3: r = giveItem(2, "fit2-swap-remove"); break;
            default: break;
        }
        // Log first attempt per stage only (v0.4.0 logged every
        // accepted re-grant in the extra-sidearm loop: log/FPS flood).
        if (st.giveAttempts == 1)
            log("[bodyguard-suppressors] guard %016llX give %s stage %d "
                "%s accepted=%d status=%d txStage=%d",
                (unsigned long long)guard.hi, st.assignedName,
                st.grantStage, route, accepted ? 1 : 0, int(r.status),
                txStage);
        st.grantPending = accepted;
        if (accepted) {
            grantRouteProven = true;
            // Ownership is polled on the pending wake-up (~400 ms);
            // this only gates a duplicate grant if it hasn't landed.
            st.nextGiveMs = nowMs + 2000;
            if (st.giveAttempts >= kGiveAttemptsPerStage &&
                st.grantStage < 4) {
                // Accepted twice, still not owned (enforceLoadout
                // checked before this attempt): route is a dead end.
                log("[bodyguard-suppressors] guard %016llX %s accepted "
                    "but never landed; next stage",
                    (unsigned long long)guard.hi, route);
                st.giveAttempts = 0;
                st.stageStripped = false;
                ++st.grantStage;
            }
            return true;
        }
        if (st.giveAttempts < kGiveAttemptsPerStage) return false;
        // Stage exhausted: advance (or fall back).
        st.giveAttempts = 0;
        st.stageStripped = false;
        if (st.grantStage < 4) {
            ++st.grantStage;
            st.nextGiveMs = nowMs + giveGapMs;
            return false;
        }
        // All routes refused. Re-arm via the proven collection route
        // so the guard is never left unarmed, suppress whatever he
        // ends up holding, and pause grants globally -- retrying the
        // same refused native every few seconds was the FPS/log flood.
        call(nGiveCollection, {guard.lo, guard.hi, Word(kStealthCollection),
                               Word(kLoadoutReason)});
        st.fallback = true;
        st.weapon = 0;
        st.trialIndex = 0;
        st.announcedWeapon = 0;
        grantPausedUntilMs = nowMs + kGrantPauseMs;
        st.nextGiveMs = grantPausedUntilMs;
        log("[bodyguard-suppressors] guard %016llX all grant routes "
            "refused for %s; re-armed Stealth collection, suppressing "
            "current gun, grants paused %llus",
            (unsigned long long)guard.hi, st.assignedName,
            (unsigned long long)(kGrantPauseMs / 1000));
        return false;
    }
    // Returns true when the guard owns only the assigned gun and it is
    // current, so suppressor fitting may run.
    bool enforceLoadout(Entity guard, GuardState& st) {
        if (st.fallback) {
            if (nowMs < grantPausedUntilMs) return false;
            // Pause over: retry the ladder on the next pool gun.
            st.fallback = false;
            rotateAssignment(guard, st, "grant pause over, retrying");
        }
        if (!assignWeapon(guard, st)) {
            st.wakeInMs = kScanMs * 4;  // no usable candidate: slow retry
            return false;
        }
        const uint32_t assigned = st.assignedWeapon;
        if (!ownsWeapon(guard, assigned)) {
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
        grantRouteProven = true;  // a grant landed for this guard
        st.grantPending = false;
        st.fallback = false;
        st.giveAttempts = 0;
        st.grantStage = 0;
        // Confirmed guards: attach-point extra scan (6 natives) at most
        // every 20 s instead of every service (hitch profile).
        const bool extraDue = !st.loadoutConfirmed ||
                              nowMs >= st.nextExtraCheckMs;
        if (extraDue) st.nextExtraCheckMs = nowMs + 20000;
        const ExtraWeapon extra =
            extraDue ? extraWeapon(guard, assigned) : ExtraWeapon{};
        if (extra.weapon != 0 && extra.weapon != st.extraAcceptedWeapon) {
            if (st.extraWeaponSeen != extra.weapon) {
                st.extraWeaponSeen = extra.weapon;
                st.extraRemovalAttempts = 0;
            }
            // Bounded, spaced targeted removals. Never strip the
            // assigned gun again (that was the v0.4.0 loop).
            if (st.extraRemovalAttempts < 3 &&
                nowMs - st.lastExtraRemovalMs >= 4000) {
                if (st.extraRemovalAttempts == 0)
                    removeCarryClasses(guard, {1, 3});  // longarm stragglers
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
            // Belt and braces: no class-1/longarm stragglers that the
            // attach-point scan cannot see. The assigned gun is a
            // sidearm (carry class 2), so it survives this.
            removeCarryClasses(guard, {1, 3});
            st.loadoutConfirmed = true;
            log("[bodyguard-suppressors] guard %016llX loadout confirmed: "
                "%s only",
                (unsigned long long)guard.hi, st.assignedName);
        }
        if (weaponAt(guard, 0) != assigned) {
            if (st.loggedEquipFor != assigned) {
                st.loggedEquipFor = assigned;
                log("[bodyguard-suppressors] guard %016llX %s not current; "
                    "equipping (fitting waits)",
                    (unsigned long long)guard.hi, st.assignedName);
            }
            call(nSetCurrentWeapon,
                 {guard.lo, guard.hi, Word(assigned), 1, 0, 0, 0, 4});
            st.wakeInMs = kPendingWakeMs;
            return false;  // let the equip land before fitting
        }
        if (!st.ammoRefilled) {
            call(nRefillAmmo, {guard.lo, guard.hi});
            st.ammoRefilled = true;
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
        const int32_t invId = int32_t(
            call(nInventoryId, {guard.lo, guard.hi}).first);
        if (!guidOk) {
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
                catalogOffsets < 0x10000) {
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
            if (offs[i] == 0) continue;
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
                               const char* gunName,
                               std::map<uint32_t, int>& failures,
                               std::set<uint32_t>& failed) {
        if (stockMuzzle != 0 &&
            call(nModOnWeapon, {weaponObj.lo, weaponObj.hi, Word(stockMuzzle)})
                .yes()) {
            call(nRemoveComponent,
                 {weaponObj.lo, weaponObj.hi, Word(stockMuzzle)});
            log("[bodyguard-suppressors] guard %016llX removed stock "
                "muzzle %08X from %s before fitting %s suppressor",
                (unsigned long long)guard.hi, stockMuzzle, gunName, label);
            return FitResult::pending;  // let the removal land
        }
        const bool alreadyOn =
            call(nModOnWeapon, {weaponObj.lo, weaponObj.hi, Word(part)}).yes();
        if (alreadyOn) {
            if (st.fitPendingPart != part) {
                // First sighting of this fitted part: start the
                // confirm clock instead of counting a failure.
                st.fitPendingPart = part;
                st.fitPendingSinceMs = nowMs;
                return FitResult::pending;
            }
            if (nowMs - st.fitPendingSinceMs < kSuppressorFailureGapMs)
                return FitResult::pending;  // silenced flag may still lag
            st.fitPendingSinceMs = nowMs;
            // Fitted, given time, still not silenced (servicePrimary
            // checked): count a real failure.
            if (++failures[weapon] >= kSuppressorMaxFailures) {
                st.fitPendingPart = 0;
                call(nRemoveComponent, {weaponObj.lo, weaponObj.hi, Word(part)});
                failed.insert(weapon);
                log("[bodyguard-suppressors] %s suppressor %08X on %s "
                    "fitted but never silenced after %d checks; giving up "
                    "on this part",
                    label, part, gunName, failures[weapon]);
                return FitResult::failedFinal;
            }
            log("[bodyguard-suppressors] %s suppressor %08X on %s fitted, "
                "not silenced yet (check %d/%d)",
                label, part, gunName, failures[weapon],
                kSuppressorMaxFailures);
            return FitResult::pending;
        }
        if (st.fitPendingPart == part && failures.contains(weapon) &&
            nowMs - st.fitPendingSinceMs < kSuppressorFailureGapMs)
            return FitResult::pending;  // spacing refused-add retries
        const bool added = addMod(weaponObj, part);
        if (added && call(nSilenced, {guard.lo, guard.hi}).yes()) {
            suppressorFor[weapon] = part;
            failures.erase(weapon);
            st.fittedPart = part;
            st.fitPendingPart = 0;
            st.stateConfirmed = true;
            log("[bodyguard-suppressors] guard %016llX %s suppressor %08X "
                "fitted on %s",
                (unsigned long long)guard.hi, label, part, gunName);
            st.announcedWeapon = 0;  // announce silenced next service
            return FitResult::silenced;
        }
        if (added) {
            // Leave it fitted; silenced flag may lag a frame/service.
            st.fitPendingPart = part;
            st.fitPendingSinceMs = nowMs;
            log("[bodyguard-suppressors] guard %016llX %s suppressor %08X "
                "fitted on %s, awaiting silenced confirm",
                (unsigned long long)guard.hi, label, part, gunName);
            return FitResult::pending;
        }
        // Add refused outright.
        st.fitPendingPart = part;
        st.fitPendingSinceMs = nowMs;
        if (++failures[weapon] >= kSuppressorMaxFailures) {
            st.fitPendingPart = 0;
            failed.insert(weapon);
            log("[bodyguard-suppressors] %s suppressor %08X on %s add "
                "refused %d times; giving up on this part",
                label, part, gunName, failures[weapon]);
            return FitResult::failedFinal;
        }
        log("[bodyguard-suppressors] %s suppressor %08X on %s add refused "
            "(%d/%d); retrying next service",
            label, part, gunName, failures[weapon], kSuppressorMaxFailures);
        return FitResult::pending;
    }


    // Desired state is loud (player's gun is unsuppressed, or config
    // always_loud): take the suppressor off. Known parts only -- pool
    // Aftermath/alt and the cached discovered suppressor; we never
    // strip unknown mods hunting for one. ES18 gets its stock
    // compensator back. Bounded failures, then accept, no churn.
    bool serviceLoud(Entity guard, GuardState& st, uint32_t weapon) {
        const LoadoutWeapon* pw = poolWeapon(weapon);
        if (!call(nSilenced, {guard.lo, guard.hi}).yes()) {
            st.fitPendingPart = 0;
            st.fittedPart = 0;
            st.loudFailures = 0;
            // Restore the stock muzzle part (ES18 compensator) if the
            // suppressor fit took it off -- deferred ~1.5 s past the
            // flip so the refit (another weapon-object rebuild) never
            // lands in the same tick as the suppressor removal.
            if (pw && pw->stockMuzzle != 0 &&
                st.stockRestoreAttempts < kSuppressorMaxFailures &&
                st.stockRestoreAtMs == 0)
                st.stockRestoreAtMs = nowMs + 1500;
            if (pw && pw->stockMuzzle != 0 &&
                st.stockRestoreAttempts < kSuppressorMaxFailures &&
                nowMs >= st.stockRestoreAtMs) {
                const Entity weaponObj =
                    call(nWeaponEntity, {guard.lo, guard.hi, 0}).entity();
                if (weaponObj &&
                    !call(nModOnWeapon, {weaponObj.lo, weaponObj.hi,
                                         Word(pw->stockMuzzle)})
                         .yes()) {
                    ++st.stockRestoreAttempts;
                    const bool added = addMod(weaponObj, pw->stockMuzzle);
                    log("[bodyguard-suppressors] guard %016llX restored "
                        "stock muzzle %08X on %s (add=%d, attempt %d/%d)",
                        (unsigned long long)guard.hi, pw->stockMuzzle,
                        pw->name, added ? 1 : 0, st.stockRestoreAttempts,
                        kSuppressorMaxFailures);
                    if (added) st.stockRestoreAttempts =
                        kSuppressorMaxFailures;  // done; confirm next time
                    st.stateConfirmed = false;
                    return true;  // let it land / retry bounded
                }
                if (weaponObj) st.stockRestoreAttempts =
                    kSuppressorMaxFailures;  // already back on
            }
            st.stateConfirmed = true;
            st.wakeInMs = st.stockRestoreAtMs > nowMs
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
        st.stateConfirmed = false;
        const Entity weaponObj =
            call(nWeaponEntity, {guard.lo, guard.hi, 0}).entity();
        if (!weaponObj) return true;  // fitting waits, as suppressed path
        if (st.fittedPart != 0) {
            // Fast path: we fitted this part, remove exactly it --
            // no _IS_WEAPON_MOD_ON_WEAPON_OBJECT probe per candidate.
            const uint32_t part = st.fittedPart;
            st.fittedPart = 0;
            st.fitPendingPart = 0;
            call(nRemoveComponent, {weaponObj.lo, weaponObj.hi, Word(part)});
            log("[bodyguard-suppressors] guard %016llX removed "
                "suppressor %08X from weapon %08X (following player)",
                (unsigned long long)guard.hi, part, weapon);
            st.loudFailures = 0;
            // Confirm in the same service when it lands instantly:
            // saves a whole extra service round per guard on a flip.
            // Still silenced = pending, not a failure.
            if (!call(nSilenced, {guard.lo, guard.hi}).yes()) {
                st.stateConfirmed = true;
                st.announcedWeapon = weapon;
                if (pw && pw->stockMuzzle != 0 &&
                    st.stockRestoreAttempts < kSuppressorMaxFailures) {
                    st.stockRestoreAtMs = nowMs + 1500;
                    st.wakeInMs = 1500;
                }
            }
            return true;
        }
        uint32_t parts[4]{};
        size_t nParts = 0;
        auto addPart = [&](uint32_t part) {
            if (!part) return;
            for (size_t i = 0; i < nParts; ++i)
                if (parts[i] == part) return;
            parts[nParts++] = part;
        };
        if (pw) {
            addPart(pw->aftermath);
            addPart(pw->altSuppressor);
        }
        if (const auto it = suppressorFor.find(weapon);
            it != suppressorFor.end())
            addPart(it->second);
        addPart(st.fitPendingPart);
        bool removed = false;
        for (size_t i = 0; i < nParts; ++i) {
            if (!call(nModOnWeapon,
                      {weaponObj.lo, weaponObj.hi, Word(parts[i])})
                     .yes())
                continue;
            call(nRemoveComponent,
                 {weaponObj.lo, weaponObj.hi, Word(parts[i])});
            log("[bodyguard-suppressors] guard %016llX removed "
                "suppressor %08X from weapon %08X (following player)",
                (unsigned long long)guard.hi, parts[i], weapon);
            removed = true;
        }
        st.fitPendingPart = 0;
        if (removed) {
            st.loudFailures = 0;
            return true;  // confirm unsilenced next service
        }
        // Silenced but no known suppressor part is on it (e.g. a
        // fallback gun that spawned silenced): bounded, time-gated
        // failures, then accept it rather than churn.
        if (nowMs - st.lastLoudFailMs < kSuppressorFailureGapMs)
            return true;
        st.lastLoudFailMs = nowMs;
        if (++st.loudFailures >= kSuppressorMaxFailures) {
            log("[bodyguard-suppressors] guard %016llX weapon %08X "
                "stays silenced, no known suppressor part; accepting",
                (unsigned long long)guard.hi, weapon);
            st.stateConfirmed = true;
        }
        return true;
    }

    bool servicePrimary(Entity guard, GuardState& st,
                        bool assignedOnly = true) {
        const uint32_t weapon = weaponAt(guard, 0);
        if (weapon == 0 || weapon == kWeaponUnarmed ||
            weapon == kWeaponSpecUnarmed)
            return true;
        if (assignedOnly && weapon != st.assignedWeapon)
            return true;  // enforceLoadout's job
        if (weapon != st.weapon) {  // weapon switch: restart discovery
            st.weapon = weapon;
            st.trialIndex = 0;
            st.catalogTrial = 0;
            st.stateConfirmed = false;
            st.fitPendingPart = 0;
            st.loudFailures = 0;
            st.stockRestoreAttempts = 0;
        }
        if (!desiredSilenced) return serviceLoud(guard, st, weapon);
        if (call(nSilenced, {guard.lo, guard.hi}).yes()) {
            st.stateConfirmed = true;
            if (st.fitPendingPart) st.fittedPart = st.fitPendingPart;
            st.fitPendingPart = 0;
            if (const LoadoutWeapon* pw = poolWeapon(weapon)) {
                if (!suppressorFor.contains(weapon))
                    suppressorFor[weapon] = pw->aftermath;
                if (!st.fittedPart) st.fittedPart = pw->aftermath;
            }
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
        // Known suppressor first: exact part hash per pool gun (looked
        // up by weapon key, so the fallback path gets it too -- v0.5.0
        // gated this on assignedOnly). ES18: stock compensator comes
        // off first, Deever Tech part is the alternate. Only when both
        // known parts are exhausted do we fall back to discovery.
        if (const LoadoutWeapon* pw = poolWeapon(weapon)) {
            if (!aftermathFailed.contains(weapon)) {
                const FitResult r = tryFitSuppressor(
                    guard, st, weapon, weaponObj, pw->aftermath,
                    pw->stockMuzzle, "Aftermath", pw->name,
                    aftermathFailures, aftermathFailed);
                if (r != FitResult::failedFinal) return true;
            }
            if (pw->altSuppressor != 0 && !altFailed.contains(weapon)) {
                const FitResult r = tryFitSuppressor(
                    guard, st, weapon, weaponObj, pw->altSuppressor,
                    pw->stockMuzzle, "Deever Tech", pw->name, altFailures,
                    altFailed);
                if (r != FitResult::failedFinal) return true;
            }
        }
        const auto mods = weaponMods(weapon);
        if (!mods) {
            if (const auto it = suppressorFor.find(weapon);
                it != suppressorFor.end()) {
                addMod(weaponObj, it->second);
                if (call(nSilenced, {guard.lo, guard.hi}).yes()) {
                    st.announcedWeapon = 0;
                    st.stateConfirmed = true;
                    return true;
                }
                suppressorFor.erase(it);
            }
            // Native enumeration failed: catalog + GUID accept-test.
            catalogScanChunk(guard, weapon);
            const auto& cand = acceptedMods[weapon];
            size_t triedCat = 0;
            while (st.catalogTrial < cand.size() &&
                   triedCat < kMaxTrialModsPerService) {
                const uint32_t mod = cand[st.catalogTrial++];
                if (call(nModOnWeapon,
                         {weaponObj.lo, weaponObj.hi, Word(mod)})
                        .yes())
                    continue;
                ++triedCat;
                const bool added = addMod(weaponObj, mod);
                if (call(nSilenced, {guard.lo, guard.hi}).yes()) {
                    suppressorFor[weapon] = mod;
                    log("[bodyguard-suppressors] discovered suppressor "
                        "%08X for %08X via catalog (add=%d)",
                        mod, weapon, added ? 1 : 0);
                    st.announcedWeapon = 0;
                    st.stateConfirmed = true;
                    return true;
                }
                if (added ||
                    call(nModOnWeapon,
                         {weaponObj.lo, weaponObj.hi, Word(mod)})
                        .yes())
                    call(nRemoveComponent,
                         {weaponObj.lo, weaponObj.hi, Word(mod)});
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
        // Fast path: known suppressor for this weapon.
        if (const auto it = suppressorFor.find(weapon);
            it != suppressorFor.end()) {
            const bool added = addMod(weaponObj, it->second, &*mods);
            if (call(nSilenced, {guard.lo, guard.hi}).yes()) {
                log("[bodyguard-suppressors] fitted cached suppressor "
                    "%08X on %s (add=%d)",
                    it->second, st.assignedName, added ? 1 : 0);
                st.announcedWeapon = 0;  // announce next scan
                st.stateConfirmed = true;
            } else {
                log("[bodyguard-suppressors] cached suppressor %08X on "
                    "%s did not silence (add=%d); rediscovering",
                    it->second, st.assignedName, added ? 1 : 0);
                suppressorFor.erase(it);
                st.trialIndex = 0;
            }
            return true;
        }
        // Discovery: trial mods until one silences the weapon.
        size_t tried = 0;
        while (st.trialIndex < mods->hashes.size() &&
               tried < kMaxTrialModsPerService) {
            const uint32_t mod = mods->hashes[st.trialIndex++];
            if (call(nModOnWeapon, {weaponObj.lo, weaponObj.hi, Word(mod)})
                    .yes())
                continue;  // already fitted and not silencing: not it
            ++tried;
            const bool added = addMod(weaponObj, mod, &*mods);
            if (call(nSilenced, {guard.lo, guard.hi}).yes()) {
                suppressorFor[weapon] = mod;
                log("[bodyguard-suppressors] discovered suppressor %08X "
                    "for %s (add=%d)",
                    mod, st.assignedName, added ? 1 : 0);
                st.announcedWeapon = 0;
                st.stateConfirmed = true;
                return true;
            }
            if (added ||
                call(nModOnWeapon, {weaponObj.lo, weaponObj.hi, Word(mod)})
                    .yes())
                call(nRemoveComponent, {weaponObj.lo, weaponObj.hi, Word(mod)});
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

    void serviceGuard(Entity guard, GuardState& st) {
        if (nowMs < st.nextServiceMs) return;
        if (!alive(guard)) {
            st.nextServiceMs = nowMs + kConfirmedRecheckMs;
            return;
        }
        const bool waitingOnGrant =
            (st.fallback && nowMs < grantPausedUntilMs) ||
            (nowMs < grantPausedUntilMs && !st.loadoutConfirmed) ||
            (st.grantStage > 0 && !grantRouteProven &&
             guard != pilotGuard && !st.loadoutConfirmed);
        if (waitingOnGrant) {
            // Grants refused/paused/pilot-gated: at least match the
            // desired suppressed/loud state on what he holds instead
            // of burning grant natives.
            servicePrimary(guard, st, /*assignedOnly=*/false);
            st.nextServiceMs = nowMs + (st.stateConfirmed
                                            ? kFallbackRecheckMs
                                            : kScanMs);
            return;
        }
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
        st.wakeInMs = kConfirmedRecheckMs;
        if (!servicePrimary(guard, st)) {
            rotateAssignment(guard, st, "no suppressor mod");
            st.nextServiceMs = nowMs + kScanMs;
            return;
        }
        // In desired state: slow recheck (pickup enforcement still
        // lands within ~10 s; a player flip wakes everyone at once).
        // Otherwise prompt wake-up so fit/remove/confirm stages settle
        // in well under a second each.
        st.nextServiceMs = nowMs + (st.stateConfirmed
                                        ? std::min(kConfirmedRecheckMs,
                                                   st.wakeInMs)
                                        : kPendingWakeMs);
    }

    void scan() {
        const Entity player = call(nPlayerPed).entity();
        if (!alive(player)) return;
        partner = call(nPartnerPed).entity();
        updateDesiredFromPlayer(player);
        if (nowMs >= nextDiscoveryMs) {
            nextDiscoveryMs = nowMs + kDiscoveryMs;
            if (const auto pos =
                    call(nCoords, {player.lo, player.hi, 1}).vec())
                discoverGuards(player, *pos);
        }
        // Prune at most every 10 s; v0.2.0 paid alive() for every
        // guard on every scan. Stale lastSeen is the cheap signal.
        if (nowMs >= nextPruneMs) {
            nextPruneMs = nowMs + 10000;
            for (auto it = guards.begin(); it != guards.end();) {
                if (nowMs - it->second.lastSeenMs > 30000 ||
                    it->first == partner || !alive(it->first)) {
                    if (it->first == pilotGuard) pilotGuard = {};
                    it = guards.erase(it);
                } else
                    ++it;
            }
            for (auto it = nonGuardUntil.begin();
                 it != nonGuardUntil.end();)
                it = nowMs >= it->second ? nonGuardUntil.erase(it)
                                          : std::next(it);
        }
        // Service at most kServicePerScan guards, round-robin, so a
        // full squad never lands in one tick. During a suppression
        // flip (loadout confirmed, state not) cap at 1 per scan and
        // scan faster: one weapon-object rebuild per tick, squad
        // flipped in well under a second, no hitch.
        if (guards.empty()) return;
        const size_t cap = flipPending() ? 1 : kServicePerScan;
        size_t serviced = 0;
        const size_t total = guards.size();
        for (size_t n = 0; n < total && serviced < cap; ++n) {
            auto it = guards.begin();
            std::advance(it, (serviceCursor + n) % total);
            if (nowMs < it->second.nextServiceMs) continue;
            serviceGuard(it->first, it->second);
            ++serviced;
        }
        serviceCursor = (serviceCursor + std::max<size_t>(serviced, 1)) %
                        total;
    }

    // Any guard still being armed / not in the desired state? Drives
    // the scan rate:
    // fast while a squad is settling, idle otherwise. A fallback
    // guard whose current gun is already silenced counts as settled.
    bool flipPending() const {
        for (const auto& [guard, st] : guards) {
            (void)guard;
            if (st.loadoutConfirmed && !st.stateConfirmed) return true;
        }
        return false;
    }
    bool workPending() const {
        for (const auto& [guard, st] : guards) {
            (void)guard;
            if (!st.stateConfirmed) return true;
            if (!st.loadoutConfirmed && !st.fallback) return true;
        }
        return false;
    }

    void run(double dtSeconds) {
        if (fault) return;
        nowMs += uint64_t(dtSeconds * 1000.0);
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
                log("[bodyguard-suppressors] perf scan %.2fms guards=%zu",
                    ms, guards.size());
            }
        }
        // Follow mode polls at the active rate even when settled, so a
        // player weapon swap is noticed within ~250 ms (+ debounce).
        nextScanMs = nowMs + (flipPending() ? kTransitionScanMs
                              : workPending() || mode == Mode::follow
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
        p.fault = true;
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
             {"bodyguard-suppressors", 21}, {"0.8.1", 5}, {"Christopher", 11}};
    try {
        auto p = std::make_unique<Plugin>(host);
        const auto s = host->register_tick(host->ctx, onTick, p.get(), &p->tick);
        if (s != VISE_OK) return s;
        plugin = std::move(p);
        plugin->log("%s", "[bodyguard-suppressors] v0.8.1 ready: concealable "
                          "machine-pistol/SMG loadouts, suppression "
                          "follows player");
        return VISE_OK;
    } catch (...) {
        return VISE_ERR_INTERNAL;
    }
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host) {
    if (!plugin) return;
    host->unregister_tick(host->ctx, plugin->tick);
    plugin.reset();
}
#if defined(_WIN32)
BOOL APIENTRY DllMain(HMODULE i, DWORD r, LPVOID) {
    if (r == DLL_PROCESS_ATTACH) module = i;
    return TRUE;
}
#endif
