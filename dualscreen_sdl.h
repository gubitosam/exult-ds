/*
 *  dualscreen_sdl.h - A window that stands in for a device's second screen.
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

#ifndef DUALSCREEN_SDL_H
#define DUALSCREEN_SDL_H

#include "dualscreen_display.h"

#include <deque>
#include <memory>

class TouchUI;

/*
 *  For developing and testing on a computer: the second screen is another
 *  window, the mouse is the finger and closing the window is like losing the
 *  screen. To use it, set config/video/dualscreen/enabled to "yes" in the
 *  configuration file, and maybe .../window/width and .../window/height.
 */
class Dual_display_sdl : public Dual_display {
	SDL_Window*       window = nullptr;
	int               width, height;    // As configured.
	int               main_width = 0, main_height = 0;
	bool              swapped = false;
	bool              pressed = false;
	Status            status;
	std::deque<Touch> touches;

	Dual_display_sdl(int w, int h);

	static bool SDLCALL filter(void* userdata, SDL_Event* event);
	bool                handle_event(const SDL_Event& event);
	void                set_sizes();

public:
	~Dual_display_sdl() override;

	// Null if it is not turned on.
	static std::unique_ptr<Dual_display> create();
	// The game behaves differently when it is played by touch. Null if there is
	// no second screen.
	static TouchUI* create_touchui();

	void   set_enabled(bool on) override;
	Status get_status() override;
	bool   next_touch(Touch& touch) override;
	bool   present(SDL_Surface* picture, const SDL_Rect& area, int scale, int left, int top) override;
	void   set_swapped(bool on) override;
};

#endif
