// mgmp_addresses.h -- hook targets, pinned to one exact build.
//
//   Mewgenics.exe
//   SHA256      4127cd6a792ae528bca6f65a8873dd61789591937d87656c2b586a5e30eb77ea
//   imagebase   0x140000000
//   SizeOfImage 0x1574000
//
// Every RVA below was read out of Mewgenics.exe.i64 for that build. The 16-byte
// prologue signature is the guard: if the bytes at an RVA don't match, the build
// is not the one these addresses were derived from and we refuse to hook rather
// than splicing a jump into the middle of some unrelated function.
#pragma once

#include <cstdint>
#include <cstring>

namespace mgmp {

enum Target : int {
    T_InitSystems = 0,   // glaiel::ApplicationBase::initSystems()
    T_NextTurn,          // glaiel::TurnControl::NextTurn()
    T_GetChoice,         // glaiel::Brain::GetChoice() -> TurnAction (by value)
    T_DoAction,          // glaiel::Character::DoAction(TurnAction, bool)
    T_Trigger,           // glaiel::Ability::trigger(TurnAction)
    T_BeginTurn,         // glaiel::Character::BeginTurn(int)
    T_EndTurn,           // glaiel::Character::EndTurn()
    T_FrameBegin,        // glaiel::ApplicationBase::FrameBegin()  -- off by default
    T_ApplyAction,       // glaiel::TurnControl::ApplyTurnAction(TurnAction)

    // --- phase 5: the meta layer -----------------------------------------
    T_MapUpdate,         // glaiel::MapScreen::update()   -- the follow tick
    T_EnterNode,         // glaiel::MapScreen::EnterNode(MapScreen*, MapNode*)
    T_SaveSelUpdate,     // glaiel::SaveSelection::update() -- the auto-continue tick
    T_SaveSlotClick,     // SaveSelection "continue save slot N"
    T_MewDirectorInit,   // glaiel::MewDirector::init(std::string savefile)

    // --- the run inventory -----------------------------------------------
    // These two are the MewSaveFile blob accessors. They are hooked NOT to
    // observe the game but to divert our own calls: the inventory serializer
    // has no seam that hands us bytes, so we call the game's bucket driver and
    // intercept the store/load it makes at the bottom. See mgmp_invsync.h.
    T_SFStoreBlob,       // MewSaveFile::Store(key, ByteStream&) -- host capture
    T_SFLoadBlob,        // MewSaveFile::Load(key, ByteStream&)  -- client supply

    // --- peer cursors ----------------------------------------------------
    T_StatusMenuUpdate,  // glaiel::StatusMenu::update -- the battle HUD tick

    // --- the decision screens (choice replication) ------------------------
    // The meta layer's command boundaries. Both screens offer a 240-byte-stride
    // option array and commit through a single function, so one hook per screen
    // both CAPTURES the host's pick and SWALLOWS the client's.
    T_EventChoice,       // sub_140937F30 -- WorldEvent option commit
    T_EventUpdate,       // glaiel::WorldEvent::update (slot 10) -- the apply tick
    T_LevelSelect,       // glaiel::LevelUpScreen::select_option(LevelUpOption)
    T_LevelUpdate,       // glaiel::LevelUpScreen::update (slot 9) -- apply tick

    // --- the hooks that CHANGE the game rather than observing it ---------
    T_SaveScumPenalty,   // ApplySaveScumPenalty(RunState*, int) -- no-op'd
    T_TimeDelayTick,     // TimeDelayStatusApplication vtable slot 11 -- the
                         // dt countdown, converted to a turn countdown

    // --- QoL: grey the combat menu out on a cat this peer does not own -----
    T_CombatMenuUpdate,  // glaiel::CombatMenu::update -- the ability bar tick
    T_ButtonUpdate,      // glaiel::Button::update (slot 11) -- scoped to the
                         // buttons the tick above drives, see mgmp_combatlock.h
    T_UpdateDecision,    // glaiel::Brain::UpdateDecision -- freezes the aim
                         // preview's write to Character+0x388, which is
                         // simulation state that backstab damage reads.
    T_HighlightRefresh,  // sub_140151CE0 -- the status half of the ability
                         // highlight. Swallowed, and ONLY while this peer is
                         // drawing another player's aim. See mgmp_aim.h.

