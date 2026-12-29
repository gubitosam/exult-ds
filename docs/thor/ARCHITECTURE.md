# Exult DS architecture report

December 26, 2026

Exult DS is built on current upstream Exult, with the Exult-3DS touch panel ported onto a second Android display. It stays one app with one game engine and one save folder.

## Recommended base

The base is [upstream Exult](https://github.com/exult/exult) at commit `7b2f844bf` (1.13.1git, 12 December 2026), not the Exult-3DS tree. Later upstream versions are merged in; [CHANGES.md](CHANGES.md) names the current one.

- **Upstream already has a working Android port.** It includes the launcher, game and mod installers, savegame export and signing.
- **Exult-3DS is a small change on top of upstream.** [The repository](https://github.com/Rrhapsod/Exult-3DS) is one commit. Compared with the closest upstream commit, 76 code files differ (about 5,000 lines added, 80 removed). The other changes are a Portuguese translation, fonts and 3DS packaging.
- **Much of that change is tied to Nintendo hardware**, such as its graphics, memory and file layers. The panel, touch and keyboard logic is separate enough to port.
- **Future upstream updates stay mergeable.** New code sits in its own files, and existing files get short hooks.

## How the parts fit together

```
   Exult engine                    Panel, keyboard and gamepad *
   World, party, items,     <----  Ported from Exult-3DS.
   conversations, saves            Touches become normal game input
        |                               |
   Image_window             <---->  Dual_screen *
   Upstream drawing,                Layout, window placement,
   scaling and layers               swap, recovery
        |                               |
   SDL window                       Dual_display *
   Upper screen: the game           Lower screen. Android: a Presentation
   with its touch and mouse         window. Desktop: a second window
```

The parts with a * are new. Only `Dual_display` knows about Android; everything above it also runs on a PC.

## Important files and classes

| Part | Files | Change |
| --- | --- | --- |
| Second-screen logic | `dualscreen.{h,cc}` (`Dual_screen`) | New. Layout, window placement, swapping, loss of the screen |
| Panel | `dualscreen_panel.{h,cc}` | New. Portraits, health, gold, bags, answers, buttons |
| Touch keyboard | `dualscreen_kbd.{h,cc}` | New. Appears when text is needed |
| Gamepad | `dualscreen_pad.{h,cc}` | New. The 3DS button layout on a standard pad |
| Screen interface | `dualscreen_display.h` (`Dual_display`) | New. Pixels out, touches in; one version per platform |
| Desktop simulator | `dualscreen_sdl.{h,cc}` | New. Shows the panel in a second PC window for testing |
| Android screen | `android/lib/src/DualDisplay_Android.cc`, `SecondScreen.java` | New. Android’s second display and its touch |
| Drawing | `imagewin/imagewin.{h,cc}` (`Image_window`) | Small. Lets a second view draw the layers below the game |
| Windows | `gumps/Gump_manager.cc`, `Gump.cc` | Small. Places windows on the second screen |
| Conversations | `usecode/conversation.{h,cc}` | Small. Lets the panel show the answers |
| Main loop | `exult.cc`, `gumps/gump_utils.h` | Small. Runs the second screen, also inside waiting loops |
| Settings | `gumps/GameDisplayOptions_gump.cc` | Small. “Second screen: Off / Panel / Game” |

## What comes from Exult-3DS

**Ported**

- The panel and its modes: status, answers, “touch to continue”, target picking and keyboard.
- The idea of a “desk” directly below the game picture. Bags and windows moved there are drawn on the second screen, and the engine still treats them as ordinary windows.
- Turning panel touches into the engine’s own mouse events, so no game rules are duplicated.
- The gamepad layout.

**Left out**

- The Nintendo graphics, memory, file and audio code, and the 3DS exit handling.
- The Portuguese translation and its fonts.
- 3DS-only bug workarounds.

**Different on the Thor**

- Both screens accept touch. On the 3DS only the lower one does.
- The lower screen gives a 310 × 270 pixel panel at 4× size.
- A finger cannot drag an item from one screen to the other. The gamepad pointer or the item menu does that.

## Android requirements and build tools

- **App support:** Android 9 (API 28) or later, as upstream. Without a second display it runs in the original single-screen way.
- **Second display:** Android’s [`Presentation`](https://developer.android.com/reference/android/app/Presentation) window, which must not take keyboard or gamepad focus from the game.
- **Drawing:** the panel is written straight to its own surface, only where it changed. SDL supports a single window on Android, so the panel cannot be a second SDL window.

| Tool | Version upstream uses |
| --- | --- |
| SDL | 3.4.22 |
| Android NDK | 27.2.12479018 |
| Android platform and build-tools | 34 / 34.0.0 |
| CMake | 3.22.1 |
| Android Gradle plugin | 8.7.3 |

The other tools are a C++ compiler, autotools, Gradle 8.7 or newer and a JDK. No new library is added.

## Risks

⚠️ On a real AYN Thor, there was only a first try, which went well. The device facts come from other developers’ notes ([heimdall issue 3](https://github.com/hazm8/heimdall/issues/3), [ss-delta Android notes](https://github.com/vita-recomps/ss-delta/blob/main/docs/09-android.md)): Android 13, a 1920 × 1080 upper screen and a 1240 × 1080 lower touch screen.

| Risk | Answer |
| --- | --- |
| Android’s bars cover part of the lower screen | The panel is laid out inside the area Android reports as free |
| The lower display disappears or is taken by another app | Windows and answers return to the main screen; the panel comes back with the display |
| Opening the panel steals gamepad input | Its window never takes focus |
| The app opens on the lower screen | Start it on the upper screen. The app doesn't move itself, because which display counts as the main one must first be seen on a real Thor |
| Other displays, such as a TV or a cast, are taken for the Thor’s lower screen | The second screen can be turned off in the settings |
| Text and pictures differ in the full games | Needs your own Black Gate and Serpent Isle files; so far only Exult’s free demo was used |

## Implementation sequence

1. Study both codebases and build upstream unmodified on the desktop. **Done.**
2. Port the panel, windows, keyboard and gamepad behind a screen interface, tested with a simulated second window. **Done.**
3. Add the Android second display, with a small test app for display detection, drawing and touch. **Done, in an emulator.**
4. Build upstream’s unmodified Android app as a reference, then the Exult DS debug APK. **Done.**
5. Test saving, loading, swapping, pausing and reconnecting. **Done on a PC or in an emulator, with the demo game.** See [TESTING.md](TESTING.md). Speed still has to be measured on a Thor.
6. Write the build guide, change list and test record, then test on a real Thor. **First tries on a Thor went well; the detailed list in TESTING.md is still open.**
