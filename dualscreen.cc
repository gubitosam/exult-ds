/*
 *  dualscreen.cc - Panel, windows and keyboard on a second (touch) screen.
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

#include "dualscreen.h"

#include "Configuration.h"
#include "Gump.h"
#include "Gump_manager.h"
#include "ItemMenu_gump.h"
#include "Newfile_gump.h"
#include "Notebook_gump.h"
#include "Text_gump.h"
#include "conversation.h"
#include "exult.h"
#include "gamewin.h"
#include "iwin8.h"
#include "mouse.h"
#include "touchui.h"
#include "ucmachine.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

extern bool     g_waiting_for_click;    // exult.cc: the game asks to click on something.
extern TouchUI* touchui;

namespace {
#ifdef __GNUC__
#	pragma GCC diagnostic push
#	pragma GCC diagnostic ignored "-Wold-style-cast"
#endif    // __GNUC__
	constexpr SDL_MouseID touch_mouse = SDL_TOUCH_MOUSEID;
#ifdef __GNUC__
#	pragma GCC diagnostic pop
#endif    // __GNUC__

	// The least that the panel needs. Its size follows from what the Nintendo
	// 3DS has below, 320 x 240, but nothing there really needs all of the width.
	constexpr int least_width  = 300;
	constexpr int least_height = 240;

	const char* const config_enabled = "config/video/dualscreen/enabled";
	const char* const config_swapped = "config/video/dualscreen/swapped";

#ifdef ANDROID
	constexpr bool default_enabled = true;
#else
	constexpr bool default_enabled = false;
#endif

	Image_window8* get_win() {
		return Game_window::get_instance()->get_win();
	}

	// Can the world be painted now? Not while the main menu, the intro or the
	// cheat screen have the window for themselves.
	bool shows_world() {
		Game_window*   gwin = Game_window::get_instance();
		Image_window8* win  = gwin->get_win();
		return gwin->get_main_actor() != nullptr && !win->in_scene_mode() && win->get_render_buffer() == win->get_main_buffer();
	}

	// Things to read stay on the game's screen, and so does what needs the
	// keyboard, which takes up all of the second one.
	bool belongs_on_desk(const Gump* gump) {
		return !gump->is_persistent() && dynamic_cast<const Text_gump*>(gump) == nullptr
			   && dynamic_cast<const Notebook_gump*>(gump) == nullptr && dynamic_cast<const Newfile_gump*>(gump) == nullptr;
	}
}    // namespace

std::unique_ptr<Dual_screen> Dual_screen::instance;

Dual_screen::Dual_screen(std::unique_ptr<Dual_display> disp) : display(std::move(disp)) {
	config->value(config_enabled, enabled, default_enabled);
	config->value(config_swapped, swapped, false);
	config->set(config_enabled, enabled ? "yes" : "no", false);
	config->set(config_swapped, swapped ? "yes" : "no", false);
	display->set_swapped(swapped);
	display->set_enabled(enabled);
}

Dual_screen::~Dual_screen() {
	SDL_DestroySurface(base);
	SDL_DestroySurface(picture);
}

void Dual_screen::create(std::unique_ptr<Dual_display> display) {
	instance.reset();
	if (display) {
		instance.reset(new Dual_screen(std::move(display)));
	}
}

void Dual_screen::destroy() {
	instance.reset();
}

/*
 *  Declared in gump_utils.h, for Delay().
 */
void Dual_screen_tick() {
	Dual_screen::tick();
}

void Dual_screen::tick() {
	if (!instance || instance->in_tick) {
		return;
	}
	instance->in_tick = true;
	instance->update_connection();
	instance->update_window_size();
	instance->in_tick = false;
}

void Dual_screen::change_settings(bool on, bool swap) {
	config->set(config_enabled, on ? "yes" : "no", false);
	config->set(config_swapped, swap ? "yes" : "no", false);
	config->write_back();
	if (enabled != on) {
		enabled = on;
		display->set_enabled(on);
	}
	if (swapped != swap) {
		request_swap();
	}
}

void Dual_screen::set_playing(bool on) {
	if (playing != on) {
		playing = on;
		panel.reset();
		redraw = true;
	}
}

/*
 *  See whether the second screen is there, and take care of everything on it.
 */
