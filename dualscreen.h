/*
 *  dualscreen.h - Panel, windows and keyboard on a second (touch) screen.
 *
 *  Copyright (C) 2026  The Exult Team
 *
 *  This program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program; if not, write to the Free Software
 *  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
 */

#ifndef DUALSCREEN_H
#define DUALSCREEN_H

#include "dualscreen_display.h"
#include "dualscreen_kbd.h"
#include "dualscreen_pad.h"
#include "dualscreen_panel.h"

#include <functional>
#include <memory>
#include <optional>

class Game_object;
class Gump;

/*
 *  The game itself stays on the main screen, painted as always. On the second
 *  screen there is a panel with the party, some numbers and shortcuts, which
 *  makes room for the open windows (gumps), the answers in a conversation or a
 *  keyboard when needed. This is based on what Exult for the Nintendo 3DS by
 *  Renan Rondon does.
 *
 *  While a game is being played, the second screen is the 'desk': an area of
 *  the main window's display coordinates that is right below what can be seen
 *  of it (or right above, when the screens are swapped). Gumps that are placed
 *  there, the mouse pointer and dragged things work as everywhere else, but get
 *  shown on the second screen. Touches on them become mouse events there; other
 *  touches become the key presses that do the same job. So nothing about how
 *  the game works has to be known here.
 *
 *  Everything runs on the main thread, in tick(), which every loop that waits
 *  for input calls by way of Delay().
 */
class Dual_screen {
public:
	// Where the panel is. 'Pixels' of it are enlarged to whole multiples.
	struct Layout {
		int   width  = 0;    // Size of the panel in its pixels.
		int   height = 0;
		int   scale  = 1;    // Screen pixels per panel pixel.
		int   x      = 0;    // Upper left corner on the second screen.
		int   y      = 0;
		float left   = 0;    // The desk, in display coords. of the main window.
		float top    = 0;
		float unit   = 1;    // Display coords. per panel pixel.

		bool operator==(const Layout& o) const {
			return width == o.width && height == o.height && scale == o.scale && x == o.x && y == o.y && left == o.left
				   && top == o.top && unit == o.unit;
		}
	};

private:
	static std::unique_ptr<Dual_screen> instance;

	std::unique_ptr<Dual_display> display;
	Dual_panel                    panel;
	Dual_keyboard                 keyboard;
	Dual_gamepad                  gamepad;

	SDL_Surface* base    = nullptr;    // The panel or keyboard without anything on it.
	SDL_Surface* picture = nullptr;    // What is on the second screen.
	Layout       layout;
	unsigned     serial         = 0;    // Of the display's contents.
	unsigned     window_serial  = 0;    // Of the main window's surface.
	bool         enabled        = false;
	bool         swapped        = false;
	bool         connected      = false;    // The second screen can be used.
	bool         playing        = false;    // In the game, not in a menu.
	bool         redraw         = true;     // Everything has to be drawn.
	bool         keyboard_shown = false;    // Instead of the panel.
	bool         in_tick        = false;
	bool         swap_wanted    = false;

	// Touches
	enum class Touching {
		nothing,
		panel,
		keyboard,
		window
	};

	Touching touching = Touching::nothing;
	float    down_x = 0, down_y = 0;    // Where the button went down...
	float    off_x = 0, off_y = 0;      // ...and how far from the real touch.
	Uint64   last_up = 0;
	bool     moved   = false;

	// A change of the main window's size
	int    new_width = 0, new_height = 0;
	Uint64 new_size_since = 0;

	explicit Dual_screen(std::unique_ptr<Dual_display> disp);

	void   update_connection();
	void   update_window_size();
	void   set_connected(bool on);
	void   apply_swap();
	Layout figure_layout(const Dual_display::Status& status) const;
	bool   make_surfaces();
	void   rearrange(const std::function<void()>& change);
	void   handle_touch(const Dual_display::Touch& touch);
	void   touch_window(Dual_display::Touch::Type type, float x, float y);
	void   update_picture(const Dual_display::Status& status);

	// Rectangle of a gump on the desk, in panel pixels.
	SDL_FRect get_desk_rect(Gump* gump) const;
	void      move_on_desk(Gump* gump, float x, float y) const;

public:
	~Dual_screen();
	Dual_screen(const Dual_screen&)            = delete;
	Dual_screen& operator=(const Dual_screen&) = delete;

	// To be called when the main window exists.
	static void create(std::unique_ptr<Dual_display> display);
	static void destroy();

	// Null if this device can't have a second screen.
	static Dual_screen* get() {
		return instance.get();
	}

	// Null if there is no second screen, or it is not used.
	static Dual_screen* get_connected() {
		return instance && instance->connected ? instance.get() : nullptr;
	}

	// Null if gumps can't be on the second screen now.
	static Dual_screen* get_desk() {
		return instance && instance->connected && instance->playing ? instance.get() : nullptr;
	}

	static void tick();

	// Settings. They are also stored in the configuration.
	bool is_enabled() const {
		return enabled;
	}

	bool is_swapped() const {
		return swapped;
	}

	void change_settings(bool on, bool swap);

	// Exchange the screens as soon as possible.
	void request_swap() {
		swap_wanted = true;
	}

	bool is_playing() const {
		return playing;
	}

	void set_playing(bool on);

	const Layout& get_layout() const {
		return layout;
	}

	// The desk
	bool is_on_desk(float display_y) const;    // Is it on that side of the screen's edge?
	bool is_on_desk(const Gump* gump) const;
	void place_gump(Gump* gump);                // Give a gump that was opened a place there.
	bool is_gump_at(float x, float y) const;    // At a point in panel pixels?

	void to_desk(float& x, float& y) const {    // Display coords. to panel pixels...
		x = (x - layout.left) / layout.unit;
		y = (y - layout.top) / layout.unit;
	}

	void to_display(float& x, float& y) const {    // ...and back.
		x = x * layout.unit + layout.left;
		y = y * layout.unit + layout.top;
	}

	// Text in the world has to stay off the desk, which only shows what is said
	// about things in the open gumps. Given where a text of w x h pixels would go,
	// returns false if it can't be seen at all.
	bool fit_text(const Game_object* item, int w, int h, SDL_FRect& at) const;

	// The pointer can go to the panel.
	bool can_point_at_panel() const {
		return connected && playing && !keyboard_shown;
	}

	// Press or let go what is at a point of the panel.
	void press_panel(float x, float y);
	void release_panel(float x, float y);
	void open_keyboard();

	// Do things as if the player had done them. Coords. are the display's.
	static void push_key(SDL_Keycode key, bool down, SDL_Keymod mod = SDL_KMOD_NONE);
	static void push_mouse_motion(float x, float y, Uint32 buttons, bool touch);
	static void push_mouse_button(float x, float y, Uint8 button, bool down, bool touch);
	// Click on the game but not on anything in particular, to go on.
	static void click_game();
};

#endif
