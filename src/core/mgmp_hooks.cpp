// mgmp_hooks.cpp -- phase 1: observe, never interfere.
//
// Every hook logs and tail-calls the original. Nothing here changes game state,
// consumes RNG, or takes a decision. The point is a trace we can diff between
// two instances launched on the same seed (phase 2), and a first empirical look
// at the TurnAction blob that the lockstep protocol has to carry.
//
// Argument roles below follow the MSVC x64 ABI applied to the mangled
// signatures recovered from the binary. TurnAction is passed by value and is
// larger than 8 bytes, so it arrives as a hidden pointer:
//
//   Ability::trigger(TurnAction)          rcx=this   rdx=&TurnAction
//   Character::DoAction(TurnAction, bool) rcx=this   rdx=&TurnAction   r8b=bool
//   Character::BeginTurn(int)             rcx=this   edx=int
//   Brain::GetChoice() -> TurnAction      rcx=this   rdx=&sret, returned in rax
//
// GetChoice's roles were open until the first battle trace settled them: rcx
// resolves through RTTI to a real glaiel::PlayerBrain, rdx is a stack address,
// and the returned pointer equals rdx. So `this` is in rcx and the hidden
// return buffer is in rdx -- the opposite of the "sret always lands in rcx"
// rule of thumb, which only holds for free functions.
//
// GetChoice is a *poll*, not a decision point. PlayerBrain::GetChoice is called
// over and over while the game waits for input, returning type=1 ("no decision
// yet") every time; 1695 of 1711 observed calls were that. Logging all of them
// buries the battle. So by default only decided results are logged, and
// Character::DoAction -- which fired exactly 12 times for 12 decisions -- is the
// real command boundary for lockstep.
#include "mgmp_ability.h"
#include "mgmp_addresses.h"
#include "mgmp_catsync.h"
#include "mgmp_combatlock.h"
#include "mgmp_cursor.h"
#include "mgmp_choice.h"
#include "mgmp_house.h"
#include "mgmp_overlay.h"
#include "mgmp_invsync.h"
#include "mgmp_aim.h"
#include "mgmp_nodehash.h"
#include "mgmp_runhist.h"
#include "mgmp_config.h"
#include "mgmp_tuning.h"
#include "mgmp_timedelay.h"
#include "mgmp_hooks.h"
#include "mgmp_log.h"
#include "mgmp_rng.h"
#include "mgmp_mem.h"
#include "mgmp_resolve.h"
#include "mgmp_session.h"
#include "mgmp_net.h"
#include "mgmp_lockstep.h"
#include "mgmp_follow.h"
#include "mgmp_savefile.h"
#include "mgmp_leave.h"
#include "mgmp_rtti.h"
#include "mgmp_turnaction.h"

#include <windows.h>
#include "MinHook.h"

#include <cstdio>
#include <cstring>
#include <intrin.h>   // _ReturnAddress

