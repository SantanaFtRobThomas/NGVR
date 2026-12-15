# Comments from src/Actions.cpp

Every comment taken out of `src/Actions.cpp` or reworded in the cleanup of 15 December 2026, word for word as it stood at 4ba07ca, with its line there and the code line it was beside. History: the code may have changed since.

**Line 24**, before `namespace ngvr::actions`:

Each frame the game's input event queue hands its new events, made by its devices from the keyboard, mouse and pad, to each receiver
of them: PlayerControls and MenuControls, both BSInputEventReceiver, whose slot 0 is PerformInputProcessing(the first new event).
The queue (0x143273ae0, set by its constructor 0x141672a30, which pools 30 ButtonEvents) calls each through 0x141673ae0: it walks
its list from +0x1480 past the events older than the receiver's count, sets that to its own (+0x1490), and calls slot 0 (measured:
both called from 0x141673b74). Each receiver walks the list and offers every event to each handler, unless the event's handled is 2
(stop); the handler's CanProcess decides by the user event, its OnButtonEvent and the rest by the event's type (decompiled:
PlayerControls' 0x140ddbe50 and its step per event 0x140ddc350, MenuControls' 0x141074af0). PlayerControls makes ButtonEvents of its
own on the stack, with timeCode -1, and passes the events on to a third receiver, at +0x38 of what looks like PlayerCamera.

The pad's own events, measured (bLogInputEvents, evl1): one per frame while a button is down, device 2, the XInput bit as the code
(Y 0x8000 'Jump', A 0x1000 'Activate'), value 1, held rising from 0; one as it's let go, value 0 and the whole time held. PlayerControls
gets each first and leaves it handled 1 (continue) for MenuControls. NGVR's events are made the same and put before the game's first
new event, once a frame for each receiver, the same objects for both so a handled one stays handled. A third receiver, the power armor
jetpack's own (JetpackEffect, which takes Jump straight from the queue), gets copies of them (HookedJet below).

Scenes and menus turn groups of actions off through BSInputEnableManager, and the handlers ask it themselves before they act: the
POV handler at 0x140dda436 calls 0x141668c20 (ID 2268248) with its group 0x20 and acts only on true; the look handler at 0x140ddf39d
calls 0x141668d20 (ID 2268249). Both IDs sit beside the manager's own AllocateNewLayer (2268244) and EnableUserEvent (2268263). So an
event of NGVR's, like the pad's, leaves disabled false. CommonLibF4's layout of the manager doesn't fit 1.11.240: read from it, the
cached flags were 0 with play going on, and its layers 100 zeros.

The vtables in 1.11.240, each from the address library and, independently, from its own RTTI (the complete object locator before it,
offset 0, so slot 0 is PerformInputProcessing): PlayerControls 0x142571a30 (ID 1410640, .?AVPlayerControls@@ at 0x14300c320),
MenuControls 0x1425b1ca8 (ID 897854, .?AVMenuControls@@ at 0x143075258), ButtonEvent 0x142538af8 (ID 1072871, .?AVButtonEvent@@ at
0x142ff84d0).

**Line 59**, before `std::array<std::atomic<bool>, kSlots>          g_down{};`:

From the XInput side: each slot held or not. To it: whether a slot goes as an action now, and the pad button for one that names
an action, when it doesn't.

**Line 62**, after `std::array<std::atomic<bool>, kSlots>          g_pressed{};`: the control itself held, taken or not (Pressed)

**Line 64**, after `std::atomic<bool>                              g_inPlay{ false };`: the game's gameplay context on top, as of the last Build

**Line 65**, after `std::atomic<int>                               g_top{ -1 };`: the game's input context on top, as of the last Build

**Line 66**, after `std::atomic<int>                               g_stack[kStackKept]{};`: the contexts on the game's stack, the bottom first

**Line 68**, after `std::atomic<std::uint32_t>                     g_contextPads[route::kContexts]{};`: each context's pad buttons (RouteLogic.h)

**Line 70**, before `int                                            g_contextKeys[route::kContexts][18]{};`:

