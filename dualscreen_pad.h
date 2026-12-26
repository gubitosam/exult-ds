/*
 *  dualscreen_pad.h - Game controller on devices with two screens.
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

#ifndef DUALSCREEN_PAD_H
#define DUALSCREEN_PAD_H

#include "dualscreen_display.h"

#include <atomic>
#include <deque>
#include <mutex>

class Dual_screen;

/*
 *  Turns the controller into the mouse and the keyboard shortcuts which Exult
 *  already understands, so that everything can be done with it. (The left stick
 *  walks; exult.cc takes care of that on every platform.)
 *
 *    Right stick  mouse pointer, on both screens
 *    D-pad        run; arrow keys in menus
 *    A  act on what is under the pointer        L1  left mouse button
 *    B  back, or combat on/off                  R1  right mouse button
 *    X  inventory                               L2  eat
 *    Y  stats                                   R2  use keys
 *    Start  close, or game menu                 Select  swap the screens
 */
class Dual_gamepad {
	std::mutex            mutex;    // Events may come from any thread.
	std::deque<SDL_Event> events;
	std::atomic<bool>     listening{false};

	unsigned dpad     = 0;        // Held directions.
	unsigned dpad_tap = 0;        // Pressed since the last time, even if already let go.
	bool     walking  = false;    // Because of the D-pad.
	float    stick_x = 0, stick_y = 0;
	float    x = -1, y = -1;    // The pointer, in display coords. Not used yet: in the middle.
	Uint64   last_move  = 0;
	Uint32   buttons    = 0;        // Mouse buttons held.
	bool     on_panel   = false;    // The left one was pressed there.
	bool     trigger[2] = {false, false};
	bool     by_keys    = false;    // The D-pad chooses in a menu, not the pointer.

	static bool SDLCALL watch(void* userdata, SDL_Event* event);

	void handle_event(Dual_screen& screen, const SDL_Event& event);
	void handle_button(Dual_screen& screen, SDL_GamepadButton button, bool down);
	void press_mouse(Dual_screen& screen, Uint8 button, bool down);
	int  clicks_to_act(const Dual_screen& screen) const;
	void move_pointer(const Dual_screen& screen);
	void walk();

public:
	Dual_gamepad();
	~Dual_gamepad();
	Dual_gamepad(const Dual_gamepad&)            = delete;
	Dual_gamepad& operator=(const Dual_gamepad&) = delete;

	void tick(Dual_screen& screen);
	void discard();    // Forget what happened while it was not used.

	// The pointer was moved by other means.
	void set_pointer(float px, float py) {
		x = px;
		y = py;
	}
};

#endif