    // --- host-authoritative house co-op (mgmp_house.h) -------------------
    T_HouseTestInit,     // glaiel::HouseTest::init(bool, bool)
    T_HouseCatUpdate,    // glaiel::HouseCat::update()
    T_HouseCatLateUpdate,// glaiel::HouseCat::late_update()
    T_HouseCatPhysUpdate,// glaiel::HouseCatPhysics::update()
    T_HouseCatClickUpd,  // glaiel::HouseCatClickManager::update()
    T_HouseCatClickDrop, // glaiel::HouseCatClickManager::drop()
    T_HouseLayoutSaved,  // FurnitureBuildingUI close callback
    T_HouseRoomRemove,   // CatPlacementArea::remove_cat
    T_HousePassDay,      // House::PassDay()
    T_HousePassDayCb,    // House::PassDay::<lambda_1>::operator()
    T_GoOnAdventureCb,   // MewDirector::GoOnAnAdventure::<lambda_1>::operator()
    T_StartAdventureCb,  // MewDirector::StartAdventure::<lambda_1>::operator()
    T_ReturnHouseSuccess,// MewDirector::ReturnToHouseSuccess_Internal()
    T_ReturnHouseFail,   // MewDirector::ReturnToHouseFail()
    T_ReturnCatFromAdv,  // House::ReturnCatFromAdventure(int64_t)
    T_DoInterstitials,   // glaiel::DoInterstitialsInternal(InterstitialQueue)
    T_GoOnAdventure,     // MewDirector::GoOnAnAdventure(map, collars, cats)
    T_ReceiveDamage,     // glaiel::Character::ReceiveDamage(const DamageInstance&)
    T_ReceiveDamagePassives,
    T_OnElementInfluence,
    T_IsBackstab,
    T_HousePipePlace,
    T_ButchBoxPlace,
    T_FurniturePoopPop,  // glaiel::FurniturePiece::PoopPop()
    T_MewDirAutoSaveHouse,// glaiel::MewDirector::AutoSaveHouse()
    T_TurnOrderPortraitUpdate, // glaiel::TurnOrderPortrait::update()
    T_PlayerOnRequestAction,   // glaiel::PlayerBrain::OnRequestAction() -> TurnAction
    T_LevelReroll,             // glaiel::LevelUpScreen::Reroll()
    T_ShopBuyItem,             // glaiel::Shop::BuyItem(ShopItem&)
    T_InvItemBoxClick,         // glaiel::InventoryItemBox::click::lambda_1
    T_DirectorUpdate,          // glaiel::Director::update() -- fixed 60 Hz tick
    T_SceneUnlockedUpdate,     // glaiel::Scene::unlocked_update(double)
    T_ShopUpdate,
    T_ShopExit,               // Shop::initShop exit button lambda
    T_ShopCandyLevel,         // candy transition callback
    T_OnSpawnCharacter,       // glaiel::Character::OnSpawnCharacter(Character*, Ability*)
    T_HousePipeUpdate,        // glaiel::HousePipe::update()
    T_NPCMapDonateCat,        // glaiel::NPCMapDrawer::DonateCat()
    T_GlobalProgGainFavor,    // glaiel::GlobalProgressionData::GainFavor(NPC, CatData*, int)
    T_AbilityChooserUpdate,   // glaiel::AbilityChooser::update()
    T_AbilityChooserClose,    // glaiel::AbilityChooser::close(int)
    T_DefendHouse,            // glaiel::MewDirector::DefendHouse(boss, cats)
    T_DefendHouseCb,          // glaiel::MewDirector::DefendHouse::<lambda_1>::operator()
    T_ContinueHouseBoss,      // glaiel::MewDirector::ContinueAdventure::<lambda_1>::operator()
    T_COUNT
};

struct TargetDesc {
    uint32_t    rva;
    const char* name;      // short tag used in the log
    const char* symbol;    // full symbol, for the startup banner
};

// Order must match enum Target.
static const TargetDesc kTargets[T_COUNT] = {
    { 0x009B5380, "INIT",     "glaiel::ApplicationBase::initSystems" },

    { 0x008E3C60, "NEXTTURN", "glaiel::TurnControl::NextTurn" },

    { 0x00138590, "CHOICE",   "glaiel::Brain::GetChoice" },

    { 0x0010E550, "DOACTION", "glaiel::Character::DoAction" },

    { 0x000320A0, "TRIGGER",  "glaiel::Ability::trigger" },

    { 0x0010A9B0, "BEGINTURN","glaiel::Character::BeginTurn" },

    { 0x0010BC60, "ENDTURN",  "glaiel::Character::EndTurn" },

    // Hot: one call per frame. Off by default, throttled by frame_log_every.
    // Kept because it is the cheapest end-to-end proof that the hook path works
    // without having to reach a battle, and because a frame fence is on the
    // roadmap anyway.
    { 0x009B7870, "FRAME",    "glaiel::ApplicationBase::FrameBegin" },

    // The command boundary. Every decision -- ability use, end turn, and the
    // std::function kind -- is queued by TurnControl::QueueDecision and lands
    // here exactly once. Character::DoAction only sees the ability case, which
    // is why an end-turn does not show up there.
    { 0x008E4DE0, "APPLY",    "glaiel::TurnControl::ApplyTurnAction" },

    // glaiel::MapScreen::update -- virtual-only (0 code xrefs; its two data
    // xrefs are one vftable at 0x140F0D100 and .pdata), 0x1B9E bytes and
    // uniquely named, so not an ICF-folding candidate. Hooked for two reasons:
    // it is the only reliable source of a live MapScreen* on a peer that has
    // not clicked anything, and its tail is the safest place to inject the
    // host's node choice -- the native call arrives from a UI callback fired
    // inside this same update, so injecting here is a few frames later at the
    // same point in the frame rather than from an unrelated thread.
    { 0x0038F3A0, "MAPUPD",   "glaiel::MapScreen::update" },

    // glaiel::MapScreen::EnterNode(MapScreen*, MapNode*) -- THE META-LAYER
    // COMMAND BOUNDARY, and the reason the map half of phase 5 is tractable at
    // all. Exactly one code caller (a std::function _Do_call at 0x14039A5B0,
    // reached only from a UI vftable) and its only data xref is .pdata unwind
    // info, so it is not virtual: every map decision passes through here once,
    // the same shape that made TurnControl::ApplyTurnAction work.
    //
    // Its prologue also settles a question this project had only measured:
    //     movups xmm0, [rdi+118h] ; movups [TLS+0x178], xmm0
    //     movups xmm1, [rdi+128h] ; movups [TLS+0x188], xmm1
    // Every MapNode carries its own 32-byte xoshiro256 seed at +0x118 (written
    // by MapScreen::generate_map @ 0x14021C558), and entering the node copies
    // it into the simulation stream. THAT is why "entering a battle does not
    // re-seed" and why two peers that had drifted apart at the menu agreed by
    // the first turn boundary. The protocol therefore never sends a seed --
    // entering the same node is what makes the streams equal.
    //
    // Caveat worth knowing before trusting it: the FIRST thing it does is
    // SDL_GetScancodeFromKey(SDLK_LSHIFT) and, if shift is down, tail-call
    // sub_1403923F0 instead. That is local keyboard state inside a command
    // boundary, so a client holding shift takes a different path than the host.
    { 0x00391C20, "ENTERNODE","glaiel::MapScreen::EnterNode(MapScreen*,MapNode*)" },

    // glaiel::SaveSelection::update -- virtual (its only .rdata xref is slot 10
    // of the SaveSelection vftable at 0x140EDFD38; everything else is .pdata),
    // 0xD10 bytes and uniquely named, so not an ICF-folding candidate. It is
    // the only reliable source of a live SaveSelection* on a peer that has not
    // clicked anything, and its tail is where the client's slot choice is
    // injected -- the native click arrives from a Button callback fired inside
    // this same update, so injecting here is the same point in the frame.
    { 0x001BB780, "SAVESEL",  "glaiel::SaveSelection::update" },

    // sub_1401BCE90 -- THE SAVE-FILE COMMAND BOUNDARY, and the counterpart of
    // MapScreen::EnterNode one screen earlier:
    //
    //     ContinueSlot(SaveSelection* this, int slot, bool play_sound)
    //
    // Every route from the save-selection screen into a run passes through it.
    // Two callers, both Button callbacks (sub_1401BBA70 -- which plays
    // "SaveFile_Continue" and sets the slot's SWF state to _DEFAULT before
    // calling this -- and sub_1401BE840); its only data xref is .pdata unwind
    // info, so it is not virtual.
    //
    // What it does with the slot index is the useful part. It packs
    // {SaveSelection*, int slot} into the capture of the ContinueFile
    // transition lambda, and when that transition completes (sub_1401BFD10)
    // the lambda reads:
    //
    //     mov  rdi, [rcx+8]        ; the SaveSelection
    //     movsxd rbx, [rcx+10h]    ; the slot
    //     shl  rbx, 5              ; * sizeof(std::string)
    //     add  rbx, [rdi+38h]      ; + SaveSelection's name vector
    //     ...
    //     call sub_1401BD780       ; CreateMewDirector(scene, parent, &name)
    //
    // So SaveSelection+0x38 is a std::vector<std::string> of the slot
    // filenames -- "steamcampaign01.sav" and friends, assigned three at a time
    // by SaveSelection::init -- and MewDirector::init(std::string) is what
    // finally opens one. Calling this function with a slot index IS clicking
    // that slot, which is how the client is put on the host's save without a
    // human touching the screen.
    { 0x001BD8B0, "SAVESLOT", "glaiel::SaveSelection::ContinueSlot(int,bool)" },

    // glaiel::MewDirector::init(std::string) -- the function that finally opens
    // a save file, reached only as CreateMewDirector(scene, parent, &name) from
    // the ContinueFile transition. Hooked for ONE job on the client: to swap
    // which file is opened.
    //
    // WHY THAT IS SAFE, from the signature alone. The parameter is taken BY
    // VALUE, so under the MSVC x64 ABI it arrives as a hidden pointer that the
    // callee may read but does not own -- the caller destroys it. The game
    // proves this itself: sub_1401BD780 passes &names[slot], a live element of
    // the SaveSelection's own vector, and the SaveSelection's scene is marked
    // for destruction two instructions earlier. If init retained that pointer
    // it would dangle in the shipped game. So it copies, and a pointer to a
    // 32-byte std::string image on our own side is exactly as valid as the
    // pointer the game passes.
    //
    // That one substitution is what keeps the client's own saves intact: the
    // host's run is written to a filename the game otherwise never uses, and
    // this redirects the load to it, instead of overwriting whichever
    // steamcampaignNN.sav the host happened to be playing.
    { 0x003A6B90, "MEWDIR",   "glaiel::MewDirector::init(std::string)" },

    // sub_14022C4D0 -- MewSaveFile::Store(std::string key, ByteStream&). The
    // bottom of the inventory WRITE path:
    //
    //   sub_1402E10D0 (driver) -> sub_1402E15B0 (one bucket) ->
    //   sub_14022CBD0 (serialize the item vector into a fresh ByteStream) ->
    //   THIS (hand the finished blob to the sqlite "files" table)
    //
    // Hooked so that the host can call the game's own bucket serializer and
    // take the bytes at the bottom instead of letting them reach sqlite. The
    // blob is read straight off the ByteStream argument, which arrives in
    // WRITE mode from that path -- len at +0x0C, buffer at +0x10. (It also
    // accepts a read-mode stream, +0x24/+0x18, which is the branch the client
    // uses to push bytes back in if suppression is ever turned off.)
    //
    // NOTE it takes the key std::string BY VALUE and destroys it, exactly like
    // MewDirector::init takes its filename. Suppressing the call therefore
    // means destroying that string ourselves or leaking 32 bytes of the GAME's
    // heap per bucket per push -- which is what C_GameStrDtor is for.
    { 0x0022CF40, "SFSTORE",  "glaiel::MewSaveFile::Store(std::string,ByteStream&)" },

    // sub_14022C620 -- the exact mirror, and the bottom of the READ path:
    //
    //   sub_1402E1370 (driver) -> sub_1402E1740 (one bucket) ->
    //   sub_14022DDF0 (deserialize a ByteStream into item records) ->
    //   THIS (glaiel::SQLSaveFile::Retrieve into that ByteStream)
    //
    // Its success path is the template for what the client's supply hook does:
    //
    //   if (bs[+0x20]) free(bs[+0x18]);   // drop a read buffer it owned
    //   bs[+0x18] = block;  bs[+0x24] = len;  bs[+0x20] = 1;
    //   bs[+0x00] = 0;                    // mode <- READ
    //   bs[+0x28] = 0;                    // read pos (and write pos)
    //
    // We do the same with our own pointer and bs[+0x20] left at 0, so the game
    // reads our buffer and never frees it -- the borrowing trick mgmp_catsync
    // already relies on. A miss leaves the stream in write mode with length 0,
    // which sub_14022DDF0 correctly reads as "empty bucket", so supplying an
    // empty bucket needs nothing more than mode 0 and length 0.
    { 0x0022D090, "SFLOAD",   "glaiel::MewSaveFile::Load(std::string,ByteStream&)" },

    // sub_140817320 -- glaiel::StatusMenu::update, slot 11 of the StatusMenu
    // vftable at 0x141118CD8. THE BATTLE HUD TICK, and the only hook the peer
    // cursors need -- it is simultaneously where the local cursor is READ and
    // where the remote ones are DRAWN.
    //
    // Reading. StatusMenu caches the board tile under the mouse at +124 (an
    // unaligned qword, packed iVec2D) every frame, right after bounds-checking
    // it against the grid at +72 (width +184, height +188) and hiding both of
    // its own cursor pips when it falls outside. So the mouse -> isometric tile
    // projection never has to be reimplemented; the game does it and leaves the
    // answer in a field.
    //
    // Drawing. Its own two pips (RendererIso components at +80 and +88, built
    // by StatusMenu::init from the animations "GroundMouseCursorPip" and
    // "MouseCursorPip3D") are the local player's, one per peer is not an option
    // -- but update also submits IMMEDIATE-MODE pieces through the same
    // ImmediateModeGameUI that Brain::UpdateDecision draws its "target" cursor
    // on, and those cost nothing to add. See mgmp_cursor.h.
    //
    // Virtual-only and safe to splice: 14849 bytes, its sole .rdata xref is
    // that one vtable slot and everything else is .pdata unwind info, so it is
    // not ICF-folded with anything and is never called non-virtually.
    { 0x0081AEE0, "STATUSMENU", "glaiel::StatusMenu::update (slot 11)" },

    // sub_140937F30 -- THE WORLD-EVENT COMMAND BOUNDARY. Three statements, and
    // the middle one IS the choice:
    //
    //     *(u8*)(MewDirector + 1812) = 1;                 // a choice was made
    //     *(void**)(WorldEvent + 256) = capture[2];       // the chosen option
    //     return sub_14091AA00(WorldEvent);               // run it
    //
    // capture is {vftable, WorldEvent*, option entry*} and the entry is an
    // element of the 240-byte-stride array at WorldEvent+224..+232 -- so the
    // host's pick is an index, and injecting one is synthesising 24 bytes.
    //
    // Two xrefs: the single code caller inside setupActionChoice__inner_1, and
    // one _Func_impl vftable (it doubles as a lambda body). Splicing the
    // function catches both routes.
    //
    // NOTE the prologue is `mov rax, cs:qword_1413D1970` -- a 7-byte
    // RIP-relative load. MinHook relocates it into the trampoline correctly,
    // but it is the reason this signature does not look like the others.
    { 0x0093C1C0, "EVTCHOICE","glaiel::WorldEvent option commit (sub_140937F30)" },

    // glaiel::WorldEvent::update -- vtable slot 10, virtual-only (its only
    // .rdata xref is that slot). The client's apply tick: a CHOICE can arrive
    // before this peer's event screen exists, so it is held and applied from
    // here, where a live WorldEvent* is the `this` pointer.
    { 0x00916340, "EVTUPD",   "glaiel::WorldEvent::update (slot 10)" },

    // glaiel::LevelUpScreen::select_option(LevelUpOption) -- non-virtual, two
    // code callers, and BOTH of them are the button handlers
    // (sub_140386810 / sub_140386CE0), which resolve
    //     *(LevelUpScreen+864) + 240 * index
    // and copy-construct the option before calling in. Hooking here catches
    // both banks of buttons with one splice.
    //
    // The option arrives as a COPY, not a pointer into the array, so the host
    // recovers the index by matching content (type at +0, name at +200) rather
    // than by pointer arithmetic.
    { 0x003835D0, "LVLSELECT","glaiel::LevelUpScreen::select_option(LevelUpOption)" },

    // glaiel::LevelUpScreen::update -- vtable slot 9. LevelUpScreen has NO
    // update at the slot StatusMenu and WorldEvent use; slots 10/11/12 are all
    // the ICF-folded empty virtual, and slot 9 is the only per-frame body it
    // owns. Same job as EVTUPD: hold a CHOICE until there is a live screen.
    { 0x00383210, "LVLUPD",   "glaiel::LevelUpScreen::update (slot 9)" },


    // sub_1408DD9C0 -- the save-scum penalty. Not a guess: the ONLY write it
    // makes to the run object is `++*(u32*)(run+0xE0)`, the scum counter, and
    // every other reference to that object in its 4124 bytes is a read of that
    // same counter to pick an escalation tier (1, 2, 3, >=100). Everything else
    // it does is bump per-cat penalty fields and queue the Steven NPC scripts
    // ("steven_savescum_100", "steven_savescum_houseboss_100"). void return,
    // both call sites in MewDirector::ContinueAdventure, and its only data xref
    // is .pdata unwind info -- so it is not virtual and no-oping it is safe.
    //
    // OFF BY DEFAULT, and deliberately so: this is the first hook in the
    // harness that changes behaviour instead of watching it, and a capture
    // taken with it on is not a capture of the shipped game.
    { 0x008E1610, "SCUM",     "ApplySaveScumPenalty(RunState*, int)" },

    // glaiel::TimeDelayStatusApplication -- vtable slot 11 (the per-update
    // tick). This is the ONE place in the battle sim measured to advance on
    // wall-clock time rather than on turns:
    //
    //   mov  rax, [rcx+18h]            ; context
    //   movsd xmm0, [rax+10h]          ; frame delta-time
    //   mulsd xmm0, [rcx+30h]          ; * this->rate
    //   mov  rax, [rcx+28h]
    //   mulsd xmm0, [rax+28h]          ; * scene timescale
    //   movsd xmm1, [rcx+0F8h]         ; the countdown, seconds
    //   subsd xmm1, xmm0
    //   movsd [rcx+0F8h], xmm1
    //   comisd xmm1, xmm0
    //   jnb  epilogue                  ; >= 0 -> do nothing at all
    //                                  ; <  0 -> apply the statuses
    //
    // The countdown at +0xF8 is seeded from the GON key `delay` by slot 33
    // (0x0024F0A0), and the shipped values are fractional seconds -- .1, .25,
    // 1.13333, 3 -- so it cannot be read as a turn count. That makes it a real
    // desync vector: two peers at different frame rates cross zero on different
    // TURNS, and the effect lands at a different point in the action sequence.
    //
    // Blast radius is exactly this class. Both functions appear in precisely
    // one vtable slot each (0x140F22A38 = slot 11, 0x140F22AE8 = slot 33); the
    // only other xrefs are .pdata unwind records, so neither is called
    // non-virtually from anywhere else.
    //
    // Content using it is nearly nonexistent -- 4 uses across all 447 shipped
    // .gon files, and only two carry simulation payloads:
    //   AZ_LoseHead          (AstroZombie miniboss) delay 3      Cleanse+FullHeal
    //   DestroyerThrowShield (final boss)           delay 1.1333 FormChange
    //   MegaGuppy_SlamRight  (final boss)           delay .25    screen shake only
    //   DbgBackgroundTransitionTest (test content)  delay .1     spawn + music
    //
    // OFF BY DEFAULT: the second hook in the harness that changes the game.
    { 0x0024FC30, "TDELAY",   "glaiel::TimeDelayStatusApplication::update (slot 11)" },

    // sub_1402B12F0 -- glaiel::CombatMenu::update. THE ABILITY BAR'S TICK, and
    // the only place that knows both which cat the bar belongs to and which
    // Buttons it is made of:
    //
    //   CombatMenu+240/+248  std::vector<Button*>{begin,end}, stride 8. Every
    //                        option button AND the end-turn button; update
    //                        walks it, recomputes each button's state, and
    //                        calls the button's own update at the end of the
    //                        iteration ((*(vtbl+88))(button)).
    //   CombatMenu+280/+288  Ref<Character>{ptr, generation}, assigned by
    //                        CombatMenu::show's third argument through
    //                        sub_1400A1B30. The subject of the bar.
    //
    // Non-virtual as far as we care (it is reached through its own vtable slot
    // and nothing else calls it), 5375 bytes, so it is not ICF-folded.
    { 0x002B1DC0, "COMBATMENU", "glaiel::CombatMenu::update" },

    // sub_140975F00 -- glaiel::Button::update, slot 11 of the glaiel::Button
    // vftable at 0x140ED9E88 and the ONLY vtable it appears in (its four other
    // .rdata references are unaligned relocation noise, not slots), so it is
    // neither ICF-folded nor shadowed by a subclass override.
    //
    // Why this is hooked at all, rather than writing the button state from the
    // CombatMenu hook: the state field is recomputed by CombatMenu::update
    // BEFORE it calls each button's update, and it is the button's update that
    // turns that state into a SWF frame. A write made after CombatMenu::update
    // returns is therefore undone on the next tick before it can ever be drawn
    // -- CombatMenu::update lifts a disabled button back out of state 4 with
    // sub_1409767B0(button, true) and the bar renders "up" every frame. The
    // only point that sits between the recompute and the draw is the entry to
    // this function.
    { 0x0097E330, "BUTTON",    "glaiel::Button::update (slot 11)" },

    // The aim preview turns the acting cat toward where it is being aimed, and
    // it does that by writing the SAME field the simulation reads. Exactly one
    // Character::Face call sits inside this function, at 0x1401377C9:
    //
    //     cmp    dword ptr [rdi+220h], 2      ; a type-2 decision is cached
    //     jnz    skip
    //     comisd xmm7, qword ptr [rdi+2A8h]   ; a WALL-CLOCK dt timer
    //     jnb    skip                         ; already elapsed -> no Face
    //     mov    rdx, [rdi+238h]              ; the pending decision's direction
    //     mov    rcx, [rdi+38h]               ; Brain+0x38 = the Character
    //     call   glaiel::Character::Face
    //
    // Two peers at different frame rates land on opposite sides of that `jnb`,
    // so the field diverges by frame rate alone -- and `sub_14011C6F0`, the
    // backstab test called from Character::receive_damage_passives, reads
    // Character+0x388 against the incoming direction. Facing therefore decides
    // DAMAGE. Measured 2026-08-26: 49 turns of byte-identical hashes, then one
    // melee that landed for 12 on the host and 9 on the client with the rng
    // hash identical, the two peers' cat 13 differing only in facing.
    //
    // Brain+0x38 is read twice over here: this site, and 0x1401377D3 taking
    // [rdi+38h] -> +0x60 -> +0x48, which is Character -> TacticsObject -> tile.
    { 0x00137EF0, "PREVIEWFACE", "glaiel::Brain::UpdateDecision" },

    // sub_140151CE0 -- the status half of the ability highlight, and the reason
    // sub_140138A10 is dangerous to call one-sidedly. Four call sites inside
    // it (0x140138C7A, D4A, E3A, E9A), each preceded by a loop that writes
    // `[obj+0x118]`; on a flag change it calls glaiel::apply_status on a real
    // Character* and pushes the returned Status* onto a vector.
    //
    // The hook is a SUPPRESSOR, not an observer, and it is scoped to a few
    // instructions: it returns 0 without calling the original only while
    // mgmp_aim has the highlight guard raised, which happens only around the
    // draw of ANOTHER player's aim, on the peer that does not own that cat.
    // Outside that window it is one predictable branch on a global.
    { 0x00152700, "HILITE",    "ability highlight status refresh (sub_140151CE0)" },

    // --- host-authoritative house co-op ----------------------------------
    { 0x00332D40, "HOUSEINIT",   "glaiel::HouseTest::init" },
    { 0x001FACC0, "HCATUPD",     "glaiel::HouseCat::update" },
    { 0x001FD8B0, "HCATLUPD",    "glaiel::HouseCat::late_update" },
    { 0x001FF3F0, "HCATPHYS",    "glaiel::HouseCatPhysics::update" },
    { 0x001FE940, "HCATCLK",     "glaiel::HouseCatClickManager::update" },
    { 0x001FF140, "HCATDROP",    "glaiel::HouseCatClickManager::drop" },
    { 0x001AC4F0, "HLAYOUT",  "glaiel::FurnitureBuildingUI close callback" },
    { 0x002E89C0, "HROOMREMOVE", "glaiel::CatPlacementArea::remove_cat" },
    { 0x001EF470, "HPASSDAY", "glaiel::House::PassDay" },
    { 0x001EF4D0, "PASSDAY",     "glaiel::House::PassDay::<lambda_1>::operator()" },
    { 0x003B0550, "GOADV",       "glaiel::MewDirector::GoOnAnAdventure::<lambda_1>::operator()" },
    { 0x003B10B0, "STARTADV",    "glaiel::MewDirector::StartAdventure::<lambda_1>::operator()" },
    { 0x003B5430, "RETHOUSEOK",  "glaiel::MewDirector::ReturnToHouseSuccess_Internal" },
    { 0x003B4750, "RETHOUSEFAIL","glaiel::MewDirector::ReturnToHouseFail" },
    { 0x001E5C10, "RETCAT",      "glaiel::House::ReturnCatFromAdventure" },
    { 0x0020DB30, "INTERSTITIAL","glaiel::DoInterstitialsInternal" },
    { 0x003B13F0, "GOADV_UI",    "glaiel::MewDirector::GoOnAnAdventure(map,collars,cats)" },
    { 0x00110120, "DAMAGE",      "glaiel::Character::ReceiveDamage" },
    { 0x0010F010, "DMGPASSIVES", "glaiel::Character::receive_damage_passives" },
    { 0x0011B4B0, "DMGELEMENT",  "glaiel::Character::OnElementInfluence" },
    { 0x0011D110, "BACKSTAB",    "glaiel::Character::IsBackstab(iVec2D,iVec2D)" },
    { 0x00208C40, "HPIPEPLACE",  "glaiel::HousePipe::try_place_cat" },
    { 0x000AED00, "HBOXPLACE",   "glaiel::ButchBox::try_place_cat" },
    { 0x002EF9D0, "HPOOPPOP",    "glaiel::FurniturePiece::PoopPop" },
    { 0x003BDCF0, "HAUTOSAVE",   "glaiel::MewDirector::AutoSaveHouse" },
    { 0x008EBCE0, "TURNPORT",    "glaiel::TurnOrderPortrait::update" },
    { 0x007789C0, "PCHOICE",     "glaiel::PlayerBrain::OnRequestAction" },
    { 0x00383FE0, "LVLREROLL",   "glaiel::LevelUpScreen::Reroll" },
    { 0x0079A600, "SHOPBUY",     "glaiel::Shop::BuyItem" },
    { 0x0034F0A0, "INVBOXCLK",   "glaiel::InventoryItemBox::click::lambda_1" },

    // glaiel::Director::update (fixed 60 Hz, single code caller in
    // ApplicationBase::do_fixed_update) and glaiel::Scene::unlocked_update
    // (single code caller in Director::unlocked_update). Together these let
    // multiplayer step the "Battle" scene's unlocked_update strictly 1:1 with
    // Director::update at dt = 1/60 while keeping InputCore/ControlSet/
    // VirtualMouse (earliest/latest_unlocked_update) and non-Battle scenes
    // running at full render FPS.
    { 0x009D5120, "DIRUPD",      "glaiel::Director::update" },
    { 0x0096AEB0, "SCUNLUPD",    "glaiel::Scene::unlocked_update" },
    { 0x00797EA0, "SHOPUPD",     "glaiel::Shop::update" },
    { 0x0079BFC0, "SHOPEXIT",    "glaiel::Shop::initShop exit callback" },
    { 0x0079C8B0, "SHOPLVL",     "candy level-up transition callback" },
    { 0x0011C0A0, "CHARSPAWN",   "glaiel::Character::OnSpawnCharacter" },
    { 0x002082D0, "HPIPEUPD",    "glaiel::HousePipe::update" },
    { 0x0027DAC0, "NPCDONATE",   "glaiel::NPCMapDrawer::DonateCat" },
    { 0x001C1650, "NPCFAVOR",    "glaiel::GlobalProgressionData::GainFavor" },
    { 0x00053D30, "ACUPD",       "glaiel::AbilityChooser::update" },
    { 0x00053D70, "ACCLOSE",     "glaiel::AbilityChooser::close(int)" },
    { 0x003B1680, "DEFENDHOUSE", "glaiel::MewDirector::DefendHouse" },
    { 0x003B1830, "DEFENDCB",    "glaiel::MewDirector::DefendHouse::<lambda_1>::operator()" },
    { 0x003BD5E0, "CONTHBOSS",   "glaiel::MewDirector::ContinueAdventure::<lambda_1>::operator()" },
};

// Coarse module guard, checked before the per-target signatures.
static const uint32_t kExpectedSizeOfImage = 0x1574000;

// ---------------------------------------------------------------------------
// Injection park point.
//
// The loader cannot inject into a freshly suspended process: nothing but ntdll
// and the exe is mapped yet. It cannot inject at the PE entry point either --
// measured on this build, a remote thread created there faults during
// DLL_THREAD_ATTACH (a loaded DLL's thread callback touches state that only
// exists once the game has initialized), which kills the process.
//
// So the loader parks the game at ApplicationBase::FrameBegin instead: the
// first call happens after all startup is done but before a single frame has
// been simulated, which is early enough for every hook we care about. The only
// thing that ordering costs is initSystems, which has already run by then.
static const uint32_t kParkRva = 0x009B7870;   // glaiel::ApplicationBase::FrameBegin
static const uint8_t  kParkSig[16] = {
    0x48,0x8B,0xC4,0x48,0x89,0x58,0x10,0x48,0x89,0x70,0x18,0x48,0x89,0x78,0x20,0x55
};

// ---------------------------------------------------------------------------
// Functions we CALL rather than hook.
//
// Same guard, different reason. A hook splices a jump and a wrong address
// corrupts an unrelated function; a call just runs one, and a wrong address
// runs whatever happens to live there -- with our arguments, on the game's
// stack. The prologue check is what makes "the build drifted" a refusal at
// startup instead of a crash three screens later.
//
// These five implement CatData sync (mgmp_catsync.cpp). SerializeCatData is
// BIDIRECTIONAL -- one function reads or writes depending on ByteStream+0x00 --
// which is the whole reason the client can be updated without reimplementing
// anything the inventory screen does.
enum Call : int {
    C_SerializeCatData = 0,  // void(CatData&, ByteStream&, bool)   src: MewSaveFile.cpp
    C_ByteStreamDtor,        // void(ByteStream*)
    C_OfstreamCtor,          // the std::ofstream embedded at ByteStream+0x30
    C_CatDataById,           // CatData*(registry, u64 id)

