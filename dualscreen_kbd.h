/*
 *  dualscreen_kbd.h - Keyboard on the second screen.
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

#ifndef DUALSCREEN_KBD_H
#define DUALSCREEN_KBD_H

#include "dualscreen_display.h"

#include <string>
#include <vector>

class Dual_keyboard {
	struct Key {
		SDL_Rect    at;
		std::string label;
		SDL_Keycode key;
		char        text;    // Character typed (0 = none).
	};

	std::vector<Key> keys;
	int              width = 0, height = 0;
	int              back_top = 0;    // Below this: back to the panel.
	int              pressed  = -1;
	bool             shifted  = false;
	bool             opened   = false;    // By hand, from the panel.
	bool             redraw   = true;

	void add_row(const char* chars, int y, int h);
	int  key_at(int x, int y) const;
	void send(const Key& key, bool down);

public:
	void set_size(int w, int h);

	// It is there while something can be typed, or after it was opened by hand.
	bool is_wanted(bool playing) const;

	void open() {
		opened = true;
		redraw = true;
	}

	void close();

	bool has_changed() const {
		return redraw;
	}

	void draw(SDL_Surface* s);
	void press(int x, int y);
	void release();

	static bool is_typing();    // Is the game waiting for text?
};

#endif
