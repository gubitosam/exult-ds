/*
 *  dualscreen_pad.cc - Game controller on devices with two screens.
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

#ifdef HAVE_CONFIG_H
#	include <config.h>
#endif

#include "dualscreen_pad.h"

#include "Gump.h"
#include "Gump_button.h"
#include "Gump_manager.h"
#include "actors.h"
#include "cheat.h"
#include "dualscreen.h"
#include "gamewin.h"
#include "mouse.h"
#include "ucmachine.h"

#include <algorithm>
#include <cmath>

extern bool g_waiting_for_click;    // exult.cc: the game asks to click on something.

namespace {
	enum Directions : unsigned {
		up    = 1,
		down  = 2,
		left  = 4,
		right = 8
	};

	unsigned get_direction(SDL_GamepadButton button) {
		switch (button) {
		case SDL_GAMEPAD_BUTTON_DPAD_UP:
			return Directions::up;
		case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
			return Directions::down;
		case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
			return Directions::left;
		case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
			return Directions::right;
		default:
			return 0;
		}
	}

	// In the world the D-pad walks; in menus and text boxes it is the arrow keys.
	bool dpad_walks(const Dual_screen& screen) {
		Game_window* gwin = Game_window::get_instance();
		return screen.is_playing() && !g_waiting_for_click && !gwin->get_gump_man()->modal_gump_mode()
			   && !gwin->get_gump_man()->gump_mode() && !gwin->get_usecode()->in_usecode();
	}

	// The key that a button stands for.
	SDL_Keycode get_key(const Dual_screen& screen, SDL_GamepadButton button) {
		switch (button) {
		case SDL_GAMEPAD_BUTTON_DPAD_UP:
			return SDLK_UP;
		case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
			return SDLK_DOWN;
		case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
			return SDLK_LEFT;
		case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
			return SDLK_RIGHT;
		case SDL_GAMEPAD_BUTTON_EAST:    // B: back, or combat if there's nothing to go back from.
			return dpad_walks(screen) ? SDLK_C : SDLK_ESCAPE;
		case SDL_GAMEPAD_BUTTON_WEST:    // X
			return SDLK_I;
		case SDL_GAMEPAD_BUTTON_NORTH:    // Y
			return SDLK_Z;
		case SDL_GAMEPAD_BUTTON_START:
			return SDLK_ESCAPE;
		default:
			return SDLK_UNKNOWN;
		}
	}
}    // namespace

Dual_gamepad::Dual_gamepad() {
	SDL_AddEventWatch(watch, this);
}

Dual_gamepad::~Dual_gamepad() {
	SDL_RemoveEventWatch(watch, this);
}

/*
 *  The loops that wait for input all look at different events, so take them
 *  before they get there. On Android this is called from the UI thread.
 */
bool SDLCALL Dual_gamepad::watch(void* userdata, SDL_Event* event) {
	auto* pad = static_cast<Dual_gamepad*>(userdata);
	if (pad->listening
		&& (event->type == SDL_EVENT_GAMEPAD_AXIS_MOTION || event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN
			|| event->type == SDL_EVENT_GAMEPAD_BUTTON_UP)) {
		const std::lock_guard<std::mutex> lock(pad->mutex);
		pad->events.push_back(*event);
	}
	return true;
}

void Dual_gamepad::discard() {
	listening = false;
	const std::lock_guard<std::mutex> lock(mutex);
	events.clear();
	dpad = dpad_tap = 0;
	stick_x = stick_y = 0;
	buttons           = 0;
	on_panel          = false;
	trigger[0] = trigger[1] = false;
	if (walking) {
		walking = false;
		Game_window::get_instance()->stop_actor();
	}
}

void Dual_gamepad::tick(Dual_screen& screen) {
	listening = true;
	std::deque<SDL_Event> todo;
	{
		const std::lock_guard<std::mutex> lock(mutex);
		todo.swap(events);
	}
	if (x < 0) {
		Image_window8* win = Game_window::get_instance()->get_win();
		x                  = win->get_display_width() / 2.f;
		y                  = win->get_display_height() / 2.f;
	}
	for (const SDL_Event& event : todo) {
		handle_event(screen, event);
	}
	move_pointer(screen);
	if (dpad_walks(screen)) {
		walk();
	} else {
		walking  = false;
		dpad_tap = 0;
	}
}