    // --- the run inventory (mgmp_invsync.cpp) ----------------------------
    C_InvBucketWrite,        // void(unused, MewSaveFile*, std::string key, Bucket*)
    C_InvBucketRead,         // void(unused, MewSaveFile*, std::string key, Bucket*)
    C_GameStrAlloc,          // void*(size_t) -- the game's operator new wrapper
    C_GameStrDtor,           // void(std::string*) -- _Tidy_deallocate

    // --- the element state the damage path branches on (mgmp_lockstep.cpp) ---
    C_AffectingElements,     // ElementList*(Character*, ElementList* out)

    // --- drawing the peers' cursors (mgmp_cursor.cpp) --------------------
    C_ImGameUI,              // ImmediateModeGameUI*(Component*)
    C_ImTilePiece,           // UIPiece*(ui, str id, int layer, str anim, iVec2D tile,
                             //          Color4f* rgba, int frame, Vec3D* scale)

    // --- replaying a decision screen choice (mgmp_choice.cpp) ------------
    C_LevelUpClick,          // sub_140386810(capture{_, LevelUpScreen*, int idx})

    // --- flushing the host's live run to disk (mgmp_savefile.cpp) --------
    C_SQLiteWalCheckpoint,  // sqlite3_wal_checkpoint_v2
    C_SaveAdventure,         // void(MewDirector*) -- sub_1403B9CE0

    // --- the run history (mgmp_runhist.cpp) ------------------------------
    C_RunHistSerialize,      // void(RunHistory*, ByteStream*) -- sub_1408DD2F0
    C_DrawAbilityAOE,        // void(Brain*, Ability*, iVec2D, iVec2D, int)
    C_AbilityHighlight,      // void(Brain*, Ability*, int) -- sub_140138A10.
                             // NOT a draw. Only ever called with the highlight
                             // suppressor raised; read the block below the
                             // table before touching it.

    // --- the attack range a Move preview shows (mgmp_aim.cpp) ------------
    // Both are ORDINARY SIMULATION CALLS. They are in this table because the
    // game's own move preview displaces the cat and puts it back; see the
    // second block below the table.
    C_TacticsMove,           // void(TacticsObject*, iVec2D tile, bool, bool)
    C_RecomputeStats,        // void(Character*, Ability*, bool)

    // --- pressing Play for a client that is stuck on the menu ------------
    C_ButtonClick,           // void(Button*, bool force) -- sub_1409764B0

    // --- syncing click-to-turn facing on endturn (mgmp_lockstep.cpp) -----
    C_CharacterFace,         // void(Character*, iVec2D dir, bool, bool)

    // --- house co-op (mgmp_house.cpp) ------------------------------------
    C_HouseLocationUnderPoint, // CatPlacementArea*(House*, Vec2D*)
    C_CatPlacementPlaceCat,    // HouseCat**(CatPlacementArea*, HouseCat*)
    C_CatPlacementRemoveCat,   // __int64(CatPlacementArea*, HouseCat*)
    C_SceneUpdateCachedList,   // void(Scene*, int comp_type_id)
    C_CameraGetMouse,          // Vec2D*(Camera*, Vec2D* out)
    C_CameraMatrix,            // float*(Camera*, float* out_mat4x4)
    C_ComponentDestroy,        // void(Component*)
    C_SceneCreateEntity,       // Entity*(Scene*)
    C_SceneCreateMewDirector,  // MewDirector*(Scene*, Entity*, std::string&)
    C_MewDirectorContinueSave, // void(MewDirector*)
    C_CatPartsRegen,           // CatParts::regen()
    C_CatDataCtor,             // CatData*(CatData*)
    C_CatDataDtor,             // void(CatData*)
    C_VecCatDataPushBack,      // void(std::vector<CatData>*, const CatData&)
    C_VecStrPushBack,          // void(std::vector<std::string>*, const std::string&)
    C_StrAssign,               // std::string*(std::string*, const char*, size_t)
    C_WStrAssign,              // std::wstring*(std::wstring*, const wchar_t*, size_t)
    C_PodBuf8Resize,           // void(PodBuffer<8>*, uint32_t)
    C_InterstitialCtor,        // Interstitial*(Interstitial*)
    C_InterstitialDtor,        // void(Interstitial*)
    C_VecInterstitialEmplace,  // Interstitial*(std::vector<Interstitial>*, Interstitial*, const Interstitial&)
    C_InterstitialQueueDtor,   // void(InterstitialQueue*)
    C_DirectorAddScene,        // Scene*(Director*, std::string)
    C_CreateActSelection,      // ActSelectionScreen*(Scene*, Entity*)
    C_AnimatorSetState,         // void(Animator*, int state, std::string substate)
    C_FurniturePieceRemove,    // void(FurniturePiece*)
    C_CreateFurniturePiece,    // FurniturePiece*(Component* house, int64_t* uid)
    C_ClassTagBoxClick,        // void(ClassTagBox*)
    C_CatSelectorShowStats,    // void(CatSelector*, int64_t cat_id)
    C_InvScreen2Lookup,        // Equipment*(InventoryScreen2*, int64_t uid)
    C_InvScreen2ItemEquipped,  // int64_t(InventoryScreen2*, int64_t uid)
    C_InvItemBoxClickApply,    // void(InventoryItemBox** box_ptr)

