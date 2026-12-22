# NGVR: how to install and play

NGVR turns the normal, flat version of Fallout 4 into a VR game: a picture for each eye, your hands in the world, guns you aim and reload
by hand, holsters, melee, and menus you point at.

**This is an alpha.** Expect faults, and keep a copy of your saves. Most testing has been on one computer: Linux (Proton), an NVIDIA
RTX 5060 Ti, and a Quest 2 through ALVR and SteamVR. **Windows has only had a few short runs**, with a Quest 2 and a Quest 3 through Meta
Quest Link and SteamVR: the world shows in the headset, and walking, DLSS and foveated shading have worked, but most of the mod is untried
there. Windows reports are very welcome. Other headsets and AMD or Intel cards are untested.

## What you need

- Fallout 4 on Steam, the flat game (not Fallout 4 VR), **version 1.11.240**. NGVR won't load with any other version. To see yours,
  right-click `Fallout4.exe`, then Properties, then Details.
- F4SE, the Fallout 4 Script Extender, for 1.11.240 (0.7.9): https://f4se.silverlock.org links to the download.
- Address Library for F4SE Plugins, the file for 1.11.240: https://www.nexusmods.com/fallout4/mods/47327
- Extended Dialogue Interface (XDI), the file for 1.11.240: https://www.nexusmods.com/fallout4/mods/27216. NGVR's conversations
  are made for its list of lines; the game's own dialogue wheel isn't tested.
- SteamVR, and a headset it can use with two tracked controllers. The buttons below are named as on a Quest.

Optional mods, supported but not needed:

- FallUI (its HUD, Inventory and Icon Library parts). NGVR works with the game's own menus and HUD too.
- See-Through Scopes. NGVR draws the game's own scopes magnified without it.

## Install

NGVR comes as `NGVR-<version>.zip` from the Releases page of https://github.com/SantanaFtRobThomas/NGVR. Unzip it anywhere first.

1. Start the flat game once, so it makes its settings files. In its launcher's Options choose **Windowed Mode** and a small size such as
   1280 x 720. The headset's picture has its own size, so this only affects the window on your monitor.
2. Install F4SE: put `f4se_loader.exe` and `f4se_1_11_240.dll` in the Fallout 4 folder, beside `Fallout4.exe`.
3. Install Address Library. You should end up with `Data\F4SE\Plugins\version-1-11-240-0.bin`.
4. Install XDI, with a mod manager or by copying its `Data` folder over the game's. You should end up with `Data\F4SE\Plugins\XDI.dll`,
   and `XDI.esm` ticked in the game's list of mods.
5. Open NGVR's `Game folder` and copy **everything in it** into the Fallout 4 folder. You should then have:
   - `openvr_api.dll` beside `Fallout4.exe`
   - `NGVR.dll`, `NGVR.ini` and `NGVR-Weapons.ini` in `Data\F4SE\Plugins`
6. Only if you use these mods, copy the matching folder from `Optional` as well: *Patch for Weaponsmith Extended 2*, *Patch for Loads of
   Ammo*.

With a mod manager, remember that `openvr_api.dll` has to be beside `Fallout4.exe`, not in `Data`. Copy that one by hand.

Avoid ENB, ReShade, and other mods that change how the game draws. They haven't been tried with NGVR.

### DLSS (optional, NVIDIA cards)

DLSS gives a sharper picture or a faster one, and is the best way to smooth jagged edges. NVIDIA's files can't be included here, so:

1. Download `streamline-sdk-v2.14.16.zip` from https://github.com/NVIDIA-RTX/Streamline/releases
2. Make the folder `Data\F4SE\Plugins\NGVR_Streamline`.
3. From the zip's `bin\x64` folder copy these four into it: `sl.interposer.dll`, `sl.common.dll`, `sl.dlss.dll`, `nvngx_dlss.dll`. Take
   them from `bin\x64` itself, not from its `development` folder.
4. In `NGVR.ini`, under `[DLSS]`, set `bEnable=1` and `sMode=Quality`. If the game runs too slowly, try `Balanced` or `Performance`.

**Dynamic scaling.** With DLSS on, NGVR can draw the world smaller whenever the graphics card can't keep up with the headset, then let
DLSS scale it back up. The picture goes softer for a while instead of stuttering, and sharpens again when there's room. To use it, set
these under `[DLSS]` before you start the game:

    sMode=Quality
    fRenderFraction=1
    bDynamic=1

It then draws anywhere from each eye's whole size down to half its width and height (`fDynamicMin=0.5`). Below two thirds it uses
NVIDIA's M model, which looks better at small sizes but costs more. If frames are still late at half size, it drops to a third
(UltraPerformance) until there's room again; `bDynamicUltra=0` stops it at half. To change these while you play, use the *Upscaling*
part of the settings' *Performance* page, though anything larger than the game started with waits for the next start.

