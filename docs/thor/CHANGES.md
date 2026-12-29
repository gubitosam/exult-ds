# Changes to Exult

Based on Exult commit `4533e1c4e` (1.13.1git, 28 December 2026). New code is in files of its own. Existing files only have short additions, so that new versions of Exult can be merged.

## New files

| File | Purpose |
| --- | --- |
| `dualscreen.{h,cc}` | `Dual_screen`: layout, where windows go, touches, swapping, losing the screen |
| `dualscreen_panel.{h,cc}` | `Dual_panel`: what the panel shows and what its buttons do |
| `dualscreen_kbd.{h,cc}` | `Dual_keyboard`: the keyboard on the panel |
| `dualscreen_pad.{h,cc}` | `Dual_gamepad`: pointer and shortcuts with a gamepad |
| `dualscreen_display.h` | `Dual_display`: what a platform has to provide |
| `dualscreen_sdl.{h,cc}` | the second screen as a window on a computer, for tests |
| `android/lib/{include,src}/DualDisplay_Android.*` | the second screen on Android, C++ side |
| `android/app/src/main/java/info/exult/SecondScreen.java` | the same, Java side |
| `android/display-test/` | a small app that checks a device's two screens without Exult |

## Changed files

| File | Change | Without a second screen |
| --- | --- | --- |
| `exult.{h,cc}` | creates and runs `Dual_screen`; `Resize_main_window()` for swapping | no effect |
| `imagewin/imagewin.{h,cc}`, `iwin8.{h,cc}` | a `Second_view` draws the layers that are on the panel; layers outside of the screen are skipped | same picture |
| `imagewin/imagewin.{h,cc}` | `renew_surface()`: SDL 3.4 can keep drawing on a surface that Android replaced, which left the game's screen black after a swap | also runs when the app comes back from the background |
| `gumps/Gump_manager.cc`, `Gump.cc` | new windows are placed on the panel; the shortcut bar is hidden while there is a panel | no effect |
| `gumps/gump_utils.h` | the panel also runs while a menu waits | no effect |
| `gumps/GameDisplayOptions_gump.{h,cc}` | the setting "Second screen" | one more row |
| `gumps/Gump_button.h`, `Spellbook_gump.cc` | buttons can say that they need a double click (spells), for the gamepad | no effect |
| `gumps/ItemMenu_gump.cc` | frees its layer when closed | fixes a leftover picture |
| `gumps/Newfile_gump.{h,cc}` | ends text input when a name was saved or the box closes | the on-screen keyboard goes away |
| `gumps/ShortcutBar_gump.cc` | ignores input while hidden | no effect |
| `usecode/conversation.{h,cc}`, `ucmachine.h` | the panel can read and show the answers | no effect |
| `effects.cc`, `drag.cc`, `gamerend.cc` | texts and dragged items on the panel | no effect |
| `data/exultmsg.txt` | texts 0xB40 to 0xB53 | not used |
| `android/app/build.gradle.in`, `strings.xml`, `shortcuts.xml` | id `info.exult.ds`, name Exult DS and its own version number, to be installed next to the official app | the same |
| `android/.../ExultActivity.java` | owns `SecondScreen` and passes the activity's start and stop on | no effect |
| `android/lib/src/TouchUI_Android.cc` | no buttons on top of the game while there is a panel | no effect |
| `Makefile.am`, `Makefile.common`, `Makefile.mingw`, Visual Studio and Xcode projects | the new files | - |

## Versions

- **1.1**: Exult's changes from 13 to 28 December 2026. Dead companions stay in savegames, so that they can be resurrected; very high statistics no longer damage a savegame; ships and carts no longer jump when they turn or drift when steered with keys; Exult's own texts in Brazilian Portuguese.
- **1.0**: the first release, based on Exult commit `7b2f844bf`.

## What is different from the 3DS version

- Both screens can be touched, also when they are swapped.
- The panel is 310 x 270 pixels, 4 times enlarged, instead of 320 x 240.
- Its Portuguese translation (Exult has one of its own since Exult DS 1.1; the panel's texts are in English) and everything that is only needed on a 3DS (graphics, memory, files, sound) were left out.