void Dual_screen::update_connection() {
	const Dual_display::Status status = display->get_status();
	const bool                 on     = enabled && status.connected && status.width > 0 && status.height > 0;
	// If this fails, it is tried again the next time.
	if (window_serial != status.window && get_win()->renew_surface()) {
		window_serial = status.window;
		// Menus outside of the game only paint what changes.
		get_win()->show();
	}
	if (on) {
		if (serial != status.serial) {
			serial = status.serial;
			redraw = true;
		}
		if (const Layout now = figure_layout(status); !connected || !(now == layout)) {
			rearrange([this, &now]() {
				layout = now;
				set_connected(true);
			});
		}
	} else if (connected) {
		rearrange([this]() {
			set_connected(false);
		});
	}
	if (swap_wanted && !Game_window::get_instance()->is_dragging() && touching == Touching::nothing) {
		swap_wanted = false;
		apply_swap();
	}
	if (!connected) {
		return;
	}
	Dual_display::Touch touch;
	while (display->next_touch(touch)) {
		handle_touch(touch);
	}
	gamepad.tick(*this);
	update_picture(status);
}

void Dual_screen::set_connected(bool on) {
	if (!make_surfaces()) {
		on = false;
	}
	if (connected == on) {
		return;
	}
	connected = on;
	redraw    = true;
	std::cout << "Second screen: ";
	if (on) {
		std::cout << "panel of " << layout.width << 'x' << layout.height << ", enlarged " << layout.scale << " times" << std::endl;
	} else {
		std::cout << "gone" << std::endl;
		// Whatever was being touched is let go.
		if (touching == Touching::window) {
			touch_window(Dual_display::Touch::cancel, down_x, down_y);
		}
		touching = Touching::nothing;
		keyboard.release();
		keyboard.close();
		panel.set_pressed(Dual_panel::no_item);
		gamepad.discard();
	}
	// We have our own keyboard, so the system's must not cover the game.
	if (on) {
		SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "0");
	} else {
		SDL_ResetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD);
	}
	if (SDL_Window* window = get_win()->get_screen_window(); touchui != nullptr && SDL_TextInputActive(window)) {
		SDL_StopTextInput(window);
		TouchUI::startTextInput(window);
	}
	// The panel does the job of the buttons on top of the game.
	if (touchui != nullptr && playing) {
		if (on) {
			touchui->hideGameControls();
			touchui->hideButtonControls();
		} else {
			touchui->showButtonControls();
			if (!Game_window::get_instance()->get_gump_man()->gump_mode()) {
				touchui->showGameControls();
			}
		}
	}
}

Dual_screen::Layout Dual_screen::figure_layout(const Dual_display::Status& status) const {
	Image_window8* win = get_win();
	Layout         l;
	l.scale  = std::max(1, std::min(status.width / least_width, status.height / least_height));
	l.width  = status.width / l.scale;
	l.height = status.height / l.scale;
	l.x      = (status.width - l.width * l.scale) / 2;
	l.y      = (status.height - l.height * l.scale) / 2;
	// Gumps are as large as in the game, as far as the pointer is concerned.
	l.unit = win->get_ui_scale_factor(Image_window::UiLayerGumps);
	l.left = (win->get_display_width() - l.width * l.unit) / 2;
	l.top  = swapped ? -l.height * l.unit : win->get_display_height();
	return l;
}

bool Dual_screen::make_surfaces() {
	if (base != nullptr && base->w == layout.width && base->h == layout.height) {
		return true;
	}
	SDL_DestroySurface(base);
	SDL_DestroySurface(picture);
	base    = SDL_CreateSurface(layout.width, layout.height, SDL_PIXELFORMAT_XRGB8888);
	picture = SDL_CreateSurface(layout.width, layout.height, SDL_PIXELFORMAT_XRGB8888);
	if (base == nullptr || picture == nullptr) {
		std::cerr << "Second screen: no memory for the panel: " << SDL_GetError() << std::endl;
		return false;
	}
	panel.set_size(layout.width, layout.height);
	keyboard.set_size(layout.width, layout.height);
	redraw = true;
	return true;
}

void Dual_screen::apply_swap() {
	swapped = !swapped;
	config->set(config_swapped, swapped ? "yes" : "no", true);
	display->set_swapped(swapped);
	// The rest is done when the sizes change.
	if (connected) {
		rearrange([this]() {
			layout = figure_layout(display->get_status());
			set_connected(true);
		});
	}
}

/*
 *  When the screens are swapped or the second one is gone, the main window has
 *  another size. The game would still work, but it would only be stretched, so
 *  set it up again. Menus outside of the game can live with that.
 */
