/*
 *  dualscreen_sdl.cc - A window that stands in for a device's second screen.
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

#include "dualscreen_sdl.h"

#include "Configuration.h"
#include "exult.h"
#include "gamewin.h"
#include "touchui.h"

#include <iostream>

namespace {
	bool is_turned_on() {
		bool on;
		config->value("config/video/dualscreen/enabled", on, false);
		return on;
	}

	SDL_Window* main_window() {
		return Game_window::get_instance()->get_win()->get_screen_window();
	}

	// There are no controls on top of the game here.
	class TouchUI_window : public TouchUI {
	public:
		void showGameControls() override {}

		void hideGameControls() override {}

		void showButtonControls() override {}

		void hideButtonControls() override {}

		void showPauseControls() override {}

		void hidePauseControls() override {}

		void onDpadLocationChanged() override {}
	};
}    // namespace

std::unique_ptr<Dual_display> Dual_display_sdl::create() {
	if (!is_turned_on()) {
		return nullptr;
	}
	int w;
	int h;
	config->value("config/video/dualscreen/window/width", w, 1240);
	config->value("config/video/dualscreen/window/height", h, 1080);
	return std::unique_ptr<Dual_display>(new Dual_display_sdl(w, h));
}

TouchUI* Dual_display_sdl::create_touchui() {
	return is_turned_on() ? new TouchUI_window : nullptr;
}

Dual_display_sdl::Dual_display_sdl(int w, int h) : width(w), height(h) {
	SDL_SetEventFilter(filter, this);
}

Dual_display_sdl::~Dual_display_sdl() {
	SDL_SetEventFilter(nullptr, nullptr);
	set_enabled(false);
}

void Dual_display_sdl::set_enabled(bool on) {
	if (on == (window != nullptr)) {
		return;
	}
	if (on) {
		window = SDL_CreateWindow("Exult: second screen", width, height, 0);
		if (window == nullptr) {
			std::cerr << "Couldn't create the window for the second screen: " << SDL_GetError() << std::endl;
			return;
		}
		SDL_RaiseWindow(main_window());
		status.connected = true;
	} else {
		SDL_DestroyWindow(window);
		window           = nullptr;
		status.connected = false;
	}
	pressed = false;
	touches.clear();
	status.serial++;
	set_sizes();
}

void Dual_display_sdl::set_swapped(bool on) {
	if (swapped != on) {
		swapped = on;
		set_sizes();
	}
}

// Each window gets the size of the screen it is on.
void Dual_display_sdl::set_sizes() {
	SDL_Window* game = main_window();
	if (main_width == 0) {
		SDL_GetWindowSize(game, &main_width, &main_height);
	}
	const bool exchange = swapped && window != nullptr;
	if (!(SDL_GetWindowFlags(game) & SDL_WINDOW_FULLSCREEN)) {
		SDL_SetWindowSize(game, exchange ? width : main_width, exchange ? height : main_height);
	}
	if (window != nullptr) {
		SDL_SetWindowSize(window, exchange ? main_width : width, exchange ? main_height : height);
	}
}

Dual_display::Status Dual_display_sdl::get_status() {
	if (window != nullptr && !status.connected) {
		SDL_HideWindow(window);    // It was closed.
	} else if (window != nullptr) {
		int w;
		int h;
		SDL_GetWindowSizeInPixels(window, &w, &h);
		if (w != status.width || h != status.height) {
			status.width  = w;
			status.height = h;
			status.serial++;
		}
	}
	return status;
}

bool Dual_display_sdl::next_touch(Touch& touch) {
	if (touches.empty()) {
		return false;
	}
	touch = touches.front();
	touches.pop_front();
	return true;
}

bool Dual_display_sdl::present(SDL_Surface* picture, const SDL_Rect& area, int scale, int left, int top) {
	SDL_Surface* surface = window != nullptr ? SDL_GetWindowSurface(window) : nullptr;
	if (surface == nullptr) {
		return false;
	}
	const SDL_Rect to = {left + area.x * scale, top + area.y * scale, area.w * scale, area.h * scale};
	return SDL_BlitSurfaceScaled(picture, &area, surface, &to, SDL_SCALEMODE_NEAREST)
		   && SDL_UpdateWindowSurfaceRects(window, &to, 1);
}

/*
 *  What happens in our window must not get to the game.
 */
bool SDLCALL Dual_display_sdl::filter(void* userdata, SDL_Event* event) {
	return static_cast<Dual_display_sdl*>(userdata)->handle_event(*event);
}

bool Dual_display_sdl::handle_event(const SDL_Event& event) {
	if (window == nullptr) {
		return true;
	}
	if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
		return false;    // The game would pause when our window is used.
	}
	const SDL_WindowID id = SDL_GetWindowID(window);
	switch (event.type) {
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
		if (event.button.windowID != id) {
			return true;
		}
		if (event.button.button == SDL_BUTTON_LEFT && pressed != event.button.down) {
			pressed = event.button.down;
			touches.push_back({pressed ? Touch::down : Touch::up, event.button.x, event.button.y});
		}
		return false;
	case SDL_EVENT_MOUSE_MOTION:
		if (event.motion.windowID != id) {
			return true;
		}
		if (pressed) {
			touches.push_back({Touch::motion, event.motion.x, event.motion.y});
		}
		return false;
	case SDL_EVENT_MOUSE_WHEEL:
		return event.wheel.windowID != id;
	default:
		break;
	}
	if (event.type >= SDL_EVENT_WINDOW_FIRST && event.type <= SDL_EVENT_WINDOW_LAST && event.window.windowID == id) {
		if (event.type == SDL_EVENT_WINDOW_EXPOSED) {
			status.serial++;
		} else if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
			status.connected = false;
		}
		return false;
	}
	return true;
}