Each context's keyboard key (a virtual key) on the same event as each of its pad buttons, by the button's bit (the triggers 16
and 17): the mouse mode's keys for bMenuLayout. Written once before g_contextPadsRead.

**Line 74**, after `std::array<std::atomic<std::uint32_t>, kSlots> g_promptPad{};`: [Input] sPromptControl: the pad button a control presses for the prompt

**Line 76**, after `std::atomic<std::uint32_t>                     g_jumpPad{ 0 };`: [Input] bJetpackOnHold: the pad's button for Jump

**Line 77**, after `std::atomic<std::uint32_t>                     g_jumpCode{ 0 };`: the gameplay map's pad code for Jump, for JumpToPlayer's event

**Line 78**, after `std::atomic<bool>                              g_airborne{ false };`: as of PlayerControls' last turn

**Line 80**, before `struct Slot`:

The main thread's side.

**Line 83**, after `std::string        text;`: the setting it was resolved from

**Line 85**, after `RE::BSFixedString  userEvent;`: the game's action, empty if none

**Line 87**, after `std::uint32_t      code = 0;`: as the game's map has it for that device

**Line 89**, after `Repress            repress;`: [Input] bJetpackOnHold

**Line 90**, after `bool               toPrompt = false;`: [Input] bPromptOnPad: left to the pad for the game's prompt

**Line 92**, after `RE::ButtonEvent*   eventJet = nullptr;`: the same, for the jetpack's receiver

**Line 93**, before `bool                            down = false;`:

[Input] bStepEachReceiver: this frame's state as sent, and each receiver's own view of it, its own event and the serial that
event was last given at (ActionsLogic.h StepSeen).

**Line 99**, after `std::array<std::uint64_t, 3>    pressSerial{ ~0ull, ~0ull, ~0ull };`: the serial each receiver's last press began at

**Line 106**, after `std::array<RE::ButtonEvent*, kSlots> g_batchJet{};`: copies of g_batch's, for JetpackEffect's receiver

**Line 118**, before `RE::ButtonEvent* MakeEvent(int a_slot, bool a_jet = false, int a_receiver = -1)`:

A ButtonEvent of NGVR's own, the game's vtable on it, its fields as the queue's constructor leaves its pooled ones. a_receiver: one
receiver's own ([Input] bStepEachReceiver), else the shared one or the jetpack's copy.

**Line 133**, before `void CheckList(const RE::ControlMap::InputContext& a_context)`:

Once, as the gameplay map is first read: the actions the Controls page offers that it hasn't, as a mod's control map might
leave out. A control set to one does nothing.

**Line 158**, before `void Resolve(int a_index, Slot& a_slot, const std::string& a_text)`:

A slot's setting against the game's gameplay map. A pad button's name: the action on that button. Anything else is the name of
an action, sent as the pad's if the pad has it, else as the keyboard's, else the mouse's, with that device's code. 0xff in the
map is no key.

**Line 208**, before `bool PlayerAirborne()`:

[Input] bJetpackOnHold: the player jumping or in the air, asked as the game's jetpack asks it, by 0x140c5bdb0 (ID 2229640): true
with the character controller's state jumping (1) or in the air (2) (decompiled). The jetpack's handler, 0x140b80500 (ID 2226248),
calls it at +0x32 (re/text.asm 0x140b80532); that call is checked before it's trusted, so a game whose code has moved leaves the
setting doing nothing, said once.

**Line 228**, before `using JetCanProcess = bool(void*, const RE::InputEvent*);`:

[Debug] bLogInputEvents: the jetpack's own input handler, JetpackEffect's BSInputEventUser at +0xB8 in the effect. Its vtable is
0x142549a00, the address library's ID 878136 (CommonLibF4's VTABLE::JetpackEffect[2]), whose complete object locator names
.?AVJetpackEffect@@ at offset 0xB8; slot 1 is its CanProcess (0x140b80440: the effect's target the player and the event 'Jump',
disassembled) and slot 8 its OnButtonEvent (0x140b80500, ID 2226248, checked before the hook goes in). Logged: each 'Jump' it's
offered and its answer, and each button event it gets, with the in-the-air check's answer then (the first 80).

