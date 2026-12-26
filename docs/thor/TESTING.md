# What was tested, and what wasn't

As of 26 December 2026.

**On a real AYN Thor**, the owner of one installed both apps that day. The display test app "seems to be working perfectly", and Exult DS "seems to be working great". The game was *The Black Gate*. Which windows and buttons were tried was not written down, so the list at the end is still open.

Everything else below was tested without a Thor, and with Exult's free demo game, because the files of *The Black Gate* and *Serpent Isle* can't be included. The demo has the same windows and rules, but few items, plain pictures and little conversation.

## Where

- **PC**: Linux build with the panel in a second window of 1240 x 1080 and a simulated gamepad.
- **Emulator**: Android 13 (x86_64), 1920 x 1080, with a simulated second display of 1240 x 1080. It has no graphics acceleration, so it says nothing about speed. Its picture of the second display is sometimes a few frames behind; Android's own records show that the game had drawn them.

## Results

| What | PC | Emulator |
| --- | --- | --- |
| Launcher opens and starts the engine; audio opens | - | works |
| Panel at 310 x 270, enlarged 4 times, on the second display | works | works |
| Panel shows date, load, portrait, health and buttons | works | works |
| Touch on the second display arrives at the right place | works | works |
| Name of a new character with the panel's keyboard | works | works; Android's own keyboard stays away |
| Bags and inventory on the panel, dragging things | works | inventory opens; dragging not tried |
| Statistics and Exult's menu on the panel | works | works |
| Conversation answers on the panel | works | not tried |
| Scroll text, notebook typing | works | not tried |
| Asking for a target | works | not tried |
| Save with the panel's keyboard, overwrite, load | works | loading works; saving not tried |
| Start with the screens still swapped from last time | not tried | works |
| Start without a second display | works | works up to the first menu |
| Setting *Second screen* | works | the row is there |
| Swapping and swapping back | works | works |
| Losing the second display, also while swapped or with windows open | works | works while swapped; open windows not tried |
| Getting the display back | works | works; the swap is restored |
| Home button and return, while swapped | - | works |
| Swiping the app away | - | ends without an error message |
| Engine stops on an error | - | closes cleanly and returns to the launcher |
| Gamepad: Select, X, B, right stick | works | works |
| Gamepad: D-pad, Y, Start | works | D-pad works; the others not tried |
| Processor use when idle | 1.8 % of one core | not measured |

The unmodified Exult also was built as an APK, to be sure that the build itself works. The APK for the Thor (arm64) comes from the same source as the one in the emulator, but it can't run there: it was only checked for its libraries and signature.

## Not tested by the developer

- *The Black Gate* and *Serpent Isle*: portraits, a full party, long answers, spellbooks, maps, intro films, music and speech.
- Mods, and importing or exporting savegames in the launcher. Their code was not changed.
- Gamepad: L1, R1, L2, R2, and A on an item.
- Spellbook, item menu and shortcut bar together with the panel.
- Sleep and waking up, battery use, frame rate and heat.
- Long sessions.

## Known limits

- The app opens on the display on which you start it. Start it on the upper screen.
- The game fills the screen, as in the original app, so its pixels aren't square.
- On Android, the demo game needs `exult_si.flx`, which the launcher only installs with *Serpent Isle*. The unmodified app has the same limit.
- Upstream has no **Quit** button on Android. Swipe the app away to close it.

## Checks on a real Thor

First install the test app from [`android/display-test`](../../android/display-test). It needs no game files.

1. Start it on the upper screen. It lists the displays and fills the lower one. Note both sizes, and whether a system bar covers part of the lower one.
2. Touch the corners of the lower screen. The marks should appear under your finger.
3. Press gamepad buttons after touching the lower screen. They should still be listed.

Then Exult DS, with your own files:

1. Install a game in the launcher and start it. Is the panel complete and sharp on the lower screen?
2. Play for ten minutes: walk, open bags, talk to someone, fight, read a book, cast a spell.
3. Try each button in the gamepad table of the [README](../../README-THOR.md).
4. Save, close the app, start it again, load.
5. Swap with Select, then swap back.
6. Put the device to sleep for a minute while the game runs, and wake it up. Do it again while swapped.
7. Press Home, use another app on the lower screen, and come back.
8. Load a savegame from the official app, and try a mod if you use one.

If something fails, the **Console Log** tab of the launcher and a photo of both screens are the most useful things to have. Lines with `Second screen` are from the new code.
