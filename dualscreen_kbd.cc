/*
 *  dualscreen_kbd.cc - Keyboard on the second screen.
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

#include "dualscreen_kbd.h"

#include "dualscreen.h"
#include "gamewin.h"

#include <array>
#include <cctype>

namespace {
	// A small 5x7 font. Rows from top to bottom, '#' = pixel on.
	struct Glyph {
		char        ch;
		const char* rows[7];
	};

	const Glyph glyphs[] = {
			{ 'A', {".###.", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
			{ 'B', {"####.", "#...#", "#...#", "####.", "#...#", "#...#", "####."}},
			{ 'C', {".###.", "#...#", "#....", "#....", "#....", "#...#", ".###."}},
			{ 'D', {"####.", "#...#", "#...#", "#...#", "#...#", "#...#", "####."}},
			{ 'E', {"#####", "#....", "#....", "####.", "#....", "#....", "#####"}},
			{ 'F', {"#####", "#....", "#....", "####.", "#....", "#....", "#...."}},
			{ 'G', {".###.", "#...#", "#....", "#.###", "#...#", "#...#", ".####"}},
			{ 'H', {"#...#", "#...#", "#...#", "#####", "#...#", "#...#", "#...#"}},
			{ 'I', {".###.", "..#..", "..#..", "..#..", "..#..", "..#..", ".###."}},
			{ 'J', {"..###", "...#.", "...#.", "...#.", "...#.", "#..#.", ".##.."}},
			{ 'K', {"#...#", "#..#.", "#.#..", "##...", "#.#..", "#..#.", "#...#"}},
			{ 'L', {"#....", "#....", "#....", "#....", "#....", "#....", "#####"}},
			{ 'M', {"#...#", "##.##", "#.#.#", "#.#.#", "#...#", "#...#", "#...#"}},
			{ 'N', {"#...#", "##..#", "#.#.#", "#..##", "#...#", "#...#", "#...#"}},
			{ 'O', {".###.", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
			{ 'P', {"####.", "#...#", "#...#", "####.", "#....", "#....", "#...."}},
			{ 'Q', {".###.", "#...#", "#...#", "#...#", "#.#.#", "#..#.", ".##.#"}},
			{ 'R', {"####.", "#...#", "#...#", "####.", "#.#..", "#..#.", "#...#"}},
			{ 'S', {".####", "#....", "#....", ".###.", "....#", "....#", "####."}},
			{ 'T', {"#####", "..#..", "..#..", "..#..", "..#..", "..#..", "..#.."}},
			{ 'U', {"#...#", "#...#", "#...#", "#...#", "#...#", "#...#", ".###."}},
			{ 'V', {"#...#", "#...#", "#...#", "#...#", "#...#", ".#.#.", "..#.."}},
			{ 'W', {"#...#", "#...#", "#...#", "#.#.#", "#.#.#", "##.##", "#...#"}},
			{ 'X', {"#...#", "#...#", ".#.#.", "..#..", ".#.#.", "#...#", "#...#"}},
			{ 'Y', {"#...#", "#...#", ".#.#.", "..#..", "..#..", "..#..", "..#.."}},
			{ 'Z', {"#####", "....#", "...#.", "..#..", ".#...", "#....", "#####"}},
			{ '0', {".###.", "#...#", "#..##", "#.#.#", "##..#", "#...#", ".###."}},
			{ '1', {"..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."}},
			{ '2', {".###.", "#...#", "....#", "...#.", "..#..", ".#...", "#####"}},
			{ '3', {"#####", "...#.", "..#..", "...#.", "....#", "#...#", ".###."}},
			{ '4', {"...#.", "..##.", ".#.#.", "#..#.", "#####", "...#.", "...#."}},
			{ '5', {"#####", "#....", "####.", "....#", "....#", "#...#", ".###."}},
			{ '6', {"..##.", ".#...", "#....", "####.", "#...#", "#...#", ".###."}},
			{ '7', {"#####", "....#", "...#.", "..#..", ".#...", ".#...", ".#..."}},
			{ '8', {".###.", "#...#", "#...#", ".###.", "#...#", "#...#", ".###."}},
			{ '9', {".###.", "#...#", "#...#", ".####", "....#", "...#.", ".##.."}},
			{ '.', {".....", ".....", ".....", ".....", ".....", ".##..", ".##.."}},
			{ ',', {".....", ".....", ".....", ".....", ".##..", "..#..", ".#..."}},
			{ '-', {".....", ".....", ".....", "#####", ".....", ".....", "....."}},
			{'\'', {".##..", "..#..", ".#...", ".....", ".....", ".....", "....."}},
			{ '?', {".###.", "#...#", "....#", "...#.", "..#..", ".....", "..#.."}},
			{ '!', {"..#..", "..#..", "..#..", "..#..", "..#..", ".....", "..#.."}},
			{ '<', {"...#.", "..#..", ".#...", "#....", ".#...", "..#..", "...#."}},
			{ '^', {"..#..", ".#.#.", "#...#", ".....", ".....", ".....", "....."}},
			{ '_', {".....", ".....", ".....", ".....", ".....", ".....", "#####"}},
	};

	const Glyph* find_glyph(char c) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
		for (const Glyph& g : glyphs) {
			if (g.ch == c) {
				return &g;
			}
		}
		return nullptr;
	}

	struct Color {
		Uint8 r, g, b;
	};

	constexpr Color back{24, 22, 34};
	constexpr Color border{110, 108, 128};
	constexpr Color face{72, 70, 88};
	constexpr Color face_down{120, 150, 230};
	constexpr Color ink{235, 235, 245};
	constexpr Color ink_back{150, 148, 168};

	constexpr int gap       = 4;
	constexpr int back_area = 28;    // Height of what leads back to the panel.
	constexpr int n_rows    = 5;     // Without the function keys.

	SDL_Window* game_window() {
		return Game_window::get_instance()->get_win()->get_screen_window();
	}

	void fill(SDL_Surface* s, const SDL_Rect& r, Color c) {
		SDL_FillSurfaceRect(s, &r, SDL_MapSurfaceRGB(s, c.r, c.g, c.b));
	}

	// In the middle of a rectangle; 'scale' is the size of the font's pixels.
	void draw_label(SDL_Surface* s, const SDL_Rect& in, const std::string& text, int scale, Color c) {
		const int w = static_cast<int>(text.size()) * 6 * scale - scale;
		int       x = in.x + (in.w - w) / 2;
		const int y = in.y + (in.h - 7 * scale) / 2;
		for (const char ch : text) {
			if (const Glyph* glyph = find_glyph(ch)) {
				for (int row = 0; row < 7; row++) {
					for (int col = 0; col < 5; col++) {
						if (glyph->rows[row][col] == '#') {
							fill(s, {x + col * scale, y + row * scale, scale, scale}, c);
						}
					}
				}
			}
			x += 6 * scale;
		}
	}
}    // namespace

bool Dual_keyboard::is_typing() {
	return SDL_TextInputActive(game_window());
}

bool Dual_keyboard::is_wanted(bool playing) const {
	return is_typing() || (opened && playing);
}

void Dual_keyboard::close() {
	opened = false;
	redraw = true;
}

void Dual_keyboard::add_row(const char* chars, int y, int h) {
	constexpr int per_row = 10;
	for (int i = 0; chars[i] != 0; i++) {
		const char  c    = chars[i];
		const int   left = gap + i * (width - gap) / per_row;
		const int   next = gap + (i + 1) * (width - gap) / per_row;
		SDL_Keycode key  = static_cast<SDL_Keycode>(std::tolower(static_cast<unsigned char>(c)));
		if (c == '?') {
			key = SDLK_SLASH;
		}
		keys.push_back({
				{left, y, next - left - gap, h},
                std::string(1, c), key, c
        });
	}
}

void Dual_keyboard::set_size(int w, int h) {
	width    = w;
	height   = h;
	pressed  = -1;
	redraw   = true;
	back_top = h - back_area;
	keys.clear();
	// Function keys on top (Exult uses several of them), a bit lower than the rest.
	constexpr int n_functions = 12;
	const int     row_h       = (back_top - gap) * 4 / (4 * n_rows + 3);
	int           y           = gap;
	for (int i = 0; i < n_functions; i++) {
		const int left = gap + i * (w - gap) / n_functions;
		const int next = gap + (i + 1) * (w - gap) / n_functions;
		keys.push_back({
				{left, y, next - left - gap + 1, row_h * 3 / 4 - gap},
                "F" + std::to_string(i + 1), SDLK_F1 + i, 0
        });
	}
	y += row_h * 3 / 4;
	for (const char* row : {"1234567890", "QWERTYUIOP", "ASDFGHJKL'", "ZXCVBNM,.?"}) {
		add_row(row, y, row_h - gap);
		y += row_h;
	}

	struct Wide {
		const char* label;
		SDL_Keycode key;
		char        text;
		int         units;    // Of a row's 80.
	};

	constexpr Wide last[] = {
			{  "ESC",    SDLK_ESCAPE,   0, 12},
            {    "^",    SDLK_LSHIFT,   0, 12},
            {"SPACE",     SDLK_SPACE, ' ', 28},
			{    "<", SDLK_BACKSPACE,   0, 12},
            {"ENTER",    SDLK_RETURN,   0, 16},
	};
	int units = 0;
	for (const Wide& wide : last) {
		const int left = gap + units * (w - gap) / 80;
		units += wide.units;
		const int next = gap + units * (w - gap) / 80;
		keys.push_back({
				{left, y, next - left - gap, row_h - gap},
                wide.label, wide.key, wide.text
        });
	}
}

int Dual_keyboard::key_at(int x, int y) const {
	const SDL_Point p = {x, y};
	for (size_t i = 0; i < keys.size(); i++) {
		// The gaps belong to the keys, too.
		SDL_Rect r = keys[i].at;
		r.w += gap;
		r.h += gap;
		if (SDL_PointInRect(&p, &r)) {
			return static_cast<int>(i);
		}
	}
	return -1;
}

void Dual_keyboard::send(const Key& key, bool down) {
	Dual_screen::push_key(key.key, down, shifted ? SDL_KMOD_SHIFT : SDL_KMOD_NONE);
	if (down && key.text != 0 && is_typing()) {
		// The event only has a pointer, so the text must live on until it is
		// handled.
		static std::array<char[2], 64> texts;
		static size_t                  n    = 0;
		char*                          text = texts[n++ % texts.size()];
		const auto                     c    = static_cast<unsigned char>(key.text);
		text[0]                             = static_cast<char>(shifted ? std::toupper(c) : std::tolower(c));
		text[1]                             = 0;
		SDL_Event ev;
		SDL_zero(ev);
		ev.type           = SDL_EVENT_TEXT_INPUT;
		ev.text.timestamp = SDL_GetTicksNS();
		ev.text.windowID  = SDL_GetWindowID(game_window());
		ev.text.text      = text;
		SDL_PushEvent(&ev);
	}
}

void Dual_keyboard::press(int x, int y) {
	if (opened && !is_typing() && y >= back_top) {
		close();
		return;
	}
	release();
	const int i = key_at(x, y);
	if (i < 0) {
		return;
	}
	redraw = true;
	if (keys[i].key == SDLK_LSHIFT) {
		shifted = !shifted;
		return;
	}
	pressed = i;
	send(keys[i], true);
}

void Dual_keyboard::release() {
	if (pressed >= 0) {
		send(keys[pressed], false);
		pressed = -1;
		shifted = false;    // It is for one key only.
		redraw  = true;
	}
}

void Dual_keyboard::draw(SDL_Surface* s) {
	redraw = false;
	fill(s, {0, 0, s->w, s->h}, back);
	for (size_t i = 0; i < keys.size(); i++) {
		const Key&     key  = keys[i];
		const bool     down = static_cast<int>(i) == pressed || (key.key == SDLK_LSHIFT && shifted);
		const SDL_Rect in   = {key.at.x + 1, key.at.y + 1, key.at.w - 2, key.at.h - 2};
		fill(s, key.at, border);
		fill(s, in, down ? face_down : face);
		draw_label(s, key.at, key.label, key.label.size() == 1 ? 2 : 1, ink);
	}
	if (!is_typing()) {
		draw_label(s, {0, back_top, width, back_area}, "BACK", 2, ink_back);
	}
}