void Dual_screen::update_window_size() {
	if (!playing || !shows_world()) {
		return;
	}
	Image_window8* win = get_win();
	int            w   = 0;
	int            h   = 0;
	if (win->is_fullscreen()) {
		SDL_GetWindowSizeInPixels(win->get_screen_window(), &w, &h);
	} else {
		SDL_GetWindowSize(win->get_screen_window(), &w, &h);
	}
	if (w <= 0 || h <= 0 || (w == win->get_display_width() && h == win->get_display_height())) {
		new_width = new_height = 0;
		return;
	}
	const Uint64 now = SDL_GetTicks();
	if (w != new_width || h != new_height) {
		new_width      = w;
		new_height     = h;
		new_size_since = now;
		return;
	}
	// Wait until it stays that way, and try each size only once.
	if (new_size_since == 0 || now - new_size_since < 150 || Game_window::get_instance()->is_dragging()) {
		return;
	}
	new_size_since = 0;
	std::cout << "Window size changed from " << win->get_display_width() << 'x' << win->get_display_height() << " to " << w << 'x'
			  << h << std::endl;
	rearrange([this, w, h]() {
		Resize_main_window(w, h);
		if (connected) {
			layout = figure_layout(display->get_status());
			set_connected(true);
		}
	});
}

/*
 *  Do something that changes where the desk is, or if there is one, and put
 *  the gumps where they belong then.
 */
void Dual_screen::rearrange(const std::function<void()>& change) {
	struct Place {
		Gump*     gump;
		bool      on_desk;
		SDL_FRect at;
	};

	Game_window*       gwin = Game_window::get_instance();
	std::vector<Place> places;
	if (playing) {
		for (Gump* gump : *gwin->get_gump_man()) {
			if (!gump->is_persistent()) {
				const bool on_desk = connected && is_on_desk(gump);
				places.push_back({
						gump, on_desk, on_desk ? get_desk_rect(gump) : SDL_FRect{0, 0, 0, 0}
                });
			}
		}
	}
	change();
	redraw = true;
	if (!playing) {
		return;
	}
	for (const Place& place : places) {
		if (!connected) {
			if (place.on_desk) {
				place.gump->set_pos();    // Centered.
			}
		} else if (place.on_desk) {
			const float right = layout.width - place.at.w;
			const float low   = layout.height - place.at.h;
			move_on_desk(place.gump, std::max(0.f, std::min(place.at.x, right)), std::max(0.f, std::min(place.at.y, low)));
		} else {
			place_gump(place.gump);
		}
		if (!is_on_desk(place.gump) && place.gump->isOffscreen()) {
			place.gump->set_pos();
		}
	}
	if (!shows_world()) {
		return;
	}
	gwin->set_all_dirty();
	gwin->paint();
	// The answers are either on the game's screen or on the other one.
	if (Conversation* conv = gwin->get_usecode()->get_conversation(); conv != nullptr && conv->get_num_faces_on_screen() > 0) {
		conv->repaint_conversation();
	}
	gwin->set_painted();
}

/*
 *  Touches.
 */

void Dual_screen::handle_touch(const Dual_display::Touch& touch) {
	const float x  = (touch.x - layout.x) / layout.scale;
	const float y  = (touch.y - layout.y) / layout.scale;
	const int   ix = static_cast<int>(std::floor(x));
	const int   iy = static_cast<int>(std::floor(y));
	if (touch.type == Dual_display::Touch::down) {
		if (!Mouse::use_touch_input) {    // Hides the pointer.
			Mouse::use_touch_input = true;
			Game_window::get_instance()->set_painted();
		}
		if (keyboard_shown) {
			touching = Touching::keyboard;
			keyboard.press(ix, iy);
		} else if (get_desk() != nullptr && is_gump_at(x, y)) {
			touching = Touching::window;    // Gumps take it as a mouse.
			touch_window(touch.type, x, y);
		} else {
			touching = Touching::panel;
			press_panel(x, y);
		}
		return;
	}
	if (touching == Touching::window) {
		touch_window(touch.type, x, y);
	}
	if (touch.type == Dual_display::Touch::motion) {
		return;
	}
	if (touching == Touching::keyboard) {
		keyboard.release();
	} else if (touching == Touching::panel) {
		if (touch.type == Dual_display::Touch::up) {
			release_panel(x, y);
		} else {
			panel.set_pressed(Dual_panel::no_item);
		}
	}
	touching = Touching::nothing;
}

