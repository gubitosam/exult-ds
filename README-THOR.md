# Exult DS: Exult on two screens

Exult DS is [Exult](https://exult.info) for Android devices with two screens, made for the AYN Thor. The game is on one screen. The other one has a touch panel: the party, health, gold, bags, conversation answers, shortcuts and a keyboard. The panel comes from [Exult for Nintendo 3DS](https://github.com/Rrhapsod/Exult-3DS).

Everything else is Exult as it was: the launcher, savegames, mods, music and settings. Without a second screen, the app looks and works like the original one.

**You need your own copy of Ultima VII.** No game files are included.

## Install

1. Get your *Ultima VII: The Black Gate* or *Serpent Isle* files onto the device. [android/README.md](android/README.md) lists the archives that the launcher can read.
2. Copy the APK to the device and open it. Android asks you to allow installing from that app.
3. Start **Exult DS** on the upper screen. In the **Games** tab, install your game from its archive. The **Audio Data** and **Mods & Patches** tabs are optional.
4. Press **Launch Exult** in the first tab. The panel appears on the lower screen.

The app is separate from the official Exult (its id is `info.exult.ds`), so you can have both. They don't share games, settings or savegames: install your game again in Exult DS. To take savegames along, export them in the official app's **Savegames** tab and import them in the same tab here.

## The panel

| What | Touch does |
| --- | --- |
| Portrait | opens that person's inventory |
| Top bar (day, gold, load) | opens the keyboard |
| Bag, Spells, Map, Notes, Keys, Eat | what they say; an item that you don't have is not used |
| Combat | turns combat on and off |
| Target | asks for a target on the game's screen |
| Stats, Menu | opens the statistics or Exult's menu |

- Bags, inventories, statistics and menus open on the panel. Drag things between them as usual. **Back** closes everything.
- In a conversation, the answers are on the panel.
- The keyboard comes up by itself when there is something to type.
- A finger can't drag from one screen to the other. Use the pointer of the gamepad for that: hold **L1** and move it with the right stick.

## Gamepad

| Control | Does |
| --- | --- |
| Left stick | walk |
| D-pad | run; arrow keys in menus |
| Right stick | mouse pointer, on both screens |
| A | act on what is under the pointer |
| B | back, or combat on and off |
| X | inventory |
| Y | statistics |
| L1, R1 | left and right mouse button |
| L2 | eat |
| R2 | use keys |
| Start | close, or menu |
| Select | swap the screens |

## Settings

**Menu > Game Display > Second screen** has three choices:

- **Panel**: the game is on the main screen and the panel on the second one.
- **Game**: the other way round.
- **Off**: one screen only, like the original Exult.

In `exult.cfg`, these are `enabled` and `swapped` (yes or no) in `config/video/dualscreen`. On Android, `enabled` is on unless you change it. Any second display that Android offers to apps is used, so a TV that you connect gets the panel too. Choose **Off** if you don't want that.

On a computer, the panel is off by default. If you turn it on, it is a second window. That is how it was tested; `window/width` and `window/height` in the same place set its size.

The game fills the screen, as in the original app, so pixels aren't square. **Menu > Video Options** changes that.

## More

- [Building](docs/thor/BUILDING.md)
- [Changes to Exult](docs/thor/CHANGES.md)
- [What was tested, and what wasn't](docs/thor/TESTING.md)
- [Architecture](docs/thor/ARCHITECTURE.md)

Exult and this port are free software under the [GNU GPL](COPYING), version 2 or later.