namespace mgmp {
namespace {

uintptr_t g_base = 0;

// Which detours are actually live. Written only by hooks_install, read by
// hooks_is_live -- see the header for why "the config asked for it" is a
// different and weaker claim.
bool g_live[T_COUNT] = {};

typedef void  (__fastcall* fn_this)(void* self);
typedef void  (__fastcall* fn_this_i32)(void* self, int arg);
typedef void  (__fastcall* fn_ptr_i32)(void* a, int b);
typedef void  (__fastcall* fn_this_ptr)(void* self, void* ta);
typedef void  (__fastcall* fn_this_ptr_b)(void* self, void* ta, unsigned char flag);
typedef void* (__fastcall* fn_two_ptr)(void* a, void* b);
typedef void  (__fastcall* fn_ptr_i32_b)(void* a, int b, unsigned char c);
typedef char  (__fastcall* fn_this_c)(void* self);
typedef void  (__fastcall* fn_this_f64)(void* self, double dt);

fn_this       o_InitSystems = nullptr;
fn_this       o_NextTurn    = nullptr;
fn_two_ptr    o_GetChoice   = nullptr;
fn_two_ptr    o_PlayerOnRequestAction = nullptr;
void (__fastcall* o_OnSpawnCharacter)(void*, void*, void*) = nullptr;
fn_this_ptr_b o_DoAction    = nullptr;
fn_this_ptr   o_Trigger     = nullptr;
fn_this_i32   o_BeginTurn   = nullptr;
fn_this       o_EndTurn     = nullptr;
fn_this       o_FrameBegin  = nullptr;
fn_this_ptr   o_ApplyAction = nullptr;
void (__fastcall* o_ReceiveDamage)(void*, const void*) = nullptr;
void (__fastcall* o_ReceiveDamagePassives)(void*, void*, const void*, bool) = nullptr;
void (__fastcall* o_OnElementInfluence)(void*, const void*) = nullptr;
bool (__fastcall* o_IsBackstab)(void*, uint64_t, uint64_t) = nullptr;
fn_ptr_i32    o_SaveScum      = nullptr;
fn_this       o_TimeDelay     = nullptr;
fn_this       o_DirectorUpdate      = nullptr;
fn_this_f64   o_SceneUnlockedUpdate = nullptr;
fn_this       o_MapUpdate     = nullptr;
fn_this_ptr   o_EnterNode     = nullptr;
fn_this       o_StatusMenu    = nullptr;
fn_this       o_SaveSelUpdate = nullptr;
fn_ptr_i32_b  o_SaveSlotClick = nullptr;
fn_two_ptr    o_MewDirInit    = nullptr;
fn_this       o_EventChoice   = nullptr;   // sub_140937F30(capture*)
fn_this       o_EventUpdate   = nullptr;
fn_this_ptr   o_LevelSelect   = nullptr;   // select_option(this, LevelUpOption*)
fn_this       o_LevelUpdate   = nullptr;
fn_this       o_LevelReroll   = nullptr;
fn_this       o_AbilityChooserUpdate = nullptr;
typedef void  (__fastcall* fn_this_i32)(void* self, int32_t arg);
fn_this_i32   o_AbilityChooserClose  = nullptr;
fn_this_ptr   o_ShopBuyItem   = nullptr;
fn_this       o_ShopUpdate    = nullptr;
fn_this       o_ShopExit      = nullptr;
fn_this       o_ShopCandyLevel = nullptr;
fn_this       o_InvItemBoxClick = nullptr;
fn_this       o_CombatMenu    = nullptr;
fn_this       o_ButtonUpdate  = nullptr;
fn_this       o_TurnOrderPortrait = nullptr;
// Two pointers, not one: UpdateDecision RETURNS a TurnAction by value, so the
// caller passes the sret buffer in rdx (`lea rdx, [sret]` @ 0x1408DF2EF, one
// instruction before the call). Typed as a one-argument function, the detour
// clobbers rdx before the trampoline runs and the game writes 0x88 bytes --
// a whole TurnAction, std::function and all -- over whatever rdx happened to
// hold. Same ABI as GetChoice, and for the same reason.
fn_two_ptr    o_UpdateDecision = nullptr;
fn_this_c     o_HighlightRefresh = nullptr;

// MewSaveFile::Store / ::Load. Both are (this, std::string key BY VALUE,
// ByteStream&); the return value is the key destructor's and no caller reads
// it, which is what makes suppressing them possible at all.
typedef void* (__fastcall* fn_three_ptr)(void* a, void* b, void* c);
fn_three_ptr  o_SFStoreBlob   = nullptr;
fn_three_ptr  o_SFLoadBlob    = nullptr;

typedef void  (__fastcall* fn_this_bb)(void* self, bool a1, bool a2);
typedef bool  (__fastcall* fn_this_cat)(void* self, void* cat);
fn_this_cat o_HousePipePlace = nullptr;
fn_this_cat o_ButchBoxPlace  = nullptr;
fn_this     o_HousePipeUpdate = nullptr;
fn_this     o_NPCMapDonateCat = nullptr;
typedef void  (__fastcall* fn_gain_favor)(void* prog, int npc, void* cat, int amount);
fn_gain_favor o_GlobalProgGainFavor = nullptr;
typedef void* (__fastcall* fn_this_i64)(void* self, int64_t a1);
fn_this_bb    o_HouseTestInit      = nullptr;
fn_this       o_HouseCatUpdate     = nullptr;
fn_this       o_HouseCatLateUpdate = nullptr;
fn_this       o_HouseCatPhysUpdate = nullptr;
fn_this       o_HouseCatClickUpd   = nullptr;
fn_this       o_HouseCatClickDrop  = nullptr;
fn_this       o_HousePassDayCb     = nullptr;
fn_this       o_GoOnAdventureCb    = nullptr;
fn_this       o_StartAdventureCb   = nullptr;
fn_this       o_ReturnHouseSuccess = nullptr;
fn_this       o_ReturnHouseFail    = nullptr;
fn_this_i64   o_ReturnCatFromAdv   = nullptr;
fn_this       o_DoInterstitials    = nullptr;
fn_this       o_FurniturePoopPop   = nullptr;
fn_this       o_MewDirAutoSaveHouse = nullptr;
using fn_go_adv = void(__fastcall*)(void*, void*, void*, void*);
fn_go_adv     o_GoOnAdventure      = nullptr;
using fn_defend_house = void(__fastcall*)(void*, void*, void*);
using fn_this_ret     = void*(__fastcall*)(void*);
fn_defend_house o_DefendHouse       = nullptr;
fn_this_ret     o_DefendHouseCb     = nullptr;
fn_this_ret     o_ContinueHouseBoss = nullptr;

// ---- shared formatting helpers -------------------------------------------

// "cls=glaiel::MoveAbility" plus, when pointers=1, " this=00007FF6..."
struct Who {
    char text[320];
    Who(const void* obj, const char* field) {
        char cls[192];
        rtti_class_name(obj, cls, sizeof(cls));
        if (tune::kPointers)
            _snprintf_s(text, sizeof(text), _TRUNCATE, "cls=%s %s=%p", cls, field, obj);
        else
            _snprintf_s(text, sizeof(text), _TRUNCATE, "cls=%s", cls);
    }
};

struct TaDump {
    char text[1200];
    explicit TaDump(const void* ta) {
        format_turn_action(text, sizeof(text), ta, false);
    }
};

// ---- hooks ---------------------------------------------------------------

void __fastcall h_InitSystems(void* self) {
    log_line("INIT", "ApplicationBase::initSystems enter");
    o_InitSystems(self);
    log_line("INIT", "ApplicationBase::initSystems leave");
}

void __fastcall h_NextTurn(void* self) {
    uint32_t t = log_bump_turn();
    // Before the original: snapshot the roster on the first boundary of a
    // battle, then exchange this turn's hash while the queue is still the one
    // the turn ended with.
    if (lockstep_active()) lockstep_turn_boundary(self);
    Who      w(self, "tc");
    log_line("NEXTTURN", ">>> turn %u begins  %s", t, w.text);

    o_NextTurn(self);
    log_line("NEXTTURN", "<<< turn %u dispatched", t);
}

void* __fastcall h_GetChoice(void* self, void* out) {
    if (lockstep_active()) {
        if (lockstep_on_brain_poll(self, out)) return out;
    }

    uint64_t* rng = lockstep_active() ? rng_global_stream() : nullptr;
    uint64_t  rng_before[4] = {};
    if (rng) memcpy(rng_before, rng, sizeof(rng_before));

    void* ret = o_GetChoice(self, out);

    // Suppress the poll. Without this a single tutorial battle produced 3422
    // CHOICE lines against 12 real actions.
    static LONG volatile polls = 0;
    static LONG volatile rng_restored = 0;
    TurnAction a{};
    bool       decided = mem_read(ret, &a, sizeof(a)) && a.type != TA_None && a.type != 0;

    if (!decided) {
        // A WAITING poll (no decision taken) must NEVER advance the simulation
        // RNG stream: passive brain overrides like Fear::OnCharacterRequestAction
        // call glaiel::random(TLS+0x178) on every frame while waiting for human
        // input even when they return NONE and fall through to PlayerBrain, so
        // any poll-count difference between peers permanently diverges TLS+0x178.
        if (rng && memcmp(rng, rng_before, sizeof(rng_before)) != 0) {
            memcpy(rng, rng_before, sizeof(rng_before));
            InterlockedIncrement(&rng_restored);
        }
        InterlockedIncrement(&polls);
        return ret;
    }

    LONG suppressed = InterlockedExchange(&polls, 0);
    LONG restored   = InterlockedExchange(&rng_restored, 0);
    Who    w(self, "brain");
    TaDump d(ret);
    if (suppressed && restored)
        log_line("CHOICE", "%s %s (after %ld polls; fenced %ld poll RNG leak(s))",
                 w.text, d.text, suppressed, restored);
    else if (suppressed)
        log_line("CHOICE", "%s %s (after %ld polls)", w.text, d.text, suppressed);
    else
        log_line("CHOICE", "%s %s", w.text, d.text);
    return ret;
}

void* __fastcall h_PlayerOnRequestAction(void* self, void* out) {
    if (lockstep_active()) {
        if (lockstep_pre_player_choice(self, out)) return out;
    }

    void* ret = o_PlayerOnRequestAction(self, out);

    if (lockstep_active()) {
        lockstep_post_player_choice(self, ret);
    }
    return ret;
}

void __fastcall h_OnSpawnCharacter(void* spawner, void* child, void* ability) {
    lockstep_on_spawn_character(spawner, child);
    o_OnSpawnCharacter(spawner, child, ability);
}

void __fastcall h_DoAction(void* self, void* ta, unsigned char flag) {
    Who    w(self, "char");
    TaDump d(ta);
    log_line("DOACTION", "%s flag=%u %s", w.text, (unsigned)flag, d.text);
    o_DoAction(self, ta, flag);
}

void __fastcall h_Trigger(void* self, void* ta) {
    Who    w(self, "abil");
    TaDump d(ta);
    char gon[96];
    const char* name = ability_gon_name(self, gon, sizeof(gon)) && gon[0] ? gon : "-";
    log_line("TRIGGER", "gon=%s %s %s", name, w.text, d.text);
    lockstep_trace_cast_passives(self, name);
    o_Trigger(self, ta);
}

void __fastcall h_BeginTurn(void* self, int arg) {
    Who w(self, "char");
    log_line("BEGINTURN", "%s arg=%d", w.text, arg);
    o_BeginTurn(self, arg);
}

void __fastcall h_EndTurn(void* self) {
    Who w(self, "char");
    log_line("ENDTURN", "%s", w.text);
    o_EndTurn(self);
}

uint64_t rng_fingerprint() {
    uint64_t* s = rng_global_stream();
    if (!s) return 0;
    uint64_t h = 0xcbf29ce484222325ull;
    const uint8_t* p = (const uint8_t*)s;
    for (size_t i = 0; i < 32; ++i) {
        h ^= p[i];
        h *= 0x100000001b3ull;
    }
    return h;
}

void __fastcall h_ApplyAction(void* self, void* ta) {
    TaDump d(ta);
    log_line("APPLY", "%s rng=%016llx", d.text, (unsigned long long)rng_fingerprint());

    if (lockstep_active()) lockstep_on_applied(ta, current_actor(self));

    o_ApplyAction(self, ta);
}

void __fastcall h_ReceiveDamage(void* self, const void* damage) {
    lockstep_trace_damage(self, damage, (uintptr_t)_ReturnAddress() - g_base, o_ReceiveDamage);
}

void __fastcall h_ReceiveDamagePassives(void* self, void* damage, const void* participants,
                                      bool speculative) {
    lockstep_trace_damage_passives(self, damage, participants, speculative, o_ReceiveDamagePassives);
}

void __fastcall h_OnElementInfluence(void* self, const void* elements) {
    lockstep_trace_damage_elements(self, elements);
    o_OnElementInfluence(self, elements);
}

// Each iVec2D is passed by value in a single 64-bit register on MSVC x64.
bool __fastcall h_IsBackstab(void* self, uint64_t direction, uint64_t tile) {
    return lockstep_trace_backstab(self, direction, tile, o_IsBackstab);
}

// The one hook that changes the game instead of watching it.
//
// sub_1408DD9C0 is the save-scum penalty: it increments the scum counter at
// RunState+0xE0, walks the cat roster applying per-cat penalties, and queues
// the Steven NPC scripts. Swallowing the call removes all three.
//
// This exists for the capture methodology, not for convenience. Repeating a
// battle means reloading the same save repeatedly, and the penalty MUTATES CAT
// STATE AS A FUNCTION OF HOW MANY TIMES YOU RELOADED -- so with it live, run N
// and run N+1 start from different states by construction and no A/B capture
// can be trusted. It is a determinism hazard for the instrument, in exactly the
// way an unfenced RNG stream is.
//
// It is off by default. A capture taken with `hook_savescum = 1` is not a
// capture of the shipped game, so the banner says so out loud.
// ---------------------------------------------------------------------------
// hook_timedelay -- convert TimeDelayStatusApplication from a wall-clock
// countdown to a turn countdown.
//
// This is the one place in the battle sim measured to advance on real time.
// Slot 11 does, per update:
//
//     [this+0xF8] -= dt * this->rate * scene->timescale;
//     if ([this+0xF8] < 0) apply_the_statuses();
//
// and does nothing whatsoever when the countdown is still positive (the
// not-expired branch jumps straight to the epilogue -- verified, it is
// `add rsp,0B0h / pop x5 / retn`). So the whole function is that one statement,
// which is what makes it safe to intercept: when the effect is not due we can
// simply not call the original, and when it is due we hand control back so the
// REAL status-application code runs, untouched.
//
// Why it has to change at all: two peers in turn-lockstep run at different
// frame rates -- run E measured the same battle at 23,211 frames and at 12,230,
// with turns lasting 2.6x to 5.4x longer on one side. Three seconds of dt
// therefore spans a different number of TURNS on each peer, so the AstroZombie's
// delayed Cleanse+FullHeal lands before one peer's next action and after the
// other's. Everything downstream of that desyncs.
//
// The conversion: wait `timedelay_turns` turn boundaries instead of N seconds.
// A turn boundary is the coarsest thing both peers already agree on by
// construction, and the shipped delays (.1, .25, 1.13333, 3 seconds) are all
// shorter than a turn, so "the next turn boundary" is the nearest deterministic
// reading of what the data was asking for.
//
// The branch logic lives in mgmp_timedelay.h as a pure function so it can be
// tested without a running game -- the only ordinarily-reachable content that
// exercises this path is one miniboss. Everything below is plumbing.

void __fastcall h_TimeDelay(void* self) {
    if (!self) { if (o_TimeDelay) o_TimeDelay(self); return; }

    double v = 0.0;
    if (!mem_read((const uint8_t*)self + 0xF8, &v, sizeof(v))) {
        if (o_TimeDelay) o_TimeDelay(self);          // unreadable: do no harm
        return;
    }

    const uint32_t turn = log_turn();
    const TdDecision d  = td_decide(v, turn, tune::kTimeDelayTurns);

    switch (d.action) {
    case TD_WAIT:
        return;                                       // the original would only
                                                      // have decremented
    case TD_PASSTHROUGH:
        if (o_TimeDelay) o_TimeDelay(self);
        return;

    case TD_TAKE_OVER:
        if (!mem_write((uint8_t*)self + 0xF8, &d.value, sizeof(d.value))) {
            if (o_TimeDelay) o_TimeDelay(self);       // could not take over
            return;
        }
        log_line("TDELAY", "converted %.5fs -> %u turn(s): turn %u, due %u, status=%p",
                 v, tune::kTimeDelayTurns, turn, d.due, self);
        return;

    case TD_FIRE:
        mem_write((uint8_t*)self + 0xF8, &d.value, sizeof(d.value));
        log_line("TDELAY", "firing at turn %u (due %u) status=%p", turn, d.due, self);
        if (o_TimeDelay) o_TimeDelay(self);
        return;
    }
}

void __fastcall h_SaveScum(void* run, int mode) {
    static LONG volatile swallowed = 0;
    LONG n = InterlockedIncrement(&swallowed);
    uint32_t counter = 0;
    if (run) mem_read((const uint8_t*)run + 0xE0, &counter, sizeof(counter));
    log_line("SCUM", "swallowed save-scum penalty #%ld (mode=%d, counter stays at %u)",
             n, mode, counter);
    // Deliberately does NOT call o_SaveScum.
}

// --- battle Scene::unlocked_update lockstep ---------------------------------
//
// Director::update already runs on a fixed 60 Hz step (delta_time = 1/60), but
// when Application->unlock_framerate is true, ApplicationBase::consume_time
// also runs a residual Director::unlocked_update(residual_dt) per render frame.
// Inside the "Battle" scene that residual tick advances Renderer (swf::MovieClip),
// Animator (on_complete_callback -> CombatAnimationQueue::CompleteCurrent),
// Character::late_unlocked_update (BecomeCorpse) and HitPause on wall-clock dt,
// allowing concurrent animation callbacks (e.g. ForbiddenFrost's
// GainDisorderFromPool_PostCast::OnFinishAbility vs DeathRattle BoomerCatExplode)
// to execute in different orders on peers with different FPS or combat_speed.
//
// Hooking both Director::update and Scene::unlocked_update lets us skip the
// "Battle" scene on variable-FPS Director::unlocked_update passes and step it
// strictly 1:1 at the end of each fixed 60 Hz Director::update with dt = 1/60,
// while InputCore/ControlSet/VirtualMouse (earliest/latest_unlocked_update) and
// all non-Battle scenes stay unlocked at full render FPS.

thread_local bool g_in_fixed_battle_unlocked = false;

bool battle_unlocked_lockstep_active() {
    return tune::kHookBattleUnlocked && net_active() &&
           g_live[T_DirectorUpdate] && g_live[T_SceneUnlockedUpdate] &&
           o_DirectorUpdate != nullptr && o_SceneUnlockedUpdate != nullptr;
}

bool scene_is_battle(const void* scene) {
    if (!scene) return false;
    const uint8_t* str = (const uint8_t*)scene + kScene_Name;
    uint64_t len = 0, cap = 0;
    if (!mem_read(str + 16, &len, sizeof(len)) ||
        !mem_read(str + 24, &cap, sizeof(cap)))
        return false;
    constexpr size_t kBattleLen = sizeof(kScene_Battle) - 1;
    if (len != kBattleLen) return false;
    const uint8_t* chars = str;
    if (cap > 15) {
        const void* heap = nullptr;
        if (!mem_read(str, &heap, sizeof(heap)) || !heap) return false;
        chars = (const uint8_t*)heap;
    }
    char buf[8] = {};
    if (!mem_read(chars, buf, kBattleLen)) return false;
    return memcmp(buf, kScene_Battle, kBattleLen) == 0;
}

void __fastcall h_SceneUnlockedUpdate(void* scene, double dt) {
    if (!g_in_fixed_battle_unlocked && scene &&
        battle_unlocked_lockstep_active() && scene_is_battle(scene)) {
        return;
    }
    o_SceneUnlockedUpdate(scene, dt);
}

void __fastcall h_DirectorUpdate(void* dir) {
    o_DirectorUpdate(dir);
    if (!dir || !battle_unlocked_lockstep_active()) return;

    void** first = nullptr;
    void** last  = nullptr;
    if (!mem_read((const uint8_t*)dir + kDirector_ScenesBegin, &first, sizeof(first)) ||
        !mem_read((const uint8_t*)dir + kDirector_ScenesEnd,   &last,  sizeof(last))  ||
        !first || last < first)
        return;

    const ptrdiff_t count = last - first;
    if (count <= 0 || count > 128) return;

    void* battles[8] = {};
    int   nbattles   = 0;
    for (ptrdiff_t i = 0; i < count; ++i) {
        void* sc = nullptr;
        if (!mem_read(&first[i], &sc, sizeof(sc)) || !sc) continue;
        uint8_t paused = 0, suspended = 0, deleted = 0;
        if (!mem_read((const uint8_t*)sc + kScene_Paused,     &paused,    1) ||
            !mem_read((const uint8_t*)sc + kScene_Suspended,  &suspended, 1) ||
            !mem_read((const uint8_t*)sc + kScene_Destroying, &deleted,   1))
            continue;
        if (deleted || paused || suspended) continue;
        if (scene_is_battle(sc) && nbattles < 8)
            battles[nbattles++] = sc;
    }
    if (!nbattles) return;

    static bool announced = false;
    if (!announced) {
        announced = true;
        log_line_lvl(LogLevel::Trace, "LOCKSTEP",
                     "battle Scene::unlocked_update lockstepped 1:1 with "
                     "Director::update (60 Hz fixed step)");
    }

    constexpr double kFixedDt = 1.0 / 60.0;
    constexpr double kFullPct = 1.0;
    double saved_dt  = kFixedDt;
    double saved_pct = kFullPct;
    mem_read((const uint8_t*)dir + kDirector_DeltaTime,    &saved_dt,  sizeof(saved_dt));
    mem_read((const uint8_t*)dir + kDirector_FramePercent, &saved_pct, sizeof(saved_pct));
    mem_write((uint8_t*)dir + kDirector_DeltaTime,    &kFixedDt, sizeof(kFixedDt));
    mem_write((uint8_t*)dir + kDirector_FramePercent, &kFullPct, sizeof(kFullPct));

    g_in_fixed_battle_unlocked = true;
    for (int i = 0; i < nbattles; ++i) {
        uint8_t paused = 0, suspended = 0, deleted = 0;
        if (mem_read((const uint8_t*)battles[i] + kScene_Paused,     &paused,    1) &&
            mem_read((const uint8_t*)battles[i] + kScene_Suspended,  &suspended, 1) &&
            mem_read((const uint8_t*)battles[i] + kScene_Destroying, &deleted,   1) &&
            !deleted && !paused && !suspended) {
            o_SceneUnlockedUpdate(battles[i], kFixedDt);
        }
    }
    g_in_fixed_battle_unlocked = false;

    mem_write((uint8_t*)dir + kDirector_DeltaTime,    &saved_dt,  sizeof(saved_dt));
    mem_write((uint8_t*)dir + kDirector_FramePercent, &saved_pct, sizeof(saved_pct));
}

// --- phase 5: following the host through the map ---------------------------

void __fastcall h_EnterNode(void* self, void* node) {
    // The client's own clicks are swallowed here; the host's are published.
    // Note there is no "am I replaying this" flag: the injection below calls
    // o_EnterNode, the MinHook trampoline, which bypasses this detour outright.
    bool sent = false;
    if (!follow_on_enter_node(self, node, &sent)) return;
    o_EnterNode(self, node);
}

void __fastcall h_MapUpdate(void* self) {
    o_MapUpdate(self);

    // After the original, not before: the node the host chose should be entered
    // from a map screen that has already finished this frame's update, which is
    // as close as we can get to the native call site (a UI callback fired from
    // inside this same function).
    if (!o_EnterNode) return;
    if (void* node = follow_map_update(self))
        o_EnterNode(self, node);
}

// --- the decision screens --------------------------------------------------
//
// Four hooks, two jobs. The two commit functions both CAPTURE the host's pick
// and SWALLOW the client's -- one splice does both because they are the same
// choke point. The two update ticks exist only so that a choice which arrives
// before this peer's screen is up has somewhere to land.
//
// The commit hooks are the only place in the mod that can DECLINE to run the
// original, and that is the whole point on the client: a click the local player
// made on a screen the host owns must not happen at all.

void __fastcall h_EventChoice(void* cap) {
    if (choice_on_event_commit(cap)) o_EventChoice(cap);
}

void __fastcall h_EventUpdate(void* self) {
    o_EventUpdate(self);
    // After the original, for the same reason h_MapUpdate follows o_MapUpdate:
    // the native click arrives from a UI callback fired inside this update, so
    // injecting here is at the same point in the frame rather than ahead of the
    // screen's own bookkeeping.
    choice_on_event_update(self);
    // ...and the node hash's second sample point. After the choice tick so that
    // an injected choice has already happened: the name at WorldEvent+0x1A10 is
    // written by init and does not change, but sampling last keeps this hook's
    // one ordering rule -- observation follows action -- rather than making the
    // reader work out that it does not matter here.
    nodehash_on_event_screen(self);
}

void __fastcall h_LevelSelect(void* self, void* option) {
    if (choice_on_level_select(self, option)) o_LevelSelect(self, option);
}

void __fastcall h_LevelUpdate(void* self) {
    o_LevelUpdate(self);
    choice_on_level_update(self);
}

void __fastcall h_LevelReroll(void* self) {
    if (choice_on_level_reroll(self)) o_LevelReroll(self);
}

void __fastcall h_AbilityChooserUpdate(void* self) {
    o_AbilityChooserUpdate(self);
    choice_on_ability_chooser_update(self, o_AbilityChooserClose);
}

void __fastcall h_AbilityChooserClose(void* self, int32_t slot) {
    if (choice_on_ability_chooser_close(self, slot)) o_AbilityChooserClose(self, slot);
}

void __fastcall h_ShopBuyItem(void* self, void* shop_item) {
    choice_on_shop_buy(self, shop_item, o_ShopBuyItem);
}

void __fastcall h_ShopUpdate(void* self) {
    o_ShopUpdate(self);
    choice_on_shop_update(self, o_ShopBuyItem, o_ShopExit);
}

void __fastcall h_ShopExit(void* capture) {
    choice_on_shop_exit(capture, o_ShopExit);
}

void __fastcall h_ShopCandyLevel(void* capture) {
    choice_on_shop_candy_level(capture, o_ShopCandyLevel);
}

void __fastcall h_InvItemBoxClick(void* box_ptr) {
    if (choice_on_inv_box_click(box_ptr)) o_InvItemBoxClick(box_ptr);
}

// --- peer cursors ----------------------------------------------------------

void __fastcall h_StatusMenu(void* self) {
    o_StatusMenu(self);

    // After the original, for two reasons that happen to point the same way.
    // The hovered tile at StatusMenu+124 is written BY this function, so before
    // it we would be reading last frame's; and the immediate-mode pieces it
    // submits are this frame's, so ours belong in the same batch rather than
    // trailing the previous one.
    cursor_on_status_menu(self);
}

// --- QoL: the combat menu greys out on a cat this peer does not own --------

void __fastcall h_CombatMenu(void* self) {
    // AROUND the original, not after it, and that is the whole point of the
    // pair. combatlock_enter opens a scope that h_ButtonUpdate acts inside; the
    // original is what walks the bar and calls each button's update, which is
    // the only moment between "the game decided this button's state" and "the
    // game drew it". See mgmp_combatlock.h.
    combatlock_enter(self);
    o_CombatMenu(self);
    combatlock_leave();
}

// The status half of the ability highlight. Swallowed while mgmp_aim is drawing
// another player's aim on a cat this peer does not own -- see the block under
// kCalls in mgmp_addresses.h for what it does and what it cost.
//
// Same scoped shape as h_ButtonUpdate below: outside the window this is one
// load and one branch, and the guard is raised for the duration of a single
// call into the game.
char __fastcall h_HighlightRefresh(void* self) {
    if (aim_highlight_suppressed()) return 0;
    return o_HighlightRefresh(self);
}

// --- house co-op detours ---------------------------------------------------

void __fastcall h_HouseTestInit(void* self, bool a1, bool a2) {
    o_HouseTestInit(self, a1, a2);
    house_on_house_test_init(self, a1, a2);
}

void __fastcall h_HouseCatUpdate(void* self) {
    if (!house_on_housecat_update(self)) return;
    o_HouseCatUpdate(self);
    house_on_housecat_update_post(self);
}

void __fastcall h_HouseCatLateUpdate(void* self) {
    if (!house_on_housecat_late_update(self)) return;
    o_HouseCatLateUpdate(self);
}

void __fastcall h_HouseCatPhysUpdate(void* self) {
    if (!house_on_housecat_physics_update(self)) return;
    o_HouseCatPhysUpdate(self);
    house_on_housecat_physics_update_post(self);
}

void __fastcall h_HouseCatClickUpd(void* self) {
    if (!house_on_click_manager_update(self)) return;
    o_HouseCatClickUpd(self);
    house_on_click_manager_update_post(self);
}

void __fastcall h_HouseCatClickDrop(void* self) {
    if (!house_on_click_manager_drop(self)) return;
    o_HouseCatClickDrop(self);
    house_on_click_manager_drop_post();
}

fn_this o_HouseLayoutSaved = nullptr;
fn_this_ptr o_HouseRoomRemove = nullptr;
fn_this o_HousePassDay = nullptr;

void __fastcall h_HouseLayoutSaved(void* self) {
    house_on_layout_saved_pre();
    o_HouseLayoutSaved(self);
    house_on_layout_saved();
}

void __fastcall h_HouseRoomRemove(void* self, void* cat) {
    if (house_on_room_remove(self, cat)) o_HouseRoomRemove(self, cat);
}

bool __fastcall h_HousePipePlace(void* self, void* cat) {
    if (!house_allows_pipe_placement(cat)) return false;
    bool ok = o_HousePipePlace(self, cat);
    if (ok) house_on_pipe_placed(self, cat);
    return ok;
}

void __fastcall h_HousePipeUpdate(void* self) {
    house_on_pipe_update_pre(self);
    o_HousePipeUpdate(self);
    house_on_pipe_update_post(self);
}

void __fastcall h_NPCMapDonateCat(void* self) {
    house_on_npc_donate_cat_pre(self);
    o_NPCMapDonateCat(self);
    house_on_npc_donate_cat_post(self);
}

void __fastcall h_GlobalProgGainFavor(void* prog, int npc, void* cat, int amount) {
    if (!house_on_gain_favor(prog, npc, cat, amount)) return;
    o_GlobalProgGainFavor(prog, npc, cat, amount);
    house_on_gain_favor_post(prog, npc, cat, amount);
}

bool __fastcall h_ButchBoxPlace(void* self, void* cat) {
    return house_allows_special_placement(cat) && o_ButchBoxPlace(self, cat);
}

void __fastcall h_HousePassDay(void* self) {
    if (house_allows_local_mutations()) o_HousePassDay(self);
}

void __fastcall h_HousePassDayCb(void* self) {
    house_on_pass_day_cb_pre();
    o_HousePassDayCb(self);
    house_on_pass_day_cb_post();
}

void __fastcall h_GoOnAdventureCb(void* self) {
    house_on_go_on_adventure_cb_pre();
    o_GoOnAdventureCb(self);
    house_on_go_on_adventure_cb_post();
}

void __fastcall h_StartAdventureCb(void* self) {
    o_StartAdventureCb(self);
    house_on_start_adventure_cb_post();
}

void __fastcall h_ReturnHouseSuccess(void* self) {
    house_on_return_house_pre(true);
    o_ReturnHouseSuccess(self);
    house_on_return_house_post(true);
}

void __fastcall h_ReturnHouseFail(void* self) {
    house_on_return_house_pre(false);
    o_ReturnHouseFail(self);
    house_on_return_house_post(false);
}

void* __fastcall h_ReturnCatFromAdv(void* self, int64_t cat_id) {
    void* ret = o_ReturnCatFromAdv(self, cat_id);
    house_on_return_cat_from_adv(self, cat_id);
    return ret;
}

void __fastcall h_DoInterstitials(void* queue) {
    house_on_do_interstitials(queue);
    o_DoInterstitials(queue);
}

void __fastcall h_FurniturePoopPop(void* piece) {
    house_on_poop_pop(piece);
}

void __fastcall h_MewDirAutoSaveHouse(void* self) {
    o_MewDirAutoSaveHouse(self);
    house_on_autosave_house();
}

void __fastcall h_GoOnAdventure(void* self, void* map_str, void* collars_vec, void* cat_ids_buf) {
    if (!house_allows_local_mutations()) return;
    house_on_go_on_adventure_pre(self, map_str, collars_vec, cat_ids_buf);
    o_GoOnAdventure(self, map_str, collars_vec, cat_ids_buf);
}

void __fastcall h_DefendHouse(void* self, void* boss_str, void* cat_ids_buf) {
    if (!house_allows_local_mutations()) return;
    house_on_defend_house_pre(self, boss_str, cat_ids_buf);
    o_DefendHouse(self, boss_str, cat_ids_buf);
}

void* __fastcall h_DefendHouseCb(void* self) {
    house_on_defend_house_cb_pre();
    void* ret = o_DefendHouseCb(self);
    house_on_defend_house_cb_post();
    return ret;
}

void* __fastcall h_ContinueHouseBoss(void* self) {
    house_on_continue_house_boss_pre();
    return o_ContinueHouseBoss(self);
}

void __fastcall h_TurnOrderPortrait(void* self) {
    o_TurnOrderPortrait(self);
    combatlock_on_turn_portrait(self);
}

void __fastcall h_ButtonUpdate(void* self) {
    // Fires for every button in the game. Outside a combat-menu tick this is a
    // load and a branch: combatlock_on_button's first test is the scope flag.
    combatlock_on_button(self);
    o_ButtonUpdate(self);

    // AFTER the original, and this one has to be. Button::update recomputes the
    // button's state and pushes it into the SWF before it returns, and
    // Button::Click's own guards read that state -- clicking first would test
    // the previous frame's. It is also where the game's own click would have
    // landed: update dispatches at the bottom of its hover branch.
    //
    // Same trampoline reasoning as everywhere else: Button::Click is a call
    // target, not a hook, so nothing here re-enters this detour.
    savefile_on_button_update(self);

    // The other half of the same idea: Play on the main menu gets a client
    // INTO the host's run, Quit To Menu in the pause sidebar gets it back
    // OUT when the host has left. Same slot, same trampoline reasoning.
    leave_on_button_update(self);
}

// The aim preview turns the acting cat while a decision is held, writing the
// same Character+0x388 the backstab test reads -- under a wall-clock gate, so
// two peers at different frame rates disagree about damage. Snapshot the field,
// let the preview do whatever it likes, put it back. Inert outside a session.
//
// `out` is the caller's TurnAction sret buffer. It is not read or written here
// -- it exists in the signature so that rdx and the returned rax survive the
// detour untouched.
void* __fastcall h_UpdateDecision(void* self, void* out) {
    lockstep_preview_facing_begin(self);
    void* ret = o_UpdateDecision(self, out);
    lockstep_preview_facing_end();

    // AFTER the original, deliberately. The game's own aim preview draws from
    // inside it, so drawing the peer's from here puts the two on the same
    // frame, in the same order, at the same layer -- and on the peer that does
    // NOT own this cat the original drew nothing anyway, because GetChoice was
    // overwritten with "nothing decided" and the type-2 guard never passed.
    aim_on_update_decision(self);
    return ret;
}


// --- phase 5: the client never picks a save file ---------------------------

void __fastcall h_SaveSlotClick(void* ss, int slot, unsigned char play_sound) {
    // Same shape as h_EnterNode, and for the same reason: the client's own pick
    // is swallowed here, and the auto-select below calls o_SaveSlotClick -- the
    // MinHook trampoline -- which bypasses this detour outright, so no
    // "am I injecting" flag is needed.
    if (!savefile_on_slot_click(ss, slot)) return;
    o_SaveSlotClick(ss, slot, play_sound);
}

void __fastcall h_SaveSelUpdate(void* self) {
    o_SaveSelUpdate(self);

    // After the original: the native click arrives from a Button callback fired
    // inside this same update, so entering the slot once it has returned is the
    // same point in the frame rather than a reentrant call into a half-updated
    // screen.
    if (!o_SaveSlotClick) return;
    int slot = savefile_autoselect(self);
    if (slot >= 0) o_SaveSlotClick(self, slot, 0);
}

// The client loads the host's run from its own file rather than from the slot
// the host was playing, so the player's real saves survive a co-op session.
// MewDirector::init takes its filename BY VALUE -- a hidden pointer the callee
// reads and does not own -- so handing it a std::string of ours is exactly as
// valid as the vector element the game would have passed.
void* __fastcall h_MewDirInit(void* self, void* name) {
    if (const void* sub = savefile_redirect_load())
        return o_MewDirInit(self, (void*)sub);
    return o_MewDirInit(self, name);
}

// The two inventory blob accessors. Both bodies are one predicted branch on a
// flag that only mgmp_invsync's own calls ever set -- every OTHER blob in the
// save file passes through here too, and rewriting those would be rewriting the
// save. When the intercept returns true it has already destroyed the key
// string, because the function we are standing in for would have.
//
// Returning null is safe: sub_14022C4D0 and sub_14022C620 both tail into
// std::string::_Tidy_deallocate, whose return value is junk, and no call site
// of either reads it.
void* __fastcall h_SFStoreBlob(void* self, void* key, void* bs) {
    if (invsync_intercept_store(key, bs)) return nullptr;
    return o_SFStoreBlob(self, key, bs);
}

void* __fastcall h_SFLoadBlob(void* self, void* key, void* bs) {
    if (invsync_intercept_load(key, bs)) return nullptr;
    return o_SFLoadBlob(self, key, bs);
}

void __fastcall h_FrameBegin(void* self) {
    // The network is pumped here rather than at a turn boundary so messages
    // keep arriving while a brain is polled -- a peer's decision has to be able
    // to land in the middle of our wait for it, not only between turns.
    session_update();

    o_FrameBegin(self);
}

// ---- installation --------------------------------------------------------

struct Binding {
    Target target;
    void*  detour;
    void** original;
};

const Binding kBindings[] = {
    { T_InitSystems, (void*)&h_InitSystems, (void**)&o_InitSystems },
    { T_NextTurn,    (void*)&h_NextTurn,    (void**)&o_NextTurn    },
    { T_GetChoice,   (void*)&h_GetChoice,   (void**)&o_GetChoice   },
    { T_PlayerOnRequestAction, (void*)&h_PlayerOnRequestAction, (void**)&o_PlayerOnRequestAction },
    { T_OnSpawnCharacter, (void*)&h_OnSpawnCharacter, (void**)&o_OnSpawnCharacter },
    { T_DoAction,    (void*)&h_DoAction,    (void**)&o_DoAction    },
    { T_Trigger,     (void*)&h_Trigger,     (void**)&o_Trigger     },
    { T_BeginTurn,   (void*)&h_BeginTurn,   (void**)&o_BeginTurn   },
    { T_EndTurn,     (void*)&h_EndTurn,     (void**)&o_EndTurn     },
    { T_FrameBegin,  (void*)&h_FrameBegin,  (void**)&o_FrameBegin  },
    { T_ApplyAction, (void*)&h_ApplyAction, (void**)&o_ApplyAction },
    { T_ReceiveDamage, (void*)&h_ReceiveDamage, (void**)&o_ReceiveDamage },
    { T_ReceiveDamagePassives, (void*)&h_ReceiveDamagePassives, (void**)&o_ReceiveDamagePassives },
    { T_OnElementInfluence, (void*)&h_OnElementInfluence, (void**)&o_OnElementInfluence },
    { T_IsBackstab, (void*)&h_IsBackstab, (void**)&o_IsBackstab },

    { T_MapUpdate,   (void*)&h_MapUpdate,   (void**)&o_MapUpdate   },
    { T_EnterNode,   (void*)&h_EnterNode,   (void**)&o_EnterNode   },

    { T_StatusMenuUpdate, (void*)&h_StatusMenu, (void**)&o_StatusMenu },

    { T_EventChoice,  (void*)&h_EventChoice, (void**)&o_EventChoice },
    { T_EventUpdate,  (void*)&h_EventUpdate, (void**)&o_EventUpdate },
    { T_LevelSelect,  (void*)&h_LevelSelect, (void**)&o_LevelSelect },
    { T_LevelUpdate,  (void*)&h_LevelUpdate, (void**)&o_LevelUpdate },
    { T_LevelReroll,  (void*)&h_LevelReroll, (void**)&o_LevelReroll },
    { T_AbilityChooserUpdate, (void*)&h_AbilityChooserUpdate, (void**)&o_AbilityChooserUpdate },
    { T_AbilityChooserClose,  (void*)&h_AbilityChooserClose,  (void**)&o_AbilityChooserClose  },
    { T_ShopBuyItem,  (void*)&h_ShopBuyItem, (void**)&o_ShopBuyItem },
    { T_ShopUpdate,   (void*)&h_ShopUpdate, (void**)&o_ShopUpdate },
    { T_ShopExit,     (void*)&h_ShopExit, (void**)&o_ShopExit },
    { T_ShopCandyLevel, (void*)&h_ShopCandyLevel, (void**)&o_ShopCandyLevel },
    { T_InvItemBoxClick, (void*)&h_InvItemBoxClick, (void**)&o_InvItemBoxClick },

    { T_SaveSelUpdate,  (void*)&h_SaveSelUpdate,  (void**)&o_SaveSelUpdate  },
    { T_SaveSlotClick,  (void*)&h_SaveSlotClick,  (void**)&o_SaveSlotClick  },
    { T_MewDirectorInit,(void*)&h_MewDirInit,     (void**)&o_MewDirInit     },

    { T_SFStoreBlob,    (void*)&h_SFStoreBlob, (void**)&o_SFStoreBlob },
    { T_SFLoadBlob,     (void*)&h_SFLoadBlob,  (void**)&o_SFLoadBlob  },

    { T_CombatMenuUpdate, (void*)&h_CombatMenu,   (void**)&o_CombatMenu   },
    { T_ButtonUpdate,     (void*)&h_ButtonUpdate, (void**)&o_ButtonUpdate },
    { T_TurnOrderPortraitUpdate, (void*)&h_TurnOrderPortrait, (void**)&o_TurnOrderPortrait },
    { T_HighlightRefresh, (void*)&h_HighlightRefresh, (void**)&o_HighlightRefresh },
    { T_UpdateDecision,   (void*)&h_UpdateDecision, (void**)&o_UpdateDecision },

    { T_SaveScumPenalty, (void*)&h_SaveScum, (void**)&o_SaveScum },
    { T_TimeDelayTick,   (void*)&h_TimeDelay, (void**)&o_TimeDelay },
    { T_DirectorUpdate,      (void*)&h_DirectorUpdate,      (void**)&o_DirectorUpdate      },
    { T_SceneUnlockedUpdate, (void*)&h_SceneUnlockedUpdate, (void**)&o_SceneUnlockedUpdate },

    { T_HouseTestInit,      (void*)&h_HouseTestInit,      (void**)&o_HouseTestInit      },
    { T_HouseCatUpdate,     (void*)&h_HouseCatUpdate,     (void**)&o_HouseCatUpdate     },
    { T_HouseCatLateUpdate, (void*)&h_HouseCatLateUpdate, (void**)&o_HouseCatLateUpdate },
    { T_HouseCatPhysUpdate, (void*)&h_HouseCatPhysUpdate, (void**)&o_HouseCatPhysUpdate },
    { T_HouseCatClickUpd,   (void*)&h_HouseCatClickUpd,   (void**)&o_HouseCatClickUpd   },
    { T_HouseCatClickDrop,  (void*)&h_HouseCatClickDrop,  (void**)&o_HouseCatClickDrop  },
    { T_HouseLayoutSaved,   (void*)&h_HouseLayoutSaved,   (void**)&o_HouseLayoutSaved   },
    { T_HouseRoomRemove,    (void*)&h_HouseRoomRemove,    (void**)&o_HouseRoomRemove    },
    { T_HousePipePlace,     (void*)&h_HousePipePlace,     (void**)&o_HousePipePlace     },
    { T_HousePipeUpdate,    (void*)&h_HousePipeUpdate,    (void**)&o_HousePipeUpdate    },
    { T_NPCMapDonateCat,    (void*)&h_NPCMapDonateCat,    (void**)&o_NPCMapDonateCat    },
    { T_GlobalProgGainFavor,(void*)&h_GlobalProgGainFavor,(void**)&o_GlobalProgGainFavor},
    { T_ButchBoxPlace,      (void*)&h_ButchBoxPlace,      (void**)&o_ButchBoxPlace      },
    { T_FurniturePoopPop,   (void*)&h_FurniturePoopPop,   (void**)&o_FurniturePoopPop   },
    { T_MewDirAutoSaveHouse,(void*)&h_MewDirAutoSaveHouse,(void**)&o_MewDirAutoSaveHouse},
    { T_HousePassDay,       (void*)&h_HousePassDay,       (void**)&o_HousePassDay       },
    { T_HousePassDayCb,     (void*)&h_HousePassDayCb,     (void**)&o_HousePassDayCb     },
    { T_GoOnAdventureCb,    (void*)&h_GoOnAdventureCb,    (void**)&o_GoOnAdventureCb    },
    { T_StartAdventureCb,   (void*)&h_StartAdventureCb,   (void**)&o_StartAdventureCb   },
    { T_ReturnHouseSuccess, (void*)&h_ReturnHouseSuccess, (void**)&o_ReturnHouseSuccess },
    { T_ReturnHouseFail,    (void*)&h_ReturnHouseFail,    (void**)&o_ReturnHouseFail    },
    { T_ReturnCatFromAdv,   (void*)&h_ReturnCatFromAdv,   (void**)&o_ReturnCatFromAdv   },
    { T_DoInterstitials,    (void*)&h_DoInterstitials,    (void**)&o_DoInterstitials    },
    { T_GoOnAdventure,      (void*)&h_GoOnAdventure,      (void**)&o_GoOnAdventure      },
    { T_DefendHouse,        (void*)&h_DefendHouse,        (void**)&o_DefendHouse        },
    { T_DefendHouseCb,      (void*)&h_DefendHouseCb,      (void**)&o_DefendHouseCb      },
    { T_ContinueHouseBoss,  (void*)&h_ContinueHouseBoss,  (void**)&o_ContinueHouseBoss  },
};

// Install one binding. Returns true only if it went live on THIS call, so a
// caller can count what it actually added.
//
// `announce_off` separates the two passes. The startup pass lists every hook it
// did not install, because that banner is meant to be a complete inventory of
// what this process is running. The late pass (hooks_install_late) is only
// interested in what it managed to add -- repeating the "off by default" lines
// there would print the same inventory twice.
bool install_one(const Binding& b, bool announce_off) {
    const TargetDesc& t = kTargets[b.target];

    // Already live. The late pass walks the whole table, so this is the normal
    // case there rather than an error.
    if (b.target >= 0 && b.target < T_COUNT && g_live[b.target]) return false;

    if (!config().hook[b.target]) {
        if (announce_off) {
            log_raw("  [-] %-9s %s (off by default)", t.name, t.symbol);
        }
        return false;
    }

    void*  detour   = b.detour;
    void** original = b.original;
    if (!detour || !original) {
        log_raw("  [!] %-9s no detour bound", t.name);
        return false;
    }

    // Resolved by signature, not by RVA. Zero means it did not resolve at
    // all, and resolve_init has already said so and decided whether that
    // was survivable -- here it is simply a hook we do not install.
    void* addr = (void*)addr_of(b.target);
    if (!addr) {
        log_raw("  [!] %-9s unresolved -- not hooking", t.name);
        return false;
    }
    MH_STATUS s = MH_CreateHook(addr, detour, original);
    if (s != MH_OK) {
        log_raw("  [!] %-9s MH_CreateHook failed (%d) at %p", t.name, (int)s, addr);
        return false;
    }
    s = MH_EnableHook(addr);
    if (s != MH_OK) {
        log_raw("  [!] %-9s MH_EnableHook failed (%d) at %p", t.name, (int)s, addr);
        return false;
    }
    log_raw("  [+] %-9s %p  %s", t.name, addr, t.symbol);
    if (b.target >= 0 && b.target < T_COUNT) g_live[b.target] = true;
    return true;
}

} // namespace

bool hooks_verify_module(uintptr_t base, char* err, size_t err_size) {
    g_base = base;

    const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*)base;
    const IMAGE_NT_HEADERS64* nt = (const IMAGE_NT_HEADERS64*)(base + dos->e_lfanew);
    uint32_t size_of_image = nt->OptionalHeader.SizeOfImage;