void Dual_screen::touch_window(Dual_display::Touch::Type type, float x, float y) {
	const auto pointer = [this](float px, float py) {
		to_display(px, py);
		gamepad.set_pointer(px, py);
		return SDL_FPoint{px, py};
	};
	const Uint64 now = SDL_GetTicks();
	if (type == Dual_display::Touch::down) {
		// The second tap of a double click never hits the same pixel.
		if (moved || now - last_up > 450 || std::fabs(x - down_x) > 10 || std::fabs(y - down_y) > 10) {
			down_x = x;
			down_y = y;
		}
		off_x              = down_x - x;
		off_y              = down_y - y;
		moved              = false;
		const SDL_FPoint p = pointer(down_x, down_y);
		push_mouse_motion(p.x, p.y, 0, true);
		push_mouse_button(p.x, p.y, SDL_BUTTON_LEFT, true, true);
		return;
	}
	if (type == Dual_display::Touch::cancel) {    // Let go where it was last.
		const SDL_FPoint p = pointer(down_x, down_y);
		push_mouse_button(p.x, p.y, SDL_BUTTON_LEFT, false, true);
		moved = true;
		return;
	}
	x += off_x;
	y += off_y;
	if (moved || std::fabs(x - down_x) > 5 || std::fabs(y - down_y) > 5) {
		moved              = true;
		down_x             = x;
		down_y             = y;
		off_x              = 0;
		off_y              = 0;
		const SDL_FPoint p = pointer(x, y);
		push_mouse_motion(p.x, p.y, SDL_BUTTON_LMASK, true);
	}
	if (type == Dual_display::Touch::up) {
		const SDL_FPoint p = pointer(down_x, down_y);
		push_mouse_button(p.x, p.y, SDL_BUTTON_LEFT, false, true);
		last_up = now;
	}
}

void Dual_screen::press_panel(float x, float y) {
	panel.set_pressed(panel.item_at(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y))));
}

void Dual_screen::release_panel(float x, float y) {
	const int item = panel.get_pressed();
	panel.set_pressed(Dual_panel::no_item);
	if (item == Dual_panel::no_item || item != panel.item_at(static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)))) {
		return;
	}
	if (item == Dual_panel::strip_item) {
		open_keyboard();
	} else if (item == Dual_panel::continue_item) {
		click_game();
	} else if (const SDL_Keycode key = Dual_panel::get_key(item); key != SDLK_UNKNOWN) {
		push_key(key, true);
		push_key(key, false);
	}
}

void Dual_screen::open_keyboard() {
	keyboard.open();
}

/*
 *  Input for the game.
 */

namespace {
	SDL_FPoint to_window(float x, float y) {
		SDL_FPoint p = {x, y};
		SDL_RenderCoordinatesToWindow(SDL_GetRenderer(get_win()->get_screen_window()), x, y, &p.x, &p.y);
		return p;
	}
}    // namespace

void Dual_screen::push_key(SDL_Keycode key, bool down, SDL_Keymod mod) {
	SDL_Event ev;
	SDL_zero(ev);
	ev.type          = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
	ev.key.timestamp = SDL_GetTicksNS();
	ev.key.windowID  = SDL_GetWindowID(get_win()->get_screen_window());
	ev.key.key       = key;
	ev.key.scancode  = SDL_GetScancodeFromKey(key, nullptr);
	ev.key.mod       = mod;
	ev.key.down      = down;
	SDL_PushEvent(&ev);
}

void Dual_screen::push_mouse_motion(float x, float y, Uint32 buttons, bool touch) {
	const SDL_FPoint p = to_window(x, y);
	SDL_Event        ev;
	SDL_zero(ev);
	ev.type             = SDL_EVENT_MOUSE_MOTION;
	ev.motion.timestamp = SDL_GetTicksNS();
	ev.motion.windowID  = SDL_GetWindowID(get_win()->get_screen_window());
	ev.motion.which     = touch ? touch_mouse : 0;
	ev.motion.state     = buttons;
	ev.motion.x         = p.x;
	ev.motion.y         = p.y;
	SDL_PushEvent(&ev);
}