    // --- native game UI overlay module (mgmp_gameui.cpp) -----------------
    C_CreateRenderCore,        // RenderCore*(Scene*, Entity*, int* layers)
    C_CreateCamera,            // Camera*(Scene*, Entity*)
    C_CreateRendererEmpty,     // Renderer*(Scene*, Entity*)
    C_RendererInit,            // void(Renderer*, std::string clip_name)
    C_CreateCatParts,          // CatParts*(Scene*, Entity*, CatData*&)
    C_RendererFindChild,       // swf::DisplayObject*(Renderer*, std::string)
    C_DynamicTextBoxSetText,   // void(swf::DynamicTextBox*, std::wstring, bool, bool)
    C_DynamicTextBoxSetColor,  // void(swf::DynamicTextBox*, Color*)
    C_MovieClipGotoAndStop,    // void(swf::MovieClip*, int frame)
    C_CatTempStatsClear,       // void(CatTemporaryStats*) -- clears passives_next_fight before unpack
    C_RendererGetWorldPos,     // Vec2D*(Renderer*, Vec2D* out, const Vec2D* local, DisplayObject*, double scale)

    // --- draft combat-bar inspection (mgmp_gameui.cpp / mgmp_draft.cpp) --
    C_EntityAddMenuPanel,      // MenuPanel*(Entity*)
    C_MenuPanelGetButton,      // Button*(MenuPanel*, std::string, bool create)
    C_CreateAbilityTooltip,    // AbilityTooltip*(Scene*, Entity*)
    C_SceneCreateVirtualChar,  // VirtualCharacter*(Scene*, const CatData&)
    C_VirtualCharAddAbility,   // Ability*(VirtualCharacter*, std::string, bool)
    C_CatDataGetBasicAttack,   // std::string*(CatData*, std::string* retstr)
    C_SetupAbilityIcon,        // void(Ability*, swf::MovieClip*, int slot)
    C_SetupPassiveIcon,        // void(CatPassive* by_val, swf::MovieClip*, const CatData*, int slot)
    C_SpawnDbSetupItemIcon,    // void(SpawnDatabase*, const std::string& name, Equipment*, swf::DisplayObject*)
    C_SpawnDbItemName,         // std::wstring*(SpawnDatabase*, std::wstring* retstr, Equipment*)
    C_SpawnDbItemTooltip,      // std::wstring*(SpawnDatabase*, std::wstring* retstr, Equipment*)
    C_SpawnDbPassiveName,      // std::wstring*(SpawnDatabase*, std::wstring* retstr, std::string by_val, int level, const CatData*, Character*)
    C_SpawnDbPassiveDesc,      // std::wstring*(SpawnDatabase*, std::wstring* retstr, std::string by_val, int level, const CatData*, Character*)
    C_AbilityGetDisplayName,   // std::wstring*(Ability*, std::wstring* retstr)
    C_AbilityGetTooltip,       // std::wstring*(Ability*, std::wstring* retstr)
    C_ButtonEnable,            // void(Button*, bool)
    C_McResetGotoStopStr,      // void(swf::MovieClip*, std::string by_val)
    C_SwfFindChild,            // swf::DisplayObject*(swf::DisplayObjectContainer*, std::string by_val, bool)
    C_GameWStrDtor,            // void(std::wstring*) -- _Tidy_deallocate