**Line 267**, before `const int n = static_cast<int>(map->contextPriorityStack.size());`:

The whole stack, bottom first: a menu's own context can sit under an overlay's (the perk chart's 23 over its 22 and 1).

**Line 284**, before `void LogMap()`:

[Debug] bLogInputEvents: the game's gameplay map, every action with its pad, keyboard and mouse codes, once it's loaded.

**Line 299**, before `for (int c = 1; c < std::to_underlying(RE::UserEvents::INPUT_CONTEXT_ID::kTotal); ++c) {`:

The menus' maps too, each device's: which button or key a menu's user event is on (the Pip-Boy's RShoulder, run qfr4;
the perk chart's ranks on the keyboard's Ctrl and Alt).

**Line 312**, before `void ReadContextPads()`:

Each context's pad buttons, once its maps are loaded: [Input] bMenuLayout gives a control its menu button only where a menu's
context has it (RouteLogic.h MenuButtons).

**Line 332**, before `int vk = static_cast<int>(k.inputKey);`:

The left or right Shift, Ctrl and Alt as the keyboard sends them, the either-side key.

**Line 347**, before `int PromptSlot(const Settings& a_s)`:

[Input] sPromptControl: which of the twelve controls answers the game's prompt, by its [Input] key's name without the s
("LeftTrigger"); -1 for none, so the control set to the prompt's action does.

**Line 363**, before `std::uint32_t PadBitOfEvent(const RE::BSFixedString& a_event)`:

The pad button the game's gameplay map has a user event on, as Input.cpp presses it; 0 for none.

**Line 374**, before `RE::BSFixedString PromptEvent()`:

The user event the game's prompt waits for, the level-up notice's Pipboy ("Hold (B) to open Perk chart"); empty with none up.
PromptMenu's current prompt is at +0x100 (null from its constructor, 0x140af2680), its event at +0x10: the menu's input
handler (0x140af30a0) matches a ButtonEvent's user event to it, then (0x140af3100) runs the prompt once it's held
fPrompt_HoldDownSecs (0.3). That handler hears the pad's events, not NGVR's own (lvb1: held 2.5 s, nothing; lvb4, the pad: the
perk chart).

**Line 389**, before `int g_promptKeep = -1;   // the sPromptControl press the prompt got, kept from its own action till it's let go (main thread)`:

[Input] bPromptByEvent. The prompt's handler is PromptMenu's BSInputEventUser (+0x10), which the UI, a receiver of the input
queue of its own (RE/U/UI.h: BSInputEventReceiver at 0), offers the queue's events to. NGVR's events go to PlayerControls and
MenuControls only, hence lvb1. So the event goes straight to that handler: ShouldHandleEvent (slot 1, 0x140af30a0: the menu
enabled, a prompt up, the event's user event the prompt's) then OnButtonEvent (slot 8, 0x140af3100: a hold prompt runs once
heldDownSecs reaches fPrompt_HoldDownSecs, a tap prompt at the release, value 0; either leaves the event handled 2). Both
checked on the live menu's vtable before the first call: another build or a mod's PromptMenu falls back to the pad's button.

**Line 395**, after `int g_promptKeep = -1;`: the sPromptControl press the prompt got, kept from its own action till it's let go (main thread)

**Line 423**, before `bool SendPrompt(const RE::BSFixedString& a_event, int a_slot, float a_value, float a_held)`:

One event to the prompt's handler; whether the prompt ran on it.

**Line 452**, before `void FeedPrompt(const RE::BSFixedString& a_prompt, int a_slot, bool a_keep, double a_now)`:

The control answering the prompt (a_slot, -1 for none) fed to it: each frame of a press begun while it waits, held, then its
release. A press already down as it came up isn't its (the prompt's control may have been doing its own job). a_keep: the
control's own action is off while the prompt waits (sPromptControl's), so the press stays off it after the prompt is gone,
till it's let go: the Pip-Boy opening over a held LT doesn't then get LT's VATS.
Whether a press began before the prompt came up is the control's own press (Pressed), not Hold's: a control that went to
the pad till then is taken only from the prompt's first frame, so Hold's turns on a frame after it, held all along (lpe3);
and a gate on its job till then (VATS's fVatsNearHeadMetres) had it no press at all (lpe5).

**Line 478**, after `if (pressed && !s_pressed) { s_armed = true; s_ran = false; }`: a press begun while the prompt waits

**Line 491**, before `void PromptLamp(const Settings& a_s, int a_promptSlot, const RE::BSFixedString& a_prompt, double a_now)`:

[Input] bPromptLamp: with sPromptControl taking the game's prompt off its own control (the level-up's "Hold (B) to open Perk
chart" off B), that control's hold still lights the lamp. While the prompt waits for the Pip-Boy button, the game's own hold of
it (fPipboyLightDelay:Controls) turns no light (lvM2; the user's 27 November 11:03 session: B held 1.5, 2.1 and 2.5 s, no
lamp; 0.7 s once the prompt had gone, the lamp), so NGVR turns it once the hold passes that delay, unless the game has since.

**Line 509**, before `if (held != s_slot) { s_slot = held; s_at = a_now; s_done = !waitWas; s_lightWas = player->IsPipboyLightOn(); return; }`:

A hold that began before the prompt came up is the game's own (paB1: it lit the lamp 0.07 s before the prompt, and NGVR's
turn 0.3 s later put it out again): only a press made while the prompt waits is NGVR's.

**Line 524**, before `void Build()`:

Once a frame, at whichever receiver comes first: each slot's event for this frame, if it has one.

**Line 537**, before `const bool vatsFire = s.sendActions && !play && vats::TriggerFires();`:

[VATS] bFire: in VATS the trigger's action goes to the play controls as in play, not to the pad, where VATS's map has the
trigger as Pick (queue an attack). vats::TriggerFires: VATSMenu up with fighting let through its layer.

**Line 540**, before `constexpr int kFlight = static_cast<int>(RE::UserEvents::INPUT_CONTEXT_ID::kVertibird);`:

[Input] bFlightActions: a vertibird flying you, whose own context is over play's: the controls go as their actions there too,
but those on the flight's own buttons. On the pad, a pull of the door gun's trigger was once lost whole (vbrb).

**Line 545**, before `const RE::BSFixedString prompt = s.sendActions && s.promptOnPad && play ? PromptEvent() : RE::BSFixedString{};`:

[Input] bPromptOnPad: the prompt's action left to the pad, which the prompt hears.

**Line 547**, before `int promptSlot = prompt.empty() ? -1 : PromptSlot(s);`:

