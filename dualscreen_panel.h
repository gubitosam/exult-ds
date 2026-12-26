/*
 *  dualscreen_panel.h - Party, status and shortcuts on the second screen.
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

#ifndef DUALSCREEN_PANEL_H
#define DUALSCREEN_PANEL_H

#include "dualscreen_display.h"

#include <array>
#include <string>
#include <vector>

class Actor;
class Dual_screen;
class Shape_frame;

class Dual_panel {
public:
	struct Color {
		Uint8 r, g, b;
	};

	// What can be touched; numbers from 'first_...' on stand for one of several.
	enum Item {
		no_item       = -1,
		first_button  = 0,
		first_member  = 100,
		strip_item    = 200,    // Day, gold and load.
		back_item     = 300,
		continue_item = 301,
		first_answer  = 400
	};

private:
	enum class Mode {
		empty,      // Not in the game.
		panel,      // Party, status and shortcuts.
		windows,    // Open windows take the place of the shortcuts.
		talk,       // Someone is talking, or there is something to read.
		pick,       // Something has to be chosen with the pointer.
		modal,      // A menu or a question.
		answers     // The Avatar can answer.
	};

	struct Member {
		int  npc, health, max_health, mana, max_mana;
		bool poisoned, asleep;

		bool operator==(const Member& o) const {
			return npc == o.npc && health == o.health && max_health == o.max_health && mana == o.mana && max_mana == o.max_mana
				   && poisoned == o.poisoned && asleep == o.asleep;
		}
	};

	struct State {
		std::vector<Member>      party;
		int                      day = 0, minutes = 0, gold = -1, load = 0, max_load = 0;
		bool                     usable = false, combat = false;
		Mode                     mode = Mode::empty;
		std::vector<std::string> answers;

		bool operator==(const State& o) const {
			return mode == o.mode && answers == o.answers && party == o.party && day == o.day && minutes == o.minutes
				   && gold == o.gold && load == o.load && max_load == o.max_load && usable == o.usable && combat == o.combat;
		}
	};

	struct Answer_grid {
		int cols, w, h;
	};

	int                    width = 0, height = 0;
	State                  shown;
	int                    pressed    = no_item;
	bool                   redraw     = true;
	Uint64                 last_check = 0;
	std::array<Color, 256> colors{};    // Daylight palette: the panel stays readable at night.
	bool                   have_colors = false;

	Mode        current_mode(const Dual_screen& screen, const std::vector<std::string>*& answers) const;
	State       current_state(const Dual_screen& screen) const;
	void        load_colors();
	int         columns() const;
	int         button_height() const;
	int         buttons_top() const;
	int         back_left() const;
	Answer_grid answer_grid() const;

	void draw_picture(
			SDL_Surface* s, class Image_buffer8& from, int w, int h, int x, int y, int scale, const Color* one_color) const;
	void draw_shape(SDL_Surface* s, Shape_frame* frame, int x, int y, int w, int h, bool enlarge) const;
	void draw_text(SDL_Surface* s, const std::string& text, int x, int y, int align, Color c, int scale = 1) const;
	void draw_member(SDL_Surface* s, const Member& m, Actor* act, int x, int y, int w, int h, bool down) const;
	void draw_status(SDL_Surface* s) const;
	void draw_buttons(SDL_Surface* s) const;
	void draw_window_bar(SDL_Surface* s) const;
	void draw_answers(SDL_Surface* s) const;

public:
	constexpr static int bar_height = 28;    // Above the windows: party and the way back.

	void set_size(int w, int h) {
		width  = w;
		height = h;
		redraw = true;
	}

	// The colors have to be loaded again: this may be another game.
	void reset() {
		have_colors = false;
		redraw      = true;
		shown       = State();
	}

	// True if what it shows changed since it was last drawn.
	bool has_changed(const Dual_screen& screen);
	void draw(SDL_Surface* s);
	// The palette's pixel values in a surface's format.
	void get_pixels(SDL_Surface* s, uint32_t (&pixels)[256]);

	int  item_at(int x, int y) const;
	void set_pressed(int item);

	int get_pressed() const {
		return pressed;
	}

	// The key that does the job of an item, or SDLK_UNKNOWN.
	static SDL_Keycode get_key(int item);
};

#endif