void Dual_screen::push_mouse_button(float x, float y, Uint8 button, bool down, bool touch) {
	const SDL_FPoint p = to_window(x, y);
	SDL_Event        ev;
	SDL_zero(ev);
	ev.type             = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
	ev.button.timestamp = SDL_GetTicksNS();
	ev.button.windowID  = SDL_GetWindowID(get_win()->get_screen_window());
	ev.button.which     = touch ? touch_mouse : 0;
	ev.button.button    = button;
	ev.button.down      = down;
	ev.button.clicks    = 1;
	ev.button.x         = p.x;
	ev.button.y         = p.y;
	SDL_PushEvent(&ev);
}

void Dual_screen::click_game() {
	if (g_waiting_for_click) {
		const float x = get_win()->get_display_width() / 2.f;
		push_mouse_button(x, 1, SDL_BUTTON_LEFT, true, true);
		push_mouse_button(x, 1, SDL_BUTTON_LEFT, false, true);
	}
}

/*
 *  Gumps on the desk.
 */

bool Dual_screen::is_on_desk(float display_y) const {
	return swapped ? display_y < 0 : display_y >= get_win()->get_display_height();
}

bool Dual_screen::is_on_desk(const Gump* gump) const {
	if (!connected || !playing) {
		return false;
	}
	const TileRect r = gump->get_rect();
	int            x;
	int            y;
	get_win()->game_to_screen(r.x + r.w / 2, r.y + r.h / 2, false, x, y);
	return is_on_desk(static_cast<float>(y));
}

/*
 *  Gump_manager shows gumps around the center of what they paint, one of their
 *  pixels being one of the panel.
 */
SDL_FRect Dual_screen::get_desk_rect(Gump* gump) const {
	const TileRect r  = gump->get_rect();
	const TileRect b  = gump->get_dirty();
	const int      cx = b.x + b.w / 2;
	const int      cy = b.y + b.h / 2;
	int            sx;
	int            sy;
	get_win()->game_to_screen(cx, cy, false, sx, sy);
	float x = static_cast<float>(sx);
	float y = static_cast<float>(sy);
	to_desk(x, y);
	return {x + r.x - cx, y + r.y - cy, static_cast<float>(r.w), static_cast<float>(r.h)};
}

void Dual_screen::move_on_desk(Gump* gump, float x, float y) const {
	// How much is a pixel of the game?
	constexpr int many = 1000;
	int           x0;
	int           y0;
	int           x1;
	int           y1;
	get_win()->game_to_screen(0, 0, false, x0, y0);
	get_win()->game_to_screen(many, many, false, x1, y1);
	const SDL_FRect r  = get_desk_rect(gump);
	const float     dx = (x - r.x) * layout.unit * many / (x1 - x0);
	const float     dy = (y - r.y) * layout.unit * many / (y1 - y0);
	gump->set_pos(gump->get_x() + static_cast<int>(std::lround(dx)), gump->get_y() + static_cast<int>(std::lround(dy)));
}

bool Dual_screen::is_gump_at(float x, float y) const {
	Gump_manager*    gumpman = Game_window::get_instance()->get_gump_man();
	const SDL_FPoint p       = {x, y};
	for (Gump* gump : *gumpman) {
		// A menu or a question gets everything but the way back.
		if (gump->is_modal() && is_on_desk(gump)) {
			const SDL_FRect r = get_desk_rect(gump);
			return y >= Dual_panel::bar_height || SDL_PointInRectFloat(&p, &r);
		}
	}
	float dx = x;
	float dy = y;
	to_display(dx, dy);
	int gx;
	int gy;
	get_win()->screen_to_game(static_cast<int>(dx), static_cast<int>(dy), false, gx, gy);
	const Gump* found = gumpman->find_gump(gx, gy, false);
	return found != nullptr && is_on_desk(found);
}