Dynamic scaling does nothing with `sMode=DLAA` or `UltraPerformance`, or with `[Stereo] bBorrowRightEye` on. It only helps when the
graphics card is what slows the game down, not the processor. Keeping DLSS ready for the smaller sizes uses more of the graphics card's
memory; `bDynamicRungViewports=0` saves that, at the cost of a short hitch at each switch.

### Linux (Proton)

Set the game's launch options in Steam to this, all on one line:

    PROTON_ENABLE_NVAPI=1 DXVK_ENABLE_NVAPI=1 bash -c 'exec "${@/Fallout4Launcher.exe/f4se_loader.exe}"' -- %command%

This makes Steam start `f4se_loader.exe` in place of the launcher. It's a common way to do it, but NGVR's own testing started
`f4se_loader.exe` with Proton Experimental from a script instead, so tell us if it doesn't work for you. The two `NVAPI` settings are only
for DLSS.

### Foveated shading (optional)

Foveated shading draws the edge of your view more coarsely, which saves graphics card time where you don't look closely. It needs a card
with variable-rate shading, and it's off by default. To turn it on, set `bFoveatedShading=1` and `bFoveatedKeepsDetail=1` under
`[Stereo]` in `NGVR.ini`, plus the step for your system:

- **Windows:** nothing more to install. NGVR uses NVIDIA's own driver for it, so it needs an NVIDIA card (GeForce GTX 16 or RTX 20
  series or newer). After a start, `NGVR.log` says `foveate: NVIDIA's NVAPI found` when it's working, or why it's off.
- **Linux (Proton):** copy `d3d11.dll`, `dxgi.dll` and `dxvk.conf` from *Optional/Linux (Proton) foveated shading* beside
  `Fallout4.exe`. These files are for Proton only: on Windows they leave the headset empty.

## First start

1. Turn on the headset and start SteamVR.
2. Start the game with `f4se_loader.exe` (on Linux, from Steam with the launch options above), not with the normal launcher.
3. Load a save. Stand where you want to play, face forward, and hold **both stick clicks** for about half a second to recentre.
4. Keep **both stick clicks** held for two seconds to open NGVR's settings. *NGVR SETTINGS* in the pause menu opens them too. On the
   **Calibrate** page, follow the steps for your height, playing seated, and your arms. Then press **Save**.

If the game starts but stays flat on your monitor, see "If something goes wrong".

## Controls

| Control | In play |
|---|---|
| Left stick | Walk. Click: sprint |
| Right stick | Turn. Up: jump (hold for a jetpack). Down: sneak. Click: quick menu |
| Right trigger | Fire. Click things in menus |
| Left trigger | VATS, with that hand held up beside your face. Also answers the game's own prompts, such as a level-up |
| Grips | Grab and throw things, hold a gun with both hands, use holsters, reload |
| A | Activate. With a gun out and nothing to activate: release the magazine |
| B | Pip-Boy. Hold: light |
| X | Draw your weapon. Hold: put it away. In power armor: activate, hold to get out |
| Y, or the left menu button | Pause. Hold Y near a workbench in a settlement: workshop mode |
| Both stick clicks | Half a second: recentre. Two seconds: NGVR's settings |

In menus, point with the right hand, pull the trigger to click, and press B to go back.

**Left-handed?** Turn on *Left-handed* on the settings' *Quick* page. The gun, triggers, grips, A and X change hands. The sticks, B and Y
stay. The *Controls* page changes any of it.

## Playing

**Quick menu.** Click the right stick, then point at a section and pull the trigger: weapons, grenades, aid, food, armor, ammo, your
favourites. Click the stick again to close it.

**Reloading.** Press A and the magazine comes free; let it drop, or pull it out with your left grip while you hold A. Reach over your
shoulder and squeeze the left grip for a fresh one, and bring it to the gun. If the chamber is empty, take the slide or bolt
with your left trigger, draw it back and let go. Shotguns and other guns that load one round at a time take them from over the
shoulder too.

**Revolvers and the double-barrel shotgun.** Tap A and the gun swings open and empties; unfired rounds go back to your inventory.
Reach over your shoulder and squeeze the left grip for a fresh load, and bring it to the open cylinder or barrels. Flick the muzzle up,
or tap A again, to close it.

**Cocking a revolver.** The .44 revolver, the Western Revolver and the Pipe Revolver are cocked by hand, as are Weaponsmith Extended 2's
revolvers with its patch. After each shot the hammer stays down and the trigger only clicks. To cock it, put your left hand on the
hammer, squeeze the grip and draw it back about 2 cm. Or, with the gun hand, hold its grip and flick that hand's stick back. While you
hold that grip, the flick does nothing else. To have the game cock them for you, set `bHammers=0` under `[Reload]`.