void Dual_gamepad::handle_event(Dual_screen& screen, const SDL_Event& event) {
	if (event.type != SDL_EVENT_GAMEPAD_AXIS_MOTION) {
		handle_button(screen, static_cast<SDL_GamepadButton>(event.gbutton.button), event.gbutton.down);
		return;
	}
	const float value = event.gaxis.value / static_cast<float>(SDL_JOYSTICK_AXIS_MAX);
	switch (event.gaxis.axis) {
	case SDL_GAMEPAD_AXIS_RIGHTX:
		stick_x = value;
		break;
	case SDL_GAMEPAD_AXIS_RIGHTY:
		stick_y = value;
		break;
	case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
	case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER: {
		const int  which = event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER ? 0 : 1;
		const bool held  = value > (trigger[which] ? 0.4f : 0.6f);
		if (held != trigger[which]) {
			trigger[which] = held;
			if (screen.is_playing()) {
				Dual_screen::push_key(which == 0 ? SDLK_F : SDLK_K, held);
			}
		}
		break;
	}
	default:    // The left stick is taken care of in exult.cc.
		break;
	}
}

void Dual_gamepad::handle_button(Dual_screen& screen, SDL_GamepadButton button, bool pressed) {
	switch (button) {
	case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
		press_mouse(screen, SDL_BUTTON_LEFT, pressed);
		return;
	case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
		press_mouse(screen, SDL_BUTTON_RIGHT, pressed);
		return;
	case SDL_GAMEPAD_BUTTON_SOUTH:    // A: act on what is under the pointer.
		if (by_keys && !screen.is_playing()) {
			Dual_screen::push_key(SDLK_RETURN, pressed);
		} else if (pressed) {
			for (int clicks = clicks_to_act(screen); clicks > 0; --clicks) {
				press_mouse(screen, SDL_BUTTON_LEFT, true);
				press_mouse(screen, SDL_BUTTON_LEFT, false);
			}
		}
		return;
	case SDL_GAMEPAD_BUTTON_BACK:
		if (pressed) {
			screen.request_swap();
		}
		return;
	default:
		break;
	}
	if (const unsigned direction = get_direction(button)) {
		by_keys = true;
		if (!pressed) {
			dpad &= ~direction;
		} else if (dpad_walks(screen)) {
			dpad |= direction;
			dpad_tap |= direction;
			return;
		}
	}
	if (const SDL_Keycode key = get_key(screen, button); key != SDLK_UNKNOWN) {
		Dual_screen::push_key(key, pressed);
	}
}

/*
 *  Always run, as fast as the game allows.
 */
void Dual_gamepad::walk() {
	Game_window*   gwin       = Game_window::get_instance();
	const unsigned directions = dpad | dpad_tap;
	const int      dx         = ((directions & Directions::right) ? 1 : 0) - ((directions & Directions::left) ? 1 : 0);
	const int      dy         = ((directions & Directions::down) ? 1 : 0) - ((directions & Directions::up) ? 1 : 0);
	dpad_tap                  = 0;
	if ((dx == 0 && dy == 0) || gwin->main_actor_dont_move() || !gwin->main_actor_can_act_charmed()) {
		if (walking) {
			walking = false;
			gwin->stop_actor();
		}
		return;
	}
	walking = true;
	// Same limits as with the mouse: no running in a fight or next to an enemy.
	const bool careful = gwin->in_combat() || (gwin->is_hostile_nearby() && !cheat.in_god_mode());
	const int  factor  = careful ? Mouse::medium_combat_speed_factor : Mouse::fast_speed_factor;
	gwin->start_actor(gwin->get_width() / 2 + dx * 50, gwin->get_height() / 2 + dy * 50, 200 * gwin->get_std_delay() / factor);
}

/*
 *  Move by the clock, however long the last frame took.
 */