void Dual_screen::place_gump(Gump* gump) {
	Game_window* gwin = Game_window::get_instance();
	if (!connected || !playing) {
		// It may have been closed on a second screen that is gone now.
		if (!gump->is_persistent() && gump->isOffscreen()) {
			gump->set_pos();
		}
		return;
	}
	if (!belongs_on_desk(gump) || gwin->get_dragging_gump() == gump) {    // Put there by hand?
		return;
	}
	const SDL_FRect r     = get_desk_rect(gump);
	const float     top   = gump->is_modal() ? 0 : Dual_panel::bar_height;
	const float     right = layout.width - r.w;
	const float     low   = layout.height - r.h;
	if (right < 0 || low < top) {
		return;    // Too big.
	}
	float x = right / 2;
	float y = (top + low) / 2;
	if (dynamic_cast<Itemmenu_gump*>(gump) != nullptr) {
		// Pops up next to the thing that was touched.
		int sx;
		int sy;
		get_win()->game_to_screen(Mouse::mouse()->get_mousex(), Mouse::mouse()->get_mousey(), false, sx, sy);
		if (!is_on_desk(static_cast<float>(sy))) {
			return;
		}
		float px = static_cast<float>(sx);
		float py = static_cast<float>(sy);
		to_desk(px, py);
		x = std::clamp(px - r.w / 2, 0.f, right);
		y = std::clamp(py - r.h / 2, top, low);
	} else if (!gump->is_modal()) {
		if (is_on_desk(gump) && r.x >= 0 && r.x <= right && r.y >= top && r.y <= low) {
			return;    // Where it was the last time.
		}
		// Where it covers the least of the others.
		std::vector<SDL_FRect> others;
		for (Gump* other : *gwin->get_gump_man()) {
			if (other != gump && !other->is_persistent() && is_on_desk(other)) {
				others.push_back(get_desk_rect(other));
			}
		}
		constexpr float step = 8;
		float           best = -1;
		for (float ty = top; ty <= low; ty += step) {
			for (float tx = 0; tx <= right; tx += step) {
				const SDL_FRect at      = {tx, ty, r.w, r.h};
				float           covered = 0;
				for (const SDL_FRect& other : others) {
					SDL_FRect both;
					if (SDL_GetRectIntersectionFloat(&at, &other, &both)) {
						covered += both.w * both.h;
					}
				}
				if (best < 0 || covered < best) {
					best = covered;
					x    = tx;
					y    = ty;
				}
			}
		}
	}
	move_on_desk(gump, x, y);
}

bool Dual_screen::fit_text(const Game_object* item, int w, int h, SDL_FRect& at) const {
	const float center = at.y + at.h / 2;
	if (item != nullptr && is_on_desk(center) && Game_window::get_instance()->get_gump_man()->find_gump(item) != nullptr) {
		// As large as the gump, and within the panel.
		const SDL_FRect old = at;
		at.w                = w * layout.unit;
		at.h                = h * layout.unit;
		at.x                = old.x + (old.w - at.w) / 2;
		at.y                = old.y + (old.h - at.h) / 2;
		at.x                = std::max(layout.left, std::min(at.x, layout.left + layout.width * layout.unit - at.w));
		at.y                = std::max(layout.top, std::min(at.y, layout.top + layout.height * layout.unit - at.h));
		return true;
	}
	const float bottom = get_win()->get_display_height();
	if (swapped ? at.y + at.h <= 0 : at.y >= bottom) {
		return false;
	}
	if (swapped) {
		at.y = std::max(at.y, 0.f);
	} else {
		at.y = std::min(at.y, bottom - at.h);
	}
	return true;
}

/*
 *  Draw whatever has changed.
 */
void Dual_screen::update_picture(const Dual_display::Status& status) {
	if (keyboard_shown != keyboard.is_wanted(playing)) {
		keyboard_shown = !keyboard_shown;
		if (touching == Touching::keyboard || touching == Touching::panel) {
			touching = Touching::nothing;
		}
		keyboard.release();
		panel.set_pressed(Dual_panel::no_item);
		redraw = true;
	}
	const SDL_Rect all  = {0, 0, layout.width, layout.height};
	SDL_Rect       area = {0, 0, 0, 0};
	Image_window8* win  = get_win();
	const bool     desk = get_desk() != nullptr && !keyboard_shown;
	if (desk) {
		area = win->second_view_changes({layout.left, layout.top, layout.unit, layout.width, layout.height});
	}
	if (keyboard_shown ? keyboard.has_changed() : panel.has_changed(*this)) {
		redraw = true;
	}
	if (redraw) {
		if (keyboard_shown) {
			keyboard.draw(base);
		} else {
			panel.draw(base);
		}
		area = all;
	}
	if (SDL_RectEmpty(&area)) {
		return;
	}
	SDL_Rect to = area;
	SDL_BlitSurface(base, &area, picture, &to);
	if (desk) {
		uint32 pixels[256];
		panel.get_pixels(picture, pixels);
		win->second_view_draw(picture, area, pixels);
	}
	// If it could not be shown, show all of it later.
	redraw = !display->present(picture, area, layout.scale, layout.x, layout.y) || display->get_status().serial != status.serial;
}