**Two hands.** Squeeze the left grip near the barrel to steady a gun with both hands.

**Holsters.** A small square marks each place. Point the gun down beside your right hip and squeeze the right grip to put it away; squeeze
it there again to draw. The place on your chest holds a second gun, a pistol only.

**Grenades.** Equip one, reach over your shoulder with your gun hand and hold the grip. Take the pin with the other hand's grip and pull
it away, which lights the fuse, then swing and let go. Mines and throwing knives have no pin.

**Melee.** Swing, and the blow lands where it touches. Hold the trigger as you swing for a power attack. Hold the weapon across in front of
your face to block. You can also hit with a gun, and punch with your fists out.

**VATS.** Raise your left hand beside your face and pull its trigger. Time almost stops, and you aim and shoot (or swing) by hand. Every
shot costs Action Points, and VATS ends when they run out. With the critical meter full, press X, then shoot.

**Grabbing.** Reach for something and squeeze the grip to pick it up; let go as you swing to throw it. For something further off, point
your palm at it and squeeze the grip, flick your hand towards you, and squeeze again as it arrives to catch it. Let go behind your
shoulder to put it in your inventory. Hold food, drink or chems to your mouth to use them. Pull the trigger to equip a weapon you're
holding.

**Workshop mode.** It starts in *General*, where you walk as usual, pick things up with the right trigger and scrap them with A. Tap Y for
the build menu: the left stick works it, the right stick turns what you hold, and the right trigger places it. Hold a grip there to walk.
Hold Y to leave.

**Power armour.** Activate the frame to get in. Hold X to get out.

## Settings

Everything can be changed in the headset or in `Data\F4SE\Plugins\NGVR.ini`, where each setting is explained. NGVR notices when you save the
file. Some settings wait for the next start, and the menu marks those. A line you delete goes back to the value NGVR comes with.

If you feel sick, keep the snap turns, and keep *No camera shake* on. If the game runs too slowly, try the settings' *Performance* page, and
lower the headset's resolution in SteamVR.

**Adjusting how things sit in your hand.** Draw the weapon, open the settings, and choose *Adjust this weapon's grip*. The sticks turn and
move it, A saves, B cancels. NGVR keeps it in `NGVR-Weapons.ini`.

## If something goes wrong

| What happens | What to try |
|---|---|
| The game stays flat | Start SteamVR first, and start with `f4se_loader.exe`. Check that `openvr_api.dll` is beside `Fallout4.exe` |
| On Windows, the headset stays empty while the game runs | Update to 0.0.2alpha or newer. If `d3d11.dll` and `dxgi.dll` from the Linux option are beside `Fallout4.exe`, delete them and `dxvk.conf` |
| You have no hands, and the view stays put while your character walks | The save was made in third person. Update to 0.0.3alpha or newer, or switch to first person in the flat game and save again |
| Menus open as an empty frame, and the HUD is missing | The game is in full screen, or its window is bigger than the eye's picture. Update to a version after 0.0.3alpha, or choose **Windowed Mode** at 1280 x 720 in the game's launcher |
| There's no `NGVR.log` | NGVR didn't load: check the game's version, F4SE and Address Library |
| You're too tall, too short or facing the wrong way | Recentre, then use the *Calibrate* page |
| The picture stutters | The *Performance* page, DLSS, or a lower resolution in SteamVR |
| Something odd after changing settings | Put back the `NGVR.ini` from the zip |

**Reporting a fault.** Click the game's window on your monitor, then press **F10** where it happens: NGVR notes the place and what you were
holding in its log. Send the log with a few words on what you did and what you saw, your headset, your graphics card, and whether you're on
Windows or Linux. The log is `Documents\My Games\Fallout4\F4SE\NGVR.log`, with the five before it as `NGVR.1.log` to `NGVR.5.log`. It lists
folder paths, which can include your Windows user name: look through it before you post it in public.

## Updating and removing

**Updating.** Copy the new files over the old ones, but keep your own `NGVR-Weapons.ini` if you've adjusted any grips. The new `NGVR.ini`
replaces your settings, so note what you changed first.

**Removing.** Delete from `Data\F4SE\Plugins` everything whose name starts with `NGVR`, and `openvr_api.dll` from beside `Fallout4.exe`. If you
used the Linux option, delete `d3d11.dll`, `dxgi.dll` and `dxvk.conf` too. NGVR adds no plugin of its own to the game's load order.

## Licence

NGVR is free software under the GNU GPL, version 3 (`LICENSE.txt`). Whoever passes it on has to pass on its source as well, in the zip whose
name ends in `-source`. Credits are in `THIRD-PARTY.txt`. NGVR isn't made or supported by Bethesda, Valve, Meta or NVIDIA.