    // --- remote house pipe donation (mgmp_house_physics.cpp) -------------
    C_HouseCatRunAway,         // void(HouseCat*)
    C_HouseDrawerDoOnOpen,     // void(HouseDrawerPanel*)
    C_HouseDrawerDoOnClose,    // void(HouseDrawerPanel*)
    C_HouseDrawerRefreshNav,   // void(HouseDrawerUI*)
    C_HouseDrawerClose,        // void(HouseDrawerPanel*)
    C_COUNT
};

struct CallDesc {
    uint32_t    rva;
    const char* name;
};

// THE PROLOGUE GUARD AND ITS SECOND WINDOW ARE GONE. Both are subsumed by the
// uniqueness requirement in mgmp_sigscan.h, and it is worth recording what they
// were for so nobody reintroduces them.
//
// `sig[16]` compared the first sixteen bytes at a FIXED rva. That answers "is
// this still the pinned build" and cannot answer "where is this function", so
// the day the game patches it is useless. Worse, sixteen bytes does not even
// name a function reliably: MSVC emits the same register-save prologue for
// every large function in a translation unit, and the two prologues this mod
// depends on most turn out to occur SIX times each in the image.
//
// `sig2` existed for one specific near-miss: sub_1403B9CE0 (save_adventure) is
// byte-identical to MewDirector::ContinueAdventure for its first TWENTY-ONE
// bytes, diverging only in the displacement of the `lea rbp, [rax-N]` that
// sizes the frame. A 16-byte guard on the first happily accepted the second --
// the function whose first statement destroys the House scene and which frees
// the entire live cat registry.
//
// A resolver that refuses anything matching more than once cannot make that
// mistake, because "these two functions are indistinguishable" and "this
// pattern matched twice" are the same fact. See mgmp_resolve.h.

// Order must match enum Call.
static const CallDesc kCalls[C_COUNT] = {
    { 0x0022F410, "SerializeCatData" },
    // `cmp byte ptr [rcx+20h], 0` right in the prologue -- the "owns the read
    // buffer" flag. Lending it our own buffer with that byte 0 is what keeps
    // the game from freeing memory we allocated on a different heap.
    { 0x009BF900, "ByteStream::~ByteStream" },
    { 0x0032DC60, "std::ofstream::ofstream" },
    { 0x000D7220, "CatData::by_id" },

    // sub_1402E15B0 / sub_1402E1740 -- one inventory bucket, out and in. These
    // are the two functions mgmp_invsync actually drives; everything below
    // them (the intrusive-list walk, the per-Equipment field loop, the item
    // construction) is the game's and is not reimplemented.
    //
    // First parameter is DEAD. The game's own calls pass whatever happened to
    // be in rcx -- one call site passes an uninitialised local, another passes
    // the literal 101 -- and the decompiled body never reads it. We pass null.
    { 0x002E20D0, "Inventory::write_bucket" },
    { 0x002E2260, "Inventory::read_bucket" },

    // The game's string heap, needed because two of the three bucket keys are
    // longer than the 15-char MSVC small-string buffer ("inventory_backpack"
    // is 18, "inventory_storage" 17) and the callee destroys the key it is
    // given. A key allocated by OUR /MT CRT and freed by the game's is the
    // same two-heap bug ByteStream+0x20 exists to avoid, one layer up.
    { 0x00052A40, "glaiel::str_alloc(size_t)" },
    // std::string::_Tidy_deallocate: frees only when capacity > 15, so calling
    // it on a small-string image is a no-op rather than a wrong free.
    { 0x00052780, "std::string::_Tidy_deallocate" },

    // sub_14011A840 -- glaiel::Character::get_affecting_elements(ElementList& out).
    // The union of three sources, ORed together in this order:
    //   1. Character::get_elements     -- passives and statuses (Character+3320 seed)
    //   2. Character::get_standing_tile_elements -- the TILES the cat is standing on
    //   3. the equipment list at *(Character+128)+264, via vtable slot 81
    //
    // It is called FOUR times inside Character::receive_damage_passives
    // @ 0x14010E68B/69F/6FB/70F, where it gates status application (a wet cat
    // hit by ice gets Freeze). So this 8-byte value is not incidental state --
    // it is an INPUT to damage resolution, and it is the only such input that
    // lives on the grid rather than on the character.
    //
    // ElementList is two u32 bitmasks. The lambda inside
    // get_standing_tile_elements is the whole proof of the tile half:
    //     out[0] |= *(u32*)(tile + 304);   // TacticsTile+0x130
    //     out[1] |= *(u32*)(tile + 308);   // TacticsTile+0x134
    { 0x0011B250, "Character::get_affecting_elements" },

    // sub_14013C570 -- Component* -> ImmediateModeGameUI*. Generic: it only
    // touches Component+0x18 (the scene) and walks scene -> +32 -> +18080 to a
    // {cap,count,data} vector whose first element is the UI, with a fallback
    // through the parent scene when this one has none. Brain and StatusMenu
    // both call it with `this`, which is why one accessor covers both.
    // Returns null off the battle screen; every caller must check.
    { 0x0013CF90, "Component::im_game_ui" },

    // sub_14033FFD0 -- the immediate-mode "draw this sprite on that tile" call,
    // and the reason peer cursors need no components, no lifetimes and no
    // cleanup. Brain::UpdateDecision uses it for the local target cursor
    // (id "TargetCursor", anim "target", layer 6, frame -1); DrawAbilityAOE
    // uses it for "AreaIndicator" and "KnockbackArrow".
    //
    //   rcx  ImmediateModeGameUI*
    //   rdx  std::string* id     -- the immediate-mode identity. The same id on
    //                              consecutive frames is the SAME piece, so it
    //                              persists and animates; stop passing it and
    //                              the piece goes away by itself.
    //   r8d  int layer
    //   r9   std::string* anim   -- a SWF animation name
    //   [5]  iVec2D tile         -- BY VALUE, packed {i32 x, i32 y}; the callee
    //                              adds 0.5 to each to centre it on the square
    //   [6]  float rgba[4]       -- by pointer. The consumer premultiplies rgb
    //                              by a and writes a into Renderer+0x60, so
    //                              element 3 IS the alpha and nothing else has
    //                              to be touched to make a cursor translucent.
    //   [7]  int frame           -- -1 for "no particular frame"
    //   [8]  double scale[3]     -- by pointer, {1,1,1} for native size
    //
    // BOTH std::strings are CONSUMED: the callee runs _Tidy_deallocate on each
    // before returning. Keeping every name at 15 characters or fewer makes that
    // a no-op on a small-string image, which is why the ids below are short --
    // the same two-heap hazard mgmp_invsync handles with C_GameStrDtor.
    { 0x00340B90, "ImmediateModeGameUI::tile_piece" },
    // sub_140386810 -- the LevelUpScreen button callback, called with a capture
    // of {vftable, LevelUpScreen*, int index}. We CALL it rather than
    // reimplementing select_option's argument, because it is the thing that
    // resolves *(LevelUpScreen+864) + 240*index and copy-constructs the option
    // through sub_14037BBB0. Injecting a choice is therefore the game's own
    // click path with our index, not a hand-built LevelUpOption.
    //
    // Only two xrefs: one _Func_impl vftable and .pdata. It is never called
    // directly by the game, so there is no risk of colliding with a live caller.
    { 0x003873E0, "LevelUpScreen button click" },

    { 0x00B46B00, "sqlite3_wal_checkpoint_v2" },

    // sub_1403B9CE0 -- "save the adventure", void(MewDirector*).
    //
    // One argument in rcx; three of its four representative call sites pass
    // cs:qword_1413D1970 straight through, and MewDirector::ReturnToMap's
    // inner body passes the same pointer in rdi. Twelve code callers, and its
    // only data xref is .pdata -- not virtual, so calling it is calling the
    // thing the game calls at every return to the map.
    //
    // It is WRITE-THROUGH TO DISK, which is the property this module needs:
    // it stores `chapter_map`, `adventure_state`, `trollengine_state`,
    // `tutorial_tokens`, `on_adventure` and `savescumlocation` through
    // MewSaveFile::Store @ 0x14022C4D0, which reaches
    // `INSERT OR REPLACE INTO <table> VALUES (:key, :data);` via
    // SQLSaveFile::SQL @ 0x140A02BE0. So calling it makes the .sav on disk
    // equal to the host's live run rather than its last checkpoint.
    //
    // `chapter_map` is the part that matters for lockstep: the map loader
    // sub_140227ED0 restores each MapNode+0x118/+0x128 from that blob with
    // the same paired `movups` MapScreen::EnterNode uses to copy it OUT into
    // TLS+0x178. The per-node seeds ride in the save; the save is why two
    // peers roll the same battle.
    //
    // THIS IS THE ENTRY THE SECOND SIGNATURE WINDOW EXISTED FOR. Sixteen bytes
    // cannot tell it apart from ContinueAdventure -- byte 21 (0x68 here, 0xD8
    // there) is the first that differs. The signature resolver needs no special
    // case: its pattern is grown until it matches exactly once, so it either
    // names this function or resolves nothing at all.
    { 0x003BABB0, "MewDirector::save_adventure" },

    // sub_1408DD2F0 -- the run history's serializer, void(RunHistory*,
    // ByteStream*), BIDIRECTIONAL in exactly the way SerializeCatData is: every
    // field branches on ByteStream+0x00, and its own version tag (3) is the
    // first thing in the stream.
    //
    // Its two callers are save_adventure and ContinueAdventure, and both pass
    // `*(MewDirector + 1424)` -- the pointer AT the field, dereferenced
    // (`mov rcx, [rsi+590h]`), not the address of it. Getting that backwards
    // would hand the game a pointer to a pointer.
    //
    // NO SECOND WINDOW, and unusually this is provable rather than assumed:
    // these sixteen bytes occur EXACTLY ONCE in the shipped image. Checked
    // against Mewgenics.exe itself, not against IDA -- the rule save_adventure
    // taught, where a 16-byte guard would have happily accepted
    // ContinueAdventure.
    { 0x008E0F40, "RunHistory::serialize" },

    // glaiel::Brain::DrawAbilityAOE -- the range / AOE / knockback tiles a
    // solo player sees while aiming. Immediate mode, so it must be called every
    // frame and there is nothing to free; it resolves its own
    // ImmediateModeGameUI and draws AreaIndicator / KnockbackArrow /
    // PathIndicator, which is why mgmp_aim needs no art of its own.
    //
    // The ABI is read off the game's own call at 0x140137798, which is the only
    // one that matters because it is the one we are copying:
    //     rcx = Brain*, rdx = Ability*, r8 = iVec2D target BY VALUE,
    //     r9 = iVec2D direction BY VALUE, [rsp+0x20] = int 0x13
    // Both iVec2D are 8 bytes, so they go in registers whole -- the MSVC x64
    // rule that sends aggregates by hidden pointer starts above 8 bytes.
    //
    // Its own first instruction is `test rdx, rdx / jz` -- it null-checks the
    // Ability before touching it, which is one less thing for us to get wrong.
    { 0x0013AA50, "Brain::DrawAbilityAOE" },

    // sub_140138A10 -- the reachable/in-range tile highlight. THE TILES ARE A
    // SIDE EFFECT OF STATUSES; read the block below before calling it.
    { 0x00139430, "ability highlight (sub_140139430)" },

    // glaiel::TacticsObject::Move(iVec2D, bool, bool) and
    // glaiel::Character::recompute_stats(Ability*, bool) -- the two halves of
    // the game's own "where could I attack from there" preview. ABI read off
    // the game's own displacement at 0x14077738B / 0x1407773AD:
    //     rcx = TacticsObject*, rdx = iVec2D tile BY VALUE, r8b = 1, r9d = 0
    //     rcx = Character*,     edx = 0 (no ability),       r8b = 1
    { 0x00832160, "TacticsObject::Move" },
    { 0x00102520, "Character::recompute_stats" },

    // sub_1409764B0 -- glaiel::Button::Click(Button*, bool force).
    //
    // CALLING IT IS PRESSING THAT BUTTON, the same claim as
    // SaveSelection::ContinueSlot, and established the same way -- by reading
    // what the game's own click path does. Button::update @ 0x140975F00
    // reaches it at 0x14097644D as `sub_1409764B0(this, 0)`, at the bottom of
    // the hover-and-mouse-up branch, and that is the ONLY call site.
    //
    // The body is the whole click: it plays `<button name>_Click`, then
    //
    //     v8 = *(Button + 240);
    //     if (v8) (*(*(_QWORD*)v8 + 16))(v8);      // std::function _Do_call
    //
    // -- the callback MenuPanel::register_button stored on the button -- and
    // finishes with the radio-group and focus bookkeeping. For the main menu's
    // Play button that callback is the lambda at 0x1401BEBE0, which starts the
    // game's own fade transition into the SaveSelectionScreen scene.
    //
    // WE PASS force = 0, matching the game's call exactly. `force` only
    // bypasses the Button+89 guard; the other three -- Button+764 != 1, the
    // Button+96 <= Button+104 timer, and sub_1409766C0 -- still apply, so a
    // button the player genuinely could not click is one we do not click
    // either. A press that does not take is logged rather than forced, because
    // "the button refused" and "the button is not there" need different fixes
    // and forcing would hide both.
    //
    // The button is identified by the std::string at Button+504 (kBtn_Name),
    // never by pointer or by position in a panel.
    { 0x0097E8E0, "glaiel::Button::Click" },
    { 0x0010CE50, "glaiel::Character::Face" },
    { 0x001E6460, "glaiel::House::location_under_point" },
    { 0x002E88D0, "glaiel::CatPlacementArea::place_cat" },
    { 0x002E89C0, "glaiel::CatPlacementArea::remove_cat" },
    { 0x0096B470, "glaiel::Scene::UpdateCachedList" },
    { 0x009796D0, "glaiel::Camera::get_mouse" },
    { 0x009785E0, "glaiel::Camera::camera_matrix" },
    { 0x0094EBA0, "glaiel::Component::Destroy" },
    { 0x0096B3E0, "glaiel::Scene::CreateEntity" },
    { 0x001BE1A0, "glaiel::Scene::CreateComponent<MewDirector>" },
    { 0x003AEFD0, "glaiel::MewDirector::ContinueSave" },
    { 0x0073BFE0, "glaiel::CatParts::regen()" },
    { 0x0005D6B0, "glaiel::CatData::CatData()" },
    { 0x0005D630, "glaiel::CatData::~CatData()" },
    { 0x00141300, "std::vector<CatData>::push_back" },
    { 0x00048270, "std::vector<string>::push_back" },
    { 0x000520D0, "std::string::assign(const char*,size_t)" },
    { 0x0005B150, "std::wstring::assign(const wchar_t*,size_t)" },
    { 0x00048FB0, "glaiel::PodBuffer<8>::resize" },
    { 0x001E3240, "glaiel::Interstitial::Interstitial()" },
    { 0x001E3320, "glaiel::Interstitial::~Interstitial()" },
    { 0x001F3A80, "std::vector<Interstitial>::_Emplace_reallocate" },
    { 0x0020E330, "glaiel::InterstitialQueue::~InterstitialQueue()" },
    { 0x009D4950, "glaiel::Director::AddScene" },
    { 0x003C47E0, "glaiel::Scene::CreateComponent<ActSelectionScreen>" },
    { 0x009AA360, "glaiel::Animator::SetState(int,std::string)" },
    { 0x002EEEF0, "glaiel::FurniturePiece::remove" },
    { 0x001F1E60, "glaiel::Component::Create<FurniturePiece,int64_t&>" },
    { 0x001405A0, "glaiel::ClassTagBox::click" },
    { 0x000E18B0, "glaiel::CatSelector::ShowStats" },
    { 0x0034BDD0, "glaiel::InventoryScreen2::lookup" },
    { 0x0034BCB0, "glaiel::InventoryScreen2::item_equipped_status" },
    { 0x0034F0A0, "glaiel::InventoryItemBox::click::lambda_1" },

    // --- native game UI overlay module (mgmp_gameui.cpp) -----------------
    { 0x00054E40, "glaiel::Scene::CreateComponent<RenderCore>" },
    { 0x00055120, "glaiel::Scene::CreateComponent<Camera>" },
    { 0x00367060, "glaiel::Scene::CreateComponent<Renderer>" },
    { 0x0097A900, "glaiel::Renderer::init(std::string)" },
    { 0x00090EA0, "glaiel::Scene::CreateComponent<CatParts,CatData*&>" },
    { 0x0005A100, "glaiel::Renderer::FindChild<DisplayObject>" },
    { 0x0098E8A0, "glaiel::swf::DynamicTextBox::setText(wstring)" },
    { 0x0098E640, "glaiel::swf::DynamicTextBox::SetColor" },
    { 0x009A8A20, "glaiel::swf::MovieClip::gotoAndStop(int)" },
    { 0x000B6F30, "glaiel::CatTemporaryStats::clear" },
    { 0x0097B400, "glaiel::Renderer::get_world_position" },

    // --- draft combat-bar inspection (mgmp_gameui.cpp / mgmp_draft.cpp) --
    { 0x000E9340, "glaiel::Entity::AddComponent<MenuPanel>" },
    { 0x0097C4F0, "glaiel::MenuPanel::get_button" },
    { 0x00054840, "glaiel::Scene::CreateComponent<AbilityTooltip>" },
    { 0x00054A10, "glaiel::Scene::Create<VirtualCharacter,CatData>" },
    { 0x008F96F0, "glaiel::VirtualCharacter::AddAbility" },
    { 0x000C5520, "glaiel::CatData::get_basic_attack" },
    { 0x002B3AE0, "glaiel::SetupAbilityIcon" },
    { 0x002B5010, "glaiel::SetupPassiveIcon" },
    { 0x007BB990, "glaiel::SpawnDatabase::SetupItemIcon" },
    { 0x007B4BE0, "glaiel::SpawnDatabase::ItemName" },
    { 0x007B5480, "glaiel::SpawnDatabase::ItemTooltip" },
    { 0x007B2D30, "glaiel::SpawnDatabase::PassiveName" },
    { 0x007B3640, "glaiel::SpawnDatabase::PassiveDescription" },
    { 0x00045F20, "glaiel::Ability::GetDisplayName" },
    { 0x000463A0, "glaiel::Ability::GetTooltip" },
    { 0x0097EBE0, "glaiel::Button::EnableButton" },
    { 0x009A9610, "glaiel::swf::MovieClip::resetAndGotoAndStop(string)" },
    { 0x0099A5A0, "glaiel::swf::DisplayObjectContainer::findChild" },
    { 0x00052290, "std::wstring::_Tidy_deallocate" },
    { 0x001FF2E0, "glaiel::HouseCat::run_away" },
    { 0x00204920, "glaiel::HouseDrawerPanel::do_on_open" },
    { 0x002049D0, "glaiel::HouseDrawerPanel::do_on_close" },
    { 0x00203C80, "glaiel::HouseDrawerUI::RefreshButtonNav" },
    { 0x002048D0, "glaiel::HouseDrawerPanel::close" },
};

// sub_140138A10 IS NOT A DRAW ROUTINE, and it is in the table above only
// because it is called with T_HighlightRefresh raised. It went in on 2026-08-26
// as "Brain::DrawAbilityRange -- the other half of the preview", killed a run
// within the hour, came out, and came back only once the mutation had a
// suppressor and a fence around it.
//
// It collects a set of objects, sets `[obj+0x118]` on each, and calls
// sub_140151CE0 four times (0x140138C7A, D4A, E3A, E9A). That function, on a
// flag change, runs
//
//     v16 = glaiel::apply_status(&name, v11, v14, v12, v11, nullptr, 1, 1);
//
// on a REAL `Character*` (`v11 = *(a1+56)`) and pushes the returned `Status*`
// onto a vector on the object. The highlighted tiles are a side effect of those
// statuses. `apply_status -> sub_14062F050 -> Character::Face` is a four-hop
// path to a write of `Character+0x388`, which is how it was found.
//
// So calling it on the peer that does NOT own the cat mutates that peer's
// simulation, thousands of times a battle. It cost a run inside the hour: every
// hashed component agreed at turn 20 while cat 31's facing read `(0,-1)` on the
// host and `(-1,0)` on the client, and the next AI decision diverged from an
// identical board. The RNG fence around the call could not see it -- the fence
// guards the stream, and this moved state.
//
// The general rule it earned: **a function reached from a drawing path is not
// therefore a drawing function.** Before calling anything into the game on one
// peer only, walk its callees for `apply_status`, `Face`, `ReceiveDamage` and
// friends, not just for RNG.
//
// WHAT MAKES THE CALL ALLOWED NOW, in the order the guarantees are worth:
//
//   1. `T_HighlightRefresh` swallows `sub_140151CE0` outright while the guard
//      is up, so the status pathway -- the apply, the removal and the vector
//      bookkeeping -- does not execute at all. This is the fix, not a mitigation.
//   2. `mgmp_aim` fences the WHOLE roster's simulation state across the call
//      and puts facing back, exactly as the aim-preview freeze does. That
//      covers what the suppressor does not: `[obj+0x118]` is still written by
//      sub_140138A10 itself, and nobody has proven what reads it.
//   3. Anything the fence catches is logged with the cat and the field. A
//      quiet log is the evidence this is safe; a loud one is the retraction,
//      and either way it arrives in the first battle rather than on turn 49.
//
// "It cannot change the logic anyway" is the exact belief that cost the run.
// The point of the two guards is that the claim is now measured every frame
// instead of assumed once.

// THE ATTACK RANGE UNDER A MOVE -- WHY C_TacticsMove IS IN THE TABLE ABOVE.
//
// Selecting Move shows two things: the green reachable set, and the tiles the
// cat could ATTACK from wherever the mouse is hovering. Only the first comes
// out of sub_140138A10, and the second is not a draw call at all -- the game
// DISPLACES THE CAT AND PUTS IT BACK. Read off PlayerBrain's own update,
// sub_140775EB0 @ 0x14077636B..0x140777403:
//
//     inc  [Character+0xEC0]                     ; a re-entrancy / dirty guard
//     TacticsObject::Move(tobj, hovered, 1, 0)   ; the cat really moves
//     dec  [Character+0xD10]  /  inc [Character+0xD3C]   ; spend the move
//     Character::recompute_stats(char, 0, 1)
//     (*Character+0xD8)->vtable[0xA0](out, hovered)      ; the ATTACK slot's
//                                                        ; range from there
//     inc  [Character+0xD10]  /  dec [Character+0xD3C]
//     TacticsObject::Move(tobj, original, 1, 0)  ; and back
//     Character::recompute_stats(char, 0, 1)
//     dec  [Character+0xEC0]
//
// Two facts fall out of that, and the second is the interesting one.
//
// It is the ATTACK slot (Character+0xD8), not "the longest-ranged ability" --
// the range simply grows with the cat's bonus_range, which is what makes it
// look chosen.
//
// And THE GAME ALREADY DOES THIS ON ONE PEER ONLY. The owner's machine
// displaces the cat every frame the mouse moves; the other machine does not.
// So `TacticsObject+0x50` (the "previous tile" ::Move writes) and the two
// counters above already differ between two peers of a working session, and
// have through every byte-identical 49-turn run measured. That is evidence the
// displacement round-trips cleanly, not a proof -- which is why mgmp_aim
// re-reads the tile after the trip and fences the whole roster across it.
//
// It is worth being clear about the shape of the risk, because it is NOT the
// shape sub_140138A10 had. There the mutation was hidden four hops down a call
// named like a draw. Here it is explicit, symmetric, and authored by the game
// as a preview; the danger is a round trip that fails to complete -- an
// exception between the two Moves, or a Move refused at the destination --
// which is exactly what the state fence reports.

// The MewDirector pointer VARIABLE (not the object). Data, so there is no
// prologue to check -- mgmp_catsync validates it by reading through it and
// refusing on anything implausible.
constexpr uint32_t kRva_MewDirectorPtr = 0x013DAC30;

// glaiel::Scene::current (Scene*). Read by glaiel::DoInterstitialsInternal to
// reach current->director when adding the "Interstitial" scene; null during
// FrameBegin, so client interstitial replay sets and restores it around the call.
constexpr uint32_t kRva_SceneCurrent   = 0x013C18F0;
constexpr uint32_t kRva_HouseInventoryPtr = 0x013DA9A0;
constexpr uint32_t kRva_TransitionScenePtr = 0x013C5BA8;
constexpr uint32_t kRva_SpawnDatabasePtr  = 0x013C79D0;

// Offsets into the MewDirector, all read off sub_1403B2060 and sub_140231180.
constexpr uintptr_t kDir_CatRegistry = 1432;   // ptr, the id -> CatData* map
constexpr uintptr_t kDir_CatIdCount  = 1468;   // u32
constexpr uintptr_t kDir_CatIdData   = 1472;   // u64*, the run's cat ids

// The other two fields sub_1403B9CE0 ("save the adventure") reads before it
// calls the inventory writer:  sub_1402E10D0(*(Inventory**)(dir+1416), dir+56).
constexpr uintptr_t kDir_SaveFile  = 56;      // an EMBEDDED MewSaveFile, not a ptr
constexpr uintptr_t kDir_Inventory = 1416;    // Inventory*

// RunHistory*, the object MapScreen::select_event picks an event through.
// A POINTER, dereferenced -- see C_RunHistSerialize.
//
// This file used to record it as "+1424, saved via sub_1408DD2F0, semantics
// unknown". The semantics turned out to matter a great deal: it holds the
// USED-EVENT LIST that the event roller's retry loop skips over, so two peers
// whose copies differ by one entry roll different events from identical RNG.
// See RunHistMsg.
constexpr uintptr_t kDir_RunHistory = 1424;

// WorldEvent+0x1A10 -- the std::string naming the event that was chosen.
// WorldEvent::init writes MapScreen::select_event's result into it
// (0x14090FB87), tests it against the literal "random" (0x14090FBA3) and then
// uses it as a GON key (0x14090FBE9); `this` is r15 throughout, pinned by the
// `mov r15, rcx` at 0x14090FA30. Read-only for us, and only as evidence.
constexpr uintptr_t kEvt_EventName = 0x1A10;

// Inventory layout, from glaiel::Inventory::init @ 0x1403C8310, which builds
// four identical 64-byte buckets and then zeroes the three scalars.
//
// Only the first three buckets are ever serialized. The fourth (+248) is
// allocated the same way and saved by nothing -- see mgmp_invsync.h for what
// that means for us.
constexpr uintptr_t kInv_Backpack = 56;
constexpr uintptr_t kInv_Storage  = 120;
constexpr uintptr_t kInv_Trash    = 184;
constexpr uintptr_t kInv_Equipped = 248;   // NOT serialized by the game
constexpr uintptr_t kInv_Coins    = 328;   // int, GON key `adventure_coins`
constexpr uintptr_t kInv_Food     = 332;   // int, GON key `adventure_food`
constexpr uintptr_t kInv_Boxes    = 336;   // int, `adventure_furniture_boxes`

// Within one bucket: the intrusive list head and its element count, read off
// the walk at the top of sub_1402E15B0 (`v8 = *(bucket+16)` is the count it
// pre-sizes the vector from; `*(bucket+8)` is the sentinel node it walks to).
constexpr uintptr_t kBucket_Head  = 8;
constexpr uintptr_t kBucket_Count = 16;

// StatusMenu layout, read off StatusMenu::init @ 0x140816F60 (which assigns the
// members in order) and StatusMenu::update @ 0x140817320 (which uses them).
//
// +80/+88 are the two cursor pips, RendererIso components created by init from
// the animations "GroundMouseCursorPip" and "MouseCursorPip3D". update sets
// pip+81 (the Renderer visible byte) to 1 or 0 every frame depending on whether
// the mouse is over the board -- so we can dim them, but we must not try to own
// their visibility.
constexpr uintptr_t kSM_Grid      = 72;    // the tactics grid / level
constexpr uintptr_t kSM_PipGround = 80;    // RendererIso*, "GroundMouseCursorPip"
constexpr uintptr_t kSM_Pip3D     = 88;    // RendererIso*, "MouseCursorPip3D"
constexpr uintptr_t kSM_HoverTile = 124;   // iVec2D, UNALIGNED -- read as bytes

// On the grid at kSM_Grid. update bounds-checks the hovered tile against these
// two before it will show a pip, so they are the authoritative board size.
constexpr uintptr_t kGrid_Width   = 184;   // u32
constexpr uintptr_t kGrid_Height  = 188;   // u32

// On any Renderer (set to 1.0 by the base constructor sub_14005A580, which does
// `*(double*)(this+96) = 1.0`). Renderer::render reads it as a double and emits
// the vertex colour {1,1,1,alpha}, so writing it is the whole of "make this
// translucent" -- no shader, no blend state, no second draw.
constexpr uintptr_t kRenderer_Alpha = 96;

// CombatMenu layout, read off CombatMenu::update @ 0x1402B12F0 and
// CombatMenu::show @ 0x1402AE090.
//
// +240/+248 is the button vector. In the disassembly it is `mov rax,[r15+0F0h]`
// / `mov rax,[r15+0F8h]` with `sub` + `sar rax,3` for the count, i.e. a plain
// std::vector<Button*>. Both the ability buttons and the end-turn button are in
// it -- update finds the end-turn one by comparing each entry against the "bEnd"
// node of the name map at +264, not by position.
//
// +280/+288 is a Ref<Character>: sub_1400A1B30 writes {ptr, *(u64*)(ptr-8)}, and
// every read in update re-checks the generation before dereferencing. Copy that
// -- a CombatMenu holding a stale Character is exactly the state the game itself
// treats as "hide the bar".
constexpr uintptr_t kCM_ButtonsBegin = 240;
constexpr uintptr_t kCM_ButtonsEnd   = 248;
constexpr uintptr_t kCM_Subject      = 280;   // Character*
constexpr uintptr_t kCM_SubjectGen   = 288;   // its generation at assignment
constexpr uintptr_t kRefGenOffset    = 8;     // generation lives at ptr-8

// glaiel::TurnOrderPortrait layout, read off TurnOrderPortrait::update @ 0x8EBCE0
// and TurnOrderPortrait::update_portrait @ 0x8EBA30.
constexpr uintptr_t kTOP_Renderer    = 0x38;  // Renderer* (single renderer for circle + cathead)
constexpr uintptr_t kTOP_Kind        = 0x50;  // int32_t (8 = round divider)
constexpr uintptr_t kTOP_Subject     = 0x58;  // Character* (Ref<Character>)
constexpr uintptr_t kTOP_SubjGen     = 0x60;  // uint64_t generation (ptr - 8)
constexpr uintptr_t kTOP_TurnIdx     = 0xA0;  // int32_t (-1 = fading out)

// glaiel::Button, sizeof 0x3C0. +752 is the state, and it indexes the array of
// per-state SWF frame names that starts at +768 with a 32-byte stride -- which
// is what pins the enum, because CombatMenu::show writes those names by hand:
// +768 "up", +800 "over", +832 "down", +896 "missing"/"disabled".
//
//   0 up   1 over   2 down   3 selected   4 disabled   5 enable
//
// 4 is the state the game already uses for a spell the cat cannot afford, so
// forcing it is asking for the greyed-out look the player has already seen
// rather than inventing one. Button::update also refuses to dispatch a click
// while the state is 4, so the bar stops eating clicks as a side effect.
constexpr uintptr_t kBtn_State    = 752;
constexpr int32_t   kBtnState_Disabled = 4;

// Button+504 is the button's own name, a std::string, and it is how the client
// finds the main menu's Play button without knowing anything about the menu.
//
// Two readings, both in this build:
//   * MainMenu::init__inner_0 @ 0x1401B85BB assigns it directly --
//     sub_140052080(button + 504, "MainMenu_Button_Play", 20), and the three
//     lines after it do the same for Settings, Quit and Meow;
//   * Button::Click reads the SIZE of that same string as *(Button + 520) to
//     build the "<name>_Click" sound event -- 504 + 16 is exactly where an
//     MSVC std::string keeps its length.
//
// The four names in the main menu are MainMenu_Button_{Play,Settings,Quit,Meow}.
constexpr uintptr_t kBtn_Name     = 504;
constexpr const char kBtnName_MainMenuPlay[] = "MainMenu_Button_Play";

// The pause menu's way out of a run, named the same way and registered by the
// same helper: PauseMenu::SetupMainSidebar @ 0x14028AB50 calls
// MenuPanel::register_button and then sub_140052080(button + 504,
// "Button_PauseMenu_QuitToMenu", 27). Its callback is the lambda whose body is
// PauseMenu::SetupMainSidebar__inner_3 @ 0x14029E7F0, which builds a
// "QuitToMenuTransition" component -- i.e. clicking it IS quitting to the menu,
// fade and all.
//
// THE BUTTON ONLY EXISTS WHILE THE PAUSE MENU IS OPEN, and that is a real limit
// rather than an oversight. PauseMenu::init runs when the player pauses (it
// plays "PauseMenu_Open" as its last statement) and SetupMainSidebar builds the
// buttons from there, so a client that has been told the host left the run
// cannot be dragged out on its own -- see mgmp_leave.h.
//
// The sidebar's five buttons are Button_PauseMenu_{Resume, Settings,
// QuitToMenu, QuitToDesktop, GiveUp}.
constexpr const char kBtnName_PauseQuitToMenu[] = "Button_PauseMenu_QuitToMenu";

// --- the loaded-scene list ---------------------------------------------------
//
// READ, NEVER CALLED. glaiel's own scene lookup is sub_1409CA630(Director*,
// std::string*): a linear scan of a std::vector<Scene*> whose begin/end sit at
// Director+0 and Director+8, comparing the std::string at Scene+1208 (size at
// +1224, capacity at +1232 -- the ordinary MSVC layout). sub_1409CA700 is the
// identical scan with one extra test, Scene+1243 == 0, and that byte is the
// "marked for destruction" flag: sub_1401BFE80 and sub_1401BFDC0 both set it on
// the current scene immediately before getting-or-creating the one they are
// transitioning to.
//
// Walking it ourselves costs three guarded reads per scene and needs no call
// target, no signature and no std::string of ours in the game's allocator. It
// is also self-proving: the names come back in the log, so a moved offset shows
// up as garbage rather than as a confident wrong answer.
//
// Director* is Component+40, with three readings that agree --
// MewDirector::IsTutorialRunActive @ 0x1403AECB0 (*(this+40) -> the "Cutscene"
// lookup), PauseMenu::SetupMainSidebar (*(this+40) -> the "House" lookup), and
// the MainMenu transitions above (*(MainMenu+40) -> get-or-create "MainMenu").
constexpr uintptr_t kDir_SceneDirector   = 40;    // MewDirector+40 = Director*
constexpr uintptr_t kDirector_ScenesBegin = 0;    // Scene**
constexpr uintptr_t kDirector_ScenesEnd   = 8;    // Scene**
constexpr uintptr_t kDirector_DeltaTime   = 40;   // double (0x28)
constexpr uintptr_t kDirector_FramePercent = 48;  // double (0x30)
constexpr uintptr_t kScene_Name           = 1208; // std::string
constexpr uintptr_t kScene_Destroying     = 1243; // u8, 1 = being torn down

// The three scene names that mean "this peer is NOT inside an adventure". All
// three are used as scene keys by the game itself: "House" and "Cutscene" in
// PauseMenu::SetupMainSidebar's lookups, "MainMenu" in the two transition
// bodies at 0x1401BFDC0 / 0x140756DE0, "SaveSelectionScreen" in sub_1401BFE80.
//
// MewDirector::ContinueAdventure's first statement is DestroyScene("House"),
// which is what makes the House test decisive rather than suggestive: starting
// an adventure explicitly tears that scene down.
constexpr const char kScene_Battle     [] = "Battle";
constexpr const char kScene_House      [] = "House";
constexpr const char kScene_MainMenu   [] = "MainMenu";
constexpr const char kScene_SaveSelect [] = "SaveSelectionScreen";

// glaiel::Brain -- the Character the brain drives. Read off the two sites in
// Brain::UpdateDecision described in the PREVIEWFACE target above: one passes
// [rdi+38h] straight to Character::Face, the other walks it +0x60 -> +0x48,
// which is the Character -> TacticsObject -> tile chain.
constexpr uintptr_t kBrain_Character = 0x38;

// The engine's cached mouse position: two doubles, x then y, in LOGICAL window
// coordinates. sub_14097E3D0 (the input tick) fills it from SDL_GetMouseState,
// and deliberately reuses the stored value on frames where it does not ask --
// so reading the cache is reading exactly the position the game is acting on,
// which calling SDL again would not be.
constexpr uint32_t kRva_MouseCache = 0x012FBE80;

// SDL_GL_SwapWindow's slot in the SDL_DYNAPI JUMP TABLE, and the reason the
// overlay does not use MinHook at all.
//
// SDL3 is compiled with its dynamic-API shim, so every SDL_* name in the binary
// is a thunk that reads a function pointer out of a table in .data:
//
//   SDL_GL_SwapWindow  @ 0x140B9B7D0   jmp cs:off_1412DE650
//   off_1412DE650      initially ->    sub_140B92850, the DEFAULT stub:
//                                        SDL_InitDynamicAPI();
//                                        return off_1412DE650();   <- the table
//
// The stub exists to force initialisation on first use and then get out of the
// way: SDL_InitDynamicAPI overwrites the whole table with the real
// implementations, so from the second call onward the thunk jumps straight past
// it. Splicing the stub therefore catches at most one call, made long before a
// session exists -- which is exactly what happened: the hook installed cleanly,
// the banner said so, and it never fired again.
//
// Writing the slot is both simpler and more honest than hooking anything. It is
// the indirection SDL_DYNAPI exists to provide, the table is in .data and
// already writable, and "call the previous value" is the trampoline for free.
constexpr uint32_t kRva_SdlSwapSlot = 0x012E7650;

// THE MOUSE AND THE VIEWPORT ARE NOT THE SAME RULER, and these two slots are
// how the overlay finally stopped guessing at the conversion.
//
// SDL_GetMouseState -- which is what the engine's mouse cache holds -- reports
// LOGICAL window coordinates. glGetIntegerv(GL_VIEWPORT) reports FRAMEBUFFER
// pixels. On a display with OS scaling the two differ by the scale factor, so
// dividing a mouse coordinate by the viewport understates the fraction by
// exactly that factor: at 200% scaling the mouse at the bottom of the window
// reports 0.5, and a peer draws the pointer halfway up the screen.
//
// The stopgap this replaces normalised against the largest mouse coordinate
// seen so far, floored at the viewport. That can only ever GROW the divisor, so
// it covered the case where the mouse space is larger than the framebuffer and
// was blind to the case where it is smaller -- which is the common one, because
// OS scaling makes logical coordinates smaller, never larger.
//
// So ask SDL, which is the only component that actually knows both numbers.
// SDL_GetWindowSize gives logical units (the mouse's space) and
// SDL_GetWindowSizeInPixels gives the framebuffer's -- their ratio IS the scale
// factor, and it can be cross-checked against the viewport for free.
//
// CALLING an SDL function has the same trap as hooking one, in mirror image:
// the address behind a thunk STATICALLY is the DEFAULT stub, and the one that
// gets replaced. Resolving SDL_GetWindowSize that way once yielded a stub
// belonging to a NEIGHBOURING function -- every stub shares a prologue, so the
// pinned-build check passed -- which ran the wrong SDL function on our
// arguments and threw std::bad_alloc on the first frame.
//
// The slot is the answer to both problems. Read it at RUNTIME and you get the
// real implementation that SDL_InitDynamicAPI installed; write it and you have
// intercepted the function. Both RVAs below were decoded from the thunk's own
// `jmp cs:off_...` operand, and the same decode reproduces kRva_SdlSwapSlot
// above exactly -- which is what makes them trustworthy rather than counted.
//
//   SDL_GetWindowSize          @ 0x140B9CF10   jmp cs:off_1412DF170
//   SDL_GetWindowSizeInPixels  @ 0x140B9CF20   jmp cs:off_1412DF178
constexpr uint32_t kRva_SdlGetWindowSizeSlot   = 0x012E8170;
constexpr uint32_t kRva_SdlGetWindowSizePxSlot = 0x012E8178;

// --- the game's own mouse cursor -------------------------------------------
//
// The cursor is NOT a SWF clip the way the board pips are: it is a texture in
// textures/cursor/<state>.png, picked by NAME. glaiel::SetCursor @ 0x1409B09B0
// takes (std::string state, int priority) and stores the winner on the Cursor
// singleton; the Cursor's own late-update @ 0x1409B0900 then copies that string
// onto the ApplicationBase every frame and resets the priority to INT_MIN, so
// the state is re-elected from scratch each frame by whoever cares.
//
// That published copy is what we read. It is the one place the CURRENT cursor
// state exists as a plain string, and reading it costs nothing -- no hook, no
// call, and no dependence on which of the ~18 SetCursor call sites won.
//
// The shipped state names are exactly the file names in textures/cursor:
// default, attack, spell, move, invalid, examine, question, grab, grabr, heal,
// btn_over, pet_frame1..4, plus _hastargets variants of attack/spell/move/heal.
constexpr uint32_t  kRva_ApplicationBase = 0x013C4A30;   // ApplicationBase**
constexpr uintptr_t kApp_CursorState  = 3392;  // std::string, the state name
constexpr uintptr_t kApp_CursorShown  = 3424;  // bool, cursor visible this frame

// --- house co-op offsets & component IDs -----------------------------------
// All verified against Mewgenics.exe.i64 type info and decompiled functions.
constexpr int       kCompId_CatPlacementArea = 466;
constexpr int       kCompId_House            = 1094;
constexpr int       kCompId_HouseCat         = 1096;
constexpr int       kCompId_HouseDrawerUI    = 1100;
constexpr int       kCompId_HousePipe        = 1104;
constexpr int       kCompId_NPCMapDrawer     = 1346;

constexpr uintptr_t kDir_GlobalProg          = 1448; // MewDirector+1448 = GlobalProgressionData*
constexpr uintptr_t kGProg_NpcProgress       = 72;   // SingleNPCProgress[8]
constexpr size_t    kNpcProg_Stride          = 120;  // sizeof(SingleNPCProgress)
constexpr uintptr_t kNpcProg_GoalFavor       = 64;   // int32_t
constexpr uintptr_t kNpcProg_GoalComplete    = 72;   // bool
constexpr uintptr_t kNpcProg_Unlocked        = 80;   // bool
constexpr uintptr_t kNpcProg_AcceptingCats   = 81;   // bool

constexpr uintptr_t kHPipe_PrevCats          = 240;  // int32_t
constexpr uintptr_t kHPipe_SlotsData         = 256;  // HouseCat** (PodBuffer<8>.data)

constexpr uintptr_t kNpcDrawer_Panel         = 56;   // HouseDrawerPanel*
constexpr uintptr_t kNpcDrawer_HasCatToDonate= 64;   // bool
constexpr uintptr_t kNpcDrawer_InDonateMode  = 65;   // bool
constexpr uintptr_t kNpcDrawer_DonatingCatPtr= 72;   // HouseCat*
constexpr uintptr_t kNpcDrawer_DonatingCatId = 80;   // uint64_t (safe_pointer_base header at hc-8)
constexpr uintptr_t kNpcDrawer_LastDonatedNpc= 184;  // int32_t (8 = none)
constexpr uintptr_t kNpcDrawer_CatStatsWasOpen= 200; // bool
constexpr uintptr_t kDrawerUI_CurrentPanel   = 88;   // HouseDrawerPanel*
constexpr uintptr_t kCatData_Flags           = 3064; // uint64_t

constexpr uintptr_t kComp_Entity             = 24;   // Component::entity
constexpr uintptr_t kComp_Director           = 40;   // Component::director
constexpr uintptr_t kEntity_Scene            = 8;    // Entity::scene
constexpr uintptr_t kDirector_Shared         = 24;   // Director::shared (Scene*)
constexpr uintptr_t kScene_CachedCompLists   = 32;   // Scene::CachedActiveComponentLists (stride 16 per id)
constexpr uintptr_t kScene_DoingDestruction  = 1200; // Scene::doing_scene_destruction (bool)
constexpr uintptr_t kScene_Suspended         = 1242; // bool
constexpr uintptr_t kScene_ControlsPrevented = 1244; // bool

constexpr uintptr_t kDir_SaveFile_Db         = 1192; // MewDirector+56+1136 = SQLSaveFile
constexpr uintptr_t kSQLSF_TransactionStack  = 40;   // SQLSaveFile::transaction_stack (i32)
constexpr uintptr_t kDir_SaveFile_Filename   = 1352; // MewDirector+56+1296 = std::string
constexpr uintptr_t kDir_SaveFile_Backup     = 1400; // MewDirector+56+1344 = std::atomic<bool>

constexpr uintptr_t kHouse_MainCam           = 88;   // Camera*
constexpr uintptr_t kHouse_Night             = 177;  // bool

constexpr uintptr_t kHCat_Physics            = 56;   // HouseCatPhysics*
constexpr uintptr_t kHCat_Transform          = 64;   // Transform*
constexpr uintptr_t kHCat_Renderer           = 72;   // MaskedRenderer* (+81 = visible)
constexpr uintptr_t kHCat_NameTag            = 80;   // Renderer* (+81 = visible)
constexpr uintptr_t kHCat_IconTag            = 88;   // Renderer* (+81 = visible)
constexpr uintptr_t kHCat_Animator           = 104;  // Animator*
constexpr uintptr_t kHCat_CatArt             = 112;  // CatParts*
constexpr uintptr_t kHCat_Ragdoll            = 120;  // CatRagdoll*
constexpr uintptr_t kHCat_CatId              = 128;  // int64_t
constexpr uintptr_t kHCat_Exists             = 136;  // bool
constexpr uintptr_t kHCat_CheckOverlaps      = 217;  // bool
constexpr uintptr_t kHCat_Ragdolling         = 219;  // bool
constexpr uintptr_t kHCat_Departed           = 220;  // bool
constexpr uintptr_t kHCat_CurrentLocation    = 232;  // CatPlacementArea*
constexpr uintptr_t kHCat_Depth              = 248;  // int32_t
constexpr uintptr_t kCollider_DragCenter   = 200;  // Vec2D in local space
constexpr uintptr_t kHCat_ClickBounds        = 256;  // CircleCollider*

constexpr uintptr_t kHCatPhys_Transform      = 56;   // Transform*
constexpr uintptr_t kHCatPhys_Cat            = 64;   // HouseCat*
constexpr uintptr_t kHCatPhys_Velocity       = 72;   // Vec2D (2 doubles)
constexpr uintptr_t kHCatPhys_PrevPos        = 88;   // Vec2D (2 doubles)
constexpr uintptr_t kHCatPhys_PrevDragging   = 104;  // bool
constexpr uintptr_t kHCatPhys_Grounded       = 105;  // bool

constexpr uintptr_t kHCatClick_HeldCat       = 56;   // HouseCat*

constexpr uintptr_t kCPA_Transform           = 56;   // Transform*
constexpr uintptr_t kCPA_OwnedCats         = 104;  // PodBuffer<8> of HouseCat*
constexpr uintptr_t kCPA_RoomName            = 64;   // std::string
constexpr size_t    kCPA_TryPlaceSlot       = 31;   // virtual try_place_cat

constexpr uintptr_t kTransform_Pos           = 128;  // Vec3D (3 doubles)
constexpr uintptr_t kTransform_Scale         = 152;  // Vec2D (2 doubles)
constexpr uintptr_t kTransform_SortDepth     = 176;  // double
constexpr uintptr_t kTransform_PrevSortDepth = 104;  // previous_state.sortdepth
constexpr uintptr_t kTransform_Flip          = 184;  // Vec2D (2 doubles)
constexpr uintptr_t kRenderer_RenderCore     = 56;   // RenderCore*
constexpr uintptr_t kRenderer_RenderLayer    = 84;   // int32_t
constexpr size_t    kRenderer_RefreshLayerSlot = 6;   // virtual render list refresh
constexpr uintptr_t kCatRagdoll_Physics      = 56;   // ragdoll simulation component*
constexpr uintptr_t kRagdoll_ConstrainBounds = 128;  // AABB (4 doubles)
constexpr uintptr_t kRagdoll_ExtraPlaneCount = 164;  // PodBuffer<32>.count

constexpr uintptr_t kAnim_Transform          = 112;  // Transform*
constexpr uintptr_t kAnim_CurrentState       = 256;  // AnimatorState (0x48)
constexpr uintptr_t kAnim_RequestedState     = 328;  // AnimatorState (0x48)
constexpr uintptr_t kAnimState_State         = 0;    // int32_t
constexpr uintptr_t kAnimState_Flip          = 4;    // int32_t
constexpr uintptr_t kAnimState_Anim          = 8;    // std::string
constexpr uintptr_t kAnimState_Substate      = 40;   // std::string

constexpr uintptr_t kRenderer_Visible        = 81;   // bool

constexpr uintptr_t kCatData_Abilities       = 2000; // CatAbilities (0x7D0)
constexpr uintptr_t kCatAbilities_Move       = 0;    // std::string
constexpr uintptr_t kCatAbilities_BasicAtk   = 32;   // std::string
constexpr uintptr_t kCatAbilities_Spells     = 64;   // std::string[4]
constexpr uintptr_t kCatAbilities_Passives   = 320;  // CatPassive[4]
constexpr size_t    kCatPassive_Size         = 40;   // std::string name (32) + int32_t level (4)
constexpr uintptr_t kCatPassive_Level        = 32;   // int32_t
constexpr uintptr_t kCatData_Equipment       = 2480; // CatEquipment, five inline slots
constexpr uint32_t  kCatData_EquipmentSlots  = 5;    // head, face, neck, weapon, trinket
constexpr size_t    kEquipment_Size          = 96;
constexpr uintptr_t kEquipment_Uid           = 0;    // int64_t (-1 = empty)
constexpr uintptr_t kEquipment_Name          = 8;    // std::string
constexpr uintptr_t kEquipment_StrAux        = 40;   // std::string
constexpr uintptr_t kEquipment_Durability    = 72;   // int32_t (-1)
constexpr uintptr_t kEquipment_Aux           = 76;   // int32_t (0)
constexpr uintptr_t kEquipment_Flags         = 80;   // int32_t (6)
constexpr uintptr_t kEquipment_SortOrder     = 84;   // int32_t (9999999)
constexpr uintptr_t kEquipment_QuestDest     = 88;   // int32_t (-1)
constexpr uintptr_t kEquipment_Condition     = 92;   // int32_t (0 = BRAND_NEW)
constexpr int       kCompId_Transition        = 13;
constexpr int       kCompId_ClassChooser      = 520;
constexpr uintptr_t kClassChooser_Selector    = 0x48;  // CatSelector*
constexpr uintptr_t kClassChooser_CurrentCat  = 0xD0;  // int64_t
constexpr uintptr_t kCatSelector_SelectedIndex = 0x78; // int32_t (unbounded carousel index)
constexpr uintptr_t kCatSelector_CurrentCat   = 0x88;  // int64_t
constexpr int       kCompId_ClassTagBox       = 523;
constexpr int       kCompId_InventoryItemBox  = 1163;
constexpr int       kCompId_InventoryScreen2  = 1164;
constexpr uintptr_t kInvScreen2_Selector      = 0x50;  // CatSelector*
constexpr uintptr_t kInvScreen2_CurrentCat    = 0x108; // int64_t
constexpr uintptr_t kInvItemBox_ItemUid       = 0x58;  // int64_t
constexpr int       kCompId_FurniturePiece    = 1008;
constexpr uintptr_t kFPiece_PlacedGrid        = 0x48;  // FurnitureGrid*
constexpr uintptr_t kFPiece_Entry             = 0x2D8; // FurniturePieceEntry* (nullptr once popped)
constexpr uintptr_t kFPiece_Uid               = 0x2E0; // int64_t piece_uid
constexpr uintptr_t kHInv_FurnitureCount      = 0x3C;  // uint32_t
constexpr uintptr_t kHInv_FurnitureData       = 0x40;  // FurniturePieceEntry**
constexpr uintptr_t kFPE_Uid                  = 0x00;  // int64_t
constexpr uintptr_t kFPE_PlacedRoom           = 0x30;  // std::string
constexpr uintptr_t kFPE_PlacedPos            = 0x50;  // iVec2D (int32_t x, y)
constexpr uintptr_t kFPE_PlacedFlip           = 0x58;  // iVec2D (int32_t fx, fy)
constexpr uintptr_t kFPE_PlacedDepth          = 0x60;  // int32_t
constexpr uintptr_t kClassTagBox_Class       = 88;   // std::string
constexpr uintptr_t kClassTagBox_CatId       = 144;  // i64, -1 if unassigned
constexpr uintptr_t kCatData_Class           = 3088; // std::string
constexpr size_t    kCatData_Size            = 3160; // sizeof(glaiel::CatData)

constexpr size_t    kInterstitial_Size       = 240;  // sizeof(glaiel::Interstitial)
constexpr uintptr_t kInterstitial_Str0       = 0;    // std::string
constexpr uintptr_t kInterstitial_Str1       = 32;   // std::string
constexpr uintptr_t kInterstitial_Str2       = 64;   // std::string
constexpr uintptr_t kInterstitial_WStr0      = 96;   // std::wstring
constexpr uintptr_t kInterstitial_WStr1      = 128;  // std::wstring
constexpr uintptr_t kInterstitial_Flag0      = 160;  // uint8_t
constexpr uintptr_t kInterstitial_Flag1      = 161;  // uint8_t
constexpr uintptr_t kInterstitial_Pod        = 168;  // glaiel::PodBuffer<8> (cap, count, i64*)
constexpr uintptr_t kInterstitial_Cats0      = 184;  // std::vector<CatData>
constexpr uintptr_t kInterstitial_Cats1      = 208;  // std::vector<CatData>
constexpr uintptr_t kInterstitial_TailU64    = 232;  // uint64_t

constexpr size_t    kInterstitialQueue_Size  = 144;  // sizeof(glaiel::InterstitialQueue)
constexpr uintptr_t kIQ_Items                = 0;    // std::vector<Interstitial>
constexpr uintptr_t kIQ_NightCutscenes       = 24;   // std::vector<std::string>
constexpr uintptr_t kIQ_DayCutscenes         = 48;   // std::vector<std::string>
constexpr uintptr_t kIQ_Callback             = 72;   // std::function<void()> (64 bytes)
constexpr uintptr_t kIQ_Flag0                = 136;  // uint8_t
constexpr uintptr_t kIQ_Flag1                = 137;  // uint8_t
constexpr uintptr_t kIQ_State                = 140;  // uint32_t

constexpr uint32_t  kRva_ScreenBounds        = 0x013C5C04; // 4 floats: left, right, top, bottom

// --- native game UI & cat ownership offsets ------------------------------
constexpr uintptr_t kScene_SortDepth         = 1120; // double
constexpr uintptr_t kScene_Paused            = 1240; // bool
constexpr uintptr_t kCamera_Transform        = 56;   // Transform*
constexpr uintptr_t kCamera_PixelsPerUnit    = 360;  // double
constexpr uintptr_t kCamera_YDirection       = 368;  // int32_t
constexpr uintptr_t kRenderer_Transform      = 64;   // Transform*
constexpr uintptr_t kRenderer_Graphics       = 128;  // swf::DisplayObject*
constexpr uintptr_t kDispObj_Flags           = 8;    // u8, bit 0x20 = visible

constexpr uintptr_t kChar_CatData            = 0x88; // CatData*
constexpr uintptr_t kCatData_Name            = 0x18; // std::wstring
constexpr uintptr_t kCatData_TempStats       = 0x7A8;// CatTemporaryStats (passives_next_fight vector)
constexpr uintptr_t kCatData_Level           = 0xC30;// int32_t
constexpr uintptr_t kCatData_Uid             = 0xC48;// int64_t
constexpr uintptr_t kLvl_Cat                 = 0xA0; // LevelUpScreen::cat (CatData*)
constexpr uintptr_t kEvt_CatChoice           = 0x128;// WorldEvent::cat_choice (CatData*)

// --- battle & simulation offsets (mgmp_lockstep.cpp, mgmp_aim.cpp) ---------
constexpr uintptr_t kTC_Scene                = 0x18;
constexpr uintptr_t kTC_QueueCount           = 0x60;
constexpr uintptr_t kScene_Sub               = 0x08;
constexpr uintptr_t kSub_Holder              = 0x20;
constexpr uintptr_t kHolder_List             = 0x1F90;
constexpr uintptr_t kList_Count              = 12;
constexpr uintptr_t kList_Data               = 16;

constexpr uintptr_t kEntity_Deleted          = 24;
constexpr uintptr_t kEntity_CompCount        = 36;
constexpr uintptr_t kEntity_CompData         = 40;
constexpr uintptr_t kComp_Enabled            = 14;
constexpr uintptr_t kComp_Destroyed          = 15;
constexpr uintptr_t kComp_Active             = 16;
constexpr uintptr_t kComp_Scene              = 0x20; // Component::scene

constexpr int32_t   kPassiveTypeId           = 1414;
constexpr uintptr_t kPassive_Stacks          = 0x5C;
constexpr uintptr_t kPassive_Data            = 0x68;
constexpr uintptr_t kPassive_PendingRemoval  = 0x75;
constexpr uintptr_t kGon_Name                = 0x88;

constexpr uintptr_t kChar_TObj               = 0x60;
constexpr uintptr_t kChar_Brain              = 0x68;
constexpr uintptr_t kChar_SpawnedBy          = 0x468; // Ref<Character> (pointer + generation)
constexpr uintptr_t kChar_Facing             = 0x388;
constexpr uintptr_t kChar_HP                 = 0x4B0;
constexpr uintptr_t kChar_Shield             = 0x4B4;
constexpr uintptr_t kChar_DivineShield       = 0x4B8;
constexpr uintptr_t kChar_MaxHP              = 0x4BC;
constexpr uintptr_t kChar_Dead               = 0x4C2;
constexpr uintptr_t kChar_MovePts            = 0xD10;
constexpr uintptr_t kChar_MovesUsed          = 0xD3C;
constexpr uintptr_t kChar_Guard              = 0xEC0;

constexpr uintptr_t kTObj_Tile               = 0x48;
constexpr uintptr_t kTObj_Owner              = 0x98;

constexpr uintptr_t kPBrain_Target           = 0x358; // iVec2D
constexpr uintptr_t kPBrain_Dir              = 0x360; // iVec2D
constexpr uintptr_t kPBrain_Ability          = 0x3D8;
constexpr uintptr_t kPlayerBrain_OgOrientation = 0x41C;

constexpr uintptr_t kAbility_Character       = 0x10;

constexpr uintptr_t kDamage_Source           = 0x00;
constexpr uintptr_t kDamage_AbilityAndPassive = 0x20;
constexpr uintptr_t kDamage_Flags            = 0x59;
constexpr uintptr_t kDamage_SpeculativeFlags = 0x5B;
constexpr uintptr_t kDamage_Type             = 0x8C;
constexpr uintptr_t kDamage_Amount           = 0x90;
constexpr uintptr_t kDamage_Tile             = 0x9C;
constexpr uintptr_t kDamage_Elements         = 0x148;

// --- map screen offsets (mgmp_follow.cpp) ----------------------------------
constexpr uintptr_t kMap_NodeCount           = 124;
constexpr uintptr_t kMap_NodeData            = 128;
constexpr uintptr_t kMap_Marker              = 0xA0;
constexpr uintptr_t kNode_Seed               = 0x118;
constexpr uintptr_t kNode_Type               = 0x138;
constexpr uintptr_t kNode_Graphics           = 0x160;
constexpr uintptr_t kMarker_Transform        = 0x48;
constexpr uintptr_t kMarker_AtNode           = 0x50;
constexpr uintptr_t kMarker_NextNode         = 0x58;
constexpr uintptr_t kMarker_Selected         = 0x60;
constexpr uintptr_t kMarker_MoveTimer        = 0x68;
constexpr uintptr_t kClip_Pos                = 0x70; // float x, y

// --- choice, menu panel, button & shop offsets (mgmp_choice.cpp) -----------
constexpr uintptr_t kEvt_Panel               = 0x40; // WorldEvent::panel (MenuPanel*)
constexpr uintptr_t kEvt_OptBegin            = 224;
constexpr uintptr_t kEvt_OptEnd              = 232;
constexpr uintptr_t kLvl_Panel               = 0xB0; // LevelUpScreen::panel (MenuPanel*)
constexpr uintptr_t kLvl_Committed           = 792;  // select_option's "already chose" guard
constexpr uintptr_t kLvl_OptBegin            = 864;
constexpr uintptr_t kLvl_OptEnd              = 872;
constexpr uintptr_t kAC_ParentScene          = 56;   // AbilityChooser::parent_scene (Scene*)
constexpr uintptr_t kAC_Panel                = 64;   // AbilityChooser::panel (MenuPanel*)
constexpr uintptr_t kPanel_Renderer          = 56;   // MenuPanel::renderer (Renderer*)
constexpr uintptr_t kOptStride               = 240;
constexpr uintptr_t kEvtOpt_Stat             = 64;
constexpr uintptr_t kLvlOpt_Type             = 0;
constexpr uintptr_t kLvlOpt_Name             = 200;

constexpr uintptr_t kPanel_Buttons           = 0x40; // MenuPanel::buttons (std::map<string, Button*>)
constexpr uintptr_t kBtn_Renderer            = 0x38; // Button::renderer (Ref<Renderer>)
constexpr uintptr_t kBtn_Clip                = 0x48; // Button::button_clip (swf::MovieClip*)
constexpr uintptr_t kBtn_Bounds              = 0x70; // Button::cached_bounds (float[4]: xMin, xMax, yMin, yMax)
constexpr uintptr_t kBtn_Label               = 0x1B8; // Button::label (std::wstring)
constexpr uintptr_t kBtn_Tooltip             = 0x1D8; // Button::tooltip (std::wstring)
constexpr uintptr_t kBtn_Userdata            = 0x218; // Button::userdata (void*)
constexpr uintptr_t kBtn_ExtraUserdataCount  = 0x224; // Button::extra_userdata.count (u32)
constexpr uintptr_t kBtn_UserdataType        = 0x230; // Button::userdata_type (int32_t)
constexpr uintptr_t kBtn_StateFrames         = 0x300; // Button::stateframes[6] (std::string, stride 32)
constexpr uintptr_t kDispObj_CT              = 0x78; // swf::DisplayObject::color_transform (8 floats)

constexpr uintptr_t kShop_Director           = 0x58;
constexpr uintptr_t kShop_Items              = 0x60;
constexpr uintptr_t kShop_IsTreasure         = 0x79;
constexpr uintptr_t kShop_IsHouse            = 0x7B;
constexpr uintptr_t kShop_StealCount         = 0x88;
constexpr uintptr_t kShop_ItemSize           = 0xC0;
constexpr uintptr_t kShopItem_Type           = 0;
constexpr uintptr_t kShopItem_Cost           = 8;
constexpr uintptr_t kShopItem_Stock          = 12;
constexpr uintptr_t kShopItem_Data           = 16;
constexpr uint32_t  kShopItem_Candy          = 12;
constexpr uintptr_t kTransition_Active       = 0x38;

} // namespace mgmp