    // A DIFFERENT BUILD IS NO LONGER A REASON TO REFUSE.
    //
    // This used to return false here, which meant that on the day the game
    // patched, the mod would not even attempt to load -- the signature
    // machinery below would never get to run, and the one mechanism built to
    // survive an update would be skipped by the check guarding it. The size is
    // still worth stating, because it tells the reader of a log which build
    // produced it, but it decides nothing.
    if (size_of_image != kExpectedSizeOfImage) {
        log_raw("[~] SizeOfImage 0x%X != the pinned 0x%X -- this is NOT the build "
                "the signatures were generated from. Resolving by signature.",
                size_of_image, kExpectedSizeOfImage);
    }

    // Everything now hangs off this: it resolves all 49 addresses, reports any
    // that moved, and returns false only when something lockstep cannot be
    // correct without has gone missing entirely.
    if (!resolve_init(base)) {
        _snprintf_s(err, err_size, _TRUNCATE,
                    "a critical hook target could not be resolved by signature");
        return false;
    }
    return true;
}

int hooks_install() {
    if (MH_Initialize() != MH_OK) {
        log_raw("  [!] MH_Initialize failed");
        return -1;
    }

    catsync_set_base(g_base);
    invsync_set_base(g_base);
    runhist_set_base(g_base);
    nodehash_set_base(g_base);
    aim_set_base(g_base);
    lockstep_set_base(g_base);
    cursor_set_base(g_base);
    choice_set_base(g_base);
    savefile_set_base(g_base);
    leave_set_base(g_base);
    overlay_set_base(g_base);
    house_set_base(g_base);

    int installed = 0;
    for (const Binding& b : kBindings)
        if (install_one(b, /*announce_off=*/true)) ++installed;
    house_set_do_interstitials_orig((void*)o_DoInterstitials);
    house_set_go_on_adventure_orig((void*)o_GoOnAdventure);
    house_set_defend_house_orig((void*)o_DefendHouse);
    house_set_poop_pop_orig((void*)o_FurniturePoopPop);
    house_set_autosave_orig((void*)o_MewDirAutoSaveHouse);
    house_set_gain_favor_orig((void*)o_GlobalProgGainFavor);

    // After every hook is known, not before: a feature that is only safe while
    // another hook runs has to be told, and aim_set_base ran above -- before
    // anything was installed -- so it could not have asked then.
    aim_on_hooks_installed();
    return installed;
}

int hooks_install_late() {
    int installed = 0;
    for (const Binding& b : kBindings)
        if (install_one(b, /*announce_off=*/false)) ++installed;

    // Re-asked for the same reason it is asked at startup, and it MATTERS here:
    // T_HighlightRefresh is one of the hooks this pass exists to add, and
    // mgmp_aim refuses to call the ability highlight without it. Skipping this
    // would leave the aim preview permanently disarmed in exactly the session
    // that just fixed its hooks.
    if (installed) {
        house_set_defend_house_orig((void*)o_DefendHouse);
        aim_on_hooks_installed();
    }
    return installed;
}

bool hooks_is_live(int target) {
    return target >= 0 && target < T_COUNT && g_live[target];
}

void hooks_uninstall() {
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
}

} // namespace mgmp