void Dual_gamepad::move_pointer(const Dual_screen& screen) {
	constexpr float dead  = 0.18f;
	const float     size  = std::min(std::sqrt(stick_x * stick_x + stick_y * stick_y), 1.f);
	const Uint64    now   = SDL_GetTicksNS();
	const float     ticks = std::min((now - last_move) / 16.0e6f, 6.f);
	if (size < dead) {
		last_move = now;
		return;
	}
	if (ticks < 0.5f) {
		return;
	}
	last_move                 = now;
	by_keys                   = false;
	Image_window8* win        = Game_window::get_instance()->get_win();
	const float    win_width  = win->get_display_width();
	const float    win_height = win->get_display_height();
	// Start past the dead zone, with a gentle curve for fine control. The speed
	// is for a screen that is 240 high.
	const float push     = (size - dead) / (1.f - dead);
	const float distance = ticks * (push * push * 4.5f + 0.7f) * win_height / 240.f;
	float       nx       = std::clamp(x + distance * stick_x / size, 0.f, win_width - 1);
	float       ny       = y + distance * stick_y / size;
	float       top      = 0;
	float       bottom   = win_height;
	if (screen.can_point_at_panel()) {
		// The other screen may be narrower.
		const Dual_screen::Layout& desk   = screen.get_layout();
		const float                first  = std::max(0.f, desk.left);
		const float                last   = std::min(win_width, desk.left + desk.width * desk.unit) - 1;
		const float                height = desk.height * desk.unit;
		if (screen.is_on_desk(y)) {
			nx = std::clamp(nx, first, last);
		} else if (screen.is_on_desk(ny) && (nx < first || nx > last)) {
			// Slide along the edge, to where the other screen is.
			const float slide = distance * std::fabs(stick_y) / size;
			nx                = nx < first ? std::min(nx + slide, first) : std::max(nx - slide, last);
			ny                = std::clamp(ny, 0.f, win_height - 1);
		}
		top    = std::min(top, desk.top);
		bottom = std::max(bottom, desk.top + height);
	}
	x = nx;
	y = std::clamp(ny, top, bottom - 1);
	Dual_screen::push_mouse_motion(x, y, buttons, false);
}

void Dual_gamepad::press_mouse(Dual_screen& screen, Uint8 button, bool pressed) {
	// On the panel, only open windows get clicks as such; the rest of it works
	// as if it was touched there.
	float px = x;
	float py = y;
	screen.to_desk(px, py);
	if (pressed && button == SDL_BUTTON_LEFT) {
		on_panel = screen.can_point_at_panel() && screen.is_on_desk(y) && !screen.is_gump_at(px, py);
	}
	if (on_panel) {
		if (button == SDL_BUTTON_LEFT) {
			if (pressed) {
				screen.press_panel(px, py);
			} else {
				screen.release_panel(px, py);
				on_panel = false;
			}
		}
		return;
	}
	const Uint32 mask = SDL_BUTTON_MASK(button);
	buttons           = pressed ? (buttons | mask) : (buttons & ~mask);
	Dual_screen::push_mouse_button(x, y, button, pressed, false);
}

/*
 *  In the world and on items in a container, a double click does things (use,
 *  talk, open), but buttons, menus, modal windows, answers and books expect a
 *  single one: a second click would press the button again, or fall through to
 *  whatever is underneath once the window closes.
 */
int Dual_gamepad::clicks_to_act(const Dual_screen& screen) const {
	Game_window*  gwin    = Game_window::get_instance();
	Gump_manager* gumpman = gwin->get_gump_man();
	if (!screen.is_playing() || g_waiting_for_click || gumpman->modal_gump_mode()) {
		return 1;
	}
	if (screen.is_on_desk(y)) {
		float px = x;
		float py = y;
		screen.to_desk(px, py);
		if (!screen.is_gump_at(px, py)) {
			return 1;    // A button of the panel.
		}
	}
	int gx;
	int gy;
	gwin->get_win()->screen_to_game(static_cast<int>(x), static_cast<int>(y), gwin->get_fastmouse(), gx, gy);
	Gump* gump = gumpman->find_gump(gx, gy, false);
	if (gump == nullptr) {
		return 2;
	}
	int lx;
	int ly;
	gumpman->map_game_to_gump(gump, gx, gy, lx, ly);
	if (gump->find_object(lx, ly) != nullptr) {
		return 2;
	}
	const Gump_button* button = gump->on_button(lx, ly);
	return button != nullptr && button->wants_double_click() ? 2 : 1;    // Spells are cast that way.
}