[Input] sPromptControl: that control presses the pad's button for the prompt instead, and the one set to the prompt's action
stays that action (B the Pip-Boy, its hold the lamp: the user, 26 November, "I asked for LT not B since if you level up
whilst playing in a dark area it'll be confusing").

**Line 553**, before `const bool byEvent = !prompt.empty() && s.promptByEvent && PromptTakesEvents();`:

[Input] bPromptByEvent: the answering control sends the prompt an event of its own (FeedPrompt), not the pad's button. The
pad's bit stays in g_promptPad for the prompt's text, the glyph the game draws for it naming that control.

**Line 560**, before `if (s.logInputEvents) {`:

For tests: the player's weapon out or away, which a held ReadyWeapon changes.

**Line 587**, before `if (byEvent && toPrompt) feedSlot = i;`:

With bPromptByEvent: sPromptControl's control is taken (no pad button) with its own action off; the control set to the
prompt's action stays that action as well. A press the prompt got stays off its own action till it's let go.

**Line 598**, before `static const RE::BSFixedString& kJump = Forever<RE::BSFixedString>("Jump");`:

[Input] bJetpackOnHold: a held Jump let go for one frame once off the ground, then pressed again (ActionsLogic.h).

**Line 620**, before `if (!slot.eventJet) slot.eventJet = MakeEvent(i, true);`:

The jetpack's receiver gets its own copies: it runs in the effect's update, maybe on another thread than PlayerControls,
and relinking shared events there could cut PlayerControls' walk short.

**Line 645**, before `const RE::InputEvent* WithOwn(int a_receiver, RE::BSInputEventReceiver* a_this, const RE::InputEvent* a_head)`:

[Input] bStepEachReceiver: each control stepped at this receiver's turn, from its own view (StepSeen), into events of its own.
PlayerControls and MenuControls still share what a handler leaves: an event of one takes the handled the other left on the same
step this headset frame, as the pad's one object would carry it from PlayerControls on to MenuControls.

**Line 694**, before `if (pressed && a_receiver < 2 && slot.seen[1 - a_receiver].track.was && slot.pressSerial[1 - a_receiver] != g_batchSerial && g_logged < kMaxLogged) {`:

The case this is for: the other of PlayerControls and MenuControls had this press in a headset frame this one missed.

**Line 712**, before `const RE::InputEvent* WithOurs(int a_receiver, RE::BSInputEventReceiver* a_this, const RE::InputEvent* a_head)`:

NGVR's events for this frame before the receiver's first new one, once for each receiver.
Each event takes the receiver's count, which the queue has just set to its own (0x141673ae0), as its time: the pad's have
theirs from the same count.

**Line 720**, before `const bool dry = DryPresses(), skip = GetSettings().skipActionEvents || dry;`:

[Debug] fDryPressesAfterSeconds: made and logged, not sent.

**Line 742**, before `void LogEvents(const char* a_who, const RE::InputEvent* a_head, void* a_caller)`:

[Debug] bLogInputEvents: who calls each receiver, and each button event while one is down and as it's let go.

**Line 756**, before `if (b->value != 0.0f && b->heldDownSecs > 0.02f && (e->timeCode % 10) != 0 && e->timeCode != static_cast<std::uint32_t>(-1)) continue;`:

A held button: its first three events and then every tenth.

**Line 774**, before `void LogTaken(const char* a_who, const RE::InputEvent* a_head, const RE::InputEvent* a_theirs)`:

[Debug] bLogInputEvents: NGVR's own presses and let-gos as a receiver left them, whether one of its handlers took them.

**Line 787**, before `std::mutex       g_lock;`:

Whether the two receivers ever run at once: PlayerControls runs on the game's main thread and MenuControls on its workers, and
Build, Resolve and the linking share state. Measured (act31, the Pip-Boy and the pause menu opened): one after the other, never
overlapping. g_lock keeps NGVR's part to one at a time anyway. Each receiver's thread as it changes (the first few) and each
overlap (the first few) are logged.

**Line 809**, before `std::atomic<bool>          g_moveOn{ false };`:

[VATS] bWalk (Move): the stick NGVR moves the player by, and its event. The game's ThumbstickEvent vtable is taken from one of the
pad's own as it passes (the address library's, ID 528982, until one has, and checked against it once).

**Line 812**, after `std::atomic<bool>          g_moveRest{ false };`: one event at rest still to send

**Line 854**, before `std::atomic<bool>  g_playerJump{ false };`:

[Workshop] bOffTriggerWires: Jump to PlayerControls alone (JumpToPlayer), an event of NGVR's own each frame it's held and one as
it's let go, as the pad's would be. The pad's Y, pointed at a thing that takes a wire, is the workshop's Attach Wire and no jump
(wir2, wir3); this one, never given to MenuControls, jumped there (wfj0: 85 units) and began no wire. The power armor's jetpack
hears Jump through a receiver of its own (HookedJet), which the pad's Y reached: it gets its own copies (a_jet), each receiver
with its own track, as it may run on another thread.

**Line 921**, before `REL::THookVFT<Receive>* g_jet = nullptr;`:

The power armor's jetpack takes Jump through a receiver of its own, not through PlayerControls: JetpackEffect (vtable ID 452969)
is a BSInputEventReceiver at +0xA8 (vtable 0x1425499f0, ID 220155, CommonLibF4's VTABLE::JetpackEffect[1], its complete object
locator naming .?AVJetpackEffect@@ at offset 0xA8), whose update (slot 5, 0x140b80a10) has the input queue hand it the frame's
new events (0x141673ae0, with this + 0xA8); its one slot, 0x1409a37c0 (ID 2219708), offers each to the handler at +0xB8, which
starts and stops the thrust (decompiled). So with bSendActions NGVR's Jump reaches it here too, from copies of its own.
