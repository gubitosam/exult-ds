/*
 *  dualscreen_panel.cc - Party, status and shortcuts on the second screen.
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

#include "dualscreen_panel.h"

#include "Gump.h"
#include "Gump_manager.h"
#include "actors.h"
#include "conversation.h"
#include "dualscreen.h"
#include "exult_constants.h"
#include "fnames.h"
#include "font.h"
#include "game.h"
#include "gameclk.h"
#include "gamewin.h"
#include "ibuf8.h"
#include "items.h"
#include "miscinf.h"
#include "mouse.h"
#include "palette.h"
#include "party.h"
#include "shapeid.h"
#include "ucmachine.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <memory>

extern bool g_waiting_for_click;    // exult.cc: the game asks to click on something.

namespace {
	class Strings {
	public:
		static auto Day() {
			return get_text_msg(0xB4A - msg_file_start);
		}

		static auto Gold() {
			return get_text_msg(0xB4B - msg_file_start);
		}

		static auto Load() {
			return get_text_msg(0xB4C - msg_file_start);
		}

		static auto Back() {
			return get_text_msg(0xB4D - msg_file_start);
		}

		static auto Choose_a_target() {
			return get_text_msg(0xB4E - msg_file_start);
		}

		static auto Touch_to_continue() {
			return get_text_msg(0xB4F - msg_file_start);
		}
	};

	struct Button {
		SDL_Keycode key;
		int         shape;    // Icon, from shapes.vga.
		int         label;    // Message number.
	};

	constexpr Button buttons[] = {
			{     SDLK_I, 801, 0xB40}, // Bag
			{     SDLK_B, 761, 0xB41}, // Spells
			{     SDLK_M, 178, 0xB42}, // Map
			{     SDLK_N, 797, 0xB43}, // Notes
			{     SDLK_K, 641, 0xB44}, // Keys
			{     SDLK_F, 377, 0xB45}, // Eat
			{     SDLK_C, 602, 0xB46}, // Combat
			{     SDLK_T, 722, 0xB47}, // Target
			{     SDLK_Z,  -1, 0xB48}, // Stats
			{SDLK_ESCAPE,  -1, 0xB49}, // Menu
	};
	constexpr int n_buttons = static_cast<int>(std::size(buttons));
	constexpr int per_row   = 5;

	constexpr int strip_height      = 18;    // Day, gold and load.
	constexpr int max_button        = 74;    // Height of the shortcuts.
	constexpr int details_height    = 24;    // Name and health below a portrait.
	constexpr int least_member      = 74;    // What a portrait and the bars need.
	constexpr int tab_width         = 28;    // Portraits above the windows.
	constexpr int max_members       = 8;
	constexpr int back_width        = 66;    // At least.
	constexpr int gold_shape        = 644;
	constexpr int max_answer_height = 48;

	using Color = Dual_panel::Color;
	constexpr Color back{43, 28, 16};
	constexpr Color strip{74, 47, 23};
	constexpr Color cell{58, 38, 20};
	constexpr Color face{107, 69, 34};
	constexpr Color face_down{150, 100, 50};
	constexpr Color face_fight{140, 36, 28};
	constexpr Color edge{168, 122, 63};
	constexpr Color empty{20, 12, 6};
	constexpr Color ink{246, 226, 184};
	constexpr Color ink_off{120, 98, 70};
	constexpr Color health_bar{200, 48, 44};
	constexpr Color health_low{232, 176, 32};
	constexpr Color poison_bar{60, 170, 60};
	constexpr Color mana_bar{59, 111, 216};

	void fill(SDL_Surface* s, int x, int y, int w, int h, Color c) {
		const SDL_Rect r = {x, y, w, h};
		SDL_FillSurfaceRect(s, &r, SDL_MapSurfaceRGB(s, c.r, c.g, c.b));
	}

	void draw_box(SDL_Surface* s, int x, int y, int w, int h, Color c) {
		fill(s, x, y, w, h, edge);
		fill(s, x + 1, y + 1, w - 2, h - 2, c);
	}

	void draw_bar(SDL_Surface* s, int x, int y, int w, int val, int max, Color c) {
		fill(s, x, y, w, 5, empty);
		if (val > 0 && max > 0) {
			fill(s, x, y, std::clamp(val * w / max, 1, w), 5, c);
		}
	}

	std::shared_ptr<Font> get_font() {
		return fontManager.get_font("SMALL_BLACK_FONT");
	}

	Actor* get_member(int i) {
		Game_window* gwin = Game_window::get_instance();
		if (i == 0) {
			return gwin->get_main_actor();
		}
		const Party_manager* party = gwin->get_party_man();
		return i <= party->get_count() ? gwin->get_npc(party->get_member(i - 1)) : nullptr;
	}

	Shape_frame* get_portrait(Actor* act) {
		int shape = Shapeinfo_lookup::GetFaceReplacement(act->get_face_shapenum());
		int frame = 0;
		if (shape == 0) {
			if (const Skin_data* skin = Shapeinfo_lookup::GetSkinInfoSafe(act)) {
				const bool tattoo = act->get_flag(Obj_flags::tattooed);
				shape             = tattoo ? skin->alter_face_shape : skin->face_shape;
				frame             = tattoo ? skin->alter_face_frame : skin->face_frame;
			}
		}
		return ShapeID(shape, frame, SF_FACES_VGA).get_shape();
	}
}    // namespace

/*
 *  What there is to show.
 */

Dual_panel::Mode Dual_panel::current_mode(const Dual_screen& screen, const std::vector<std::string>*& answers) const {
	answers           = nullptr;
	Game_window* gwin = Game_window::get_instance();
	if (!screen.is_playing() || gwin->get_main_actor() == nullptr) {
		return Mode::empty;
	}
	// A menu or a question comes before everything else.
	bool windows = false;
	for (const Gump* gump : *gwin->get_gump_man()) {
		if (!gump->is_persistent() && screen.is_on_desk(gump)) {
			if (gump->is_modal()) {
				return Mode::modal;
			}
			windows = true;
		}
	}
	const bool picking = g_waiting_for_click && Mouse::mouse()->get_shape() != Mouse::hand;
	if (const Conversation* conv = gwin->get_usecode()->get_conversation()) {
		answers = conv->get_choices();
		if (answers != nullptr) {
			return Mode::answers;
		}
		if (conv->get_num_faces_on_screen() > 0 && !picking) {
			return Mode::talk;
		}
	}
	if (g_waiting_for_click && !picking) {
		return Mode::talk;
	}
	// Stay the same while a window is being moved.
	if (windows || (shown.mode == Mode::windows && gwin->get_dragging_gump() != nullptr)) {
		return Mode::windows;
	}
	return picking ? Mode::pick : Mode::panel;
}

Dual_panel::State Dual_panel::current_state(const Dual_screen& screen) const {
	State                           st;
	const std::vector<std::string>* answers;
	st.mode = current_mode(screen, answers);
	if (st.mode == Mode::empty) {
		return st;
	}
	if (answers != nullptr) {
		st.answers = *answers;
	}
	Game_window* gwin  = Game_window::get_instance();
	const int    count = std::min(gwin->get_party_man()->get_count() + 1, max_members);
	int          gold  = 0;
	for (int i = 0; i < count; i++) {
		Actor* act = get_member(i);
		if (act == nullptr) {
			continue;
		}
		st.party.push_back(
				{act->get_npc_num(), act->get_effective_prop(Actor::health), act->get_effective_prop(Actor::strength),
				 act->get_effective_prop(Actor::mana), act->get_effective_prop(Actor::magic), act->get_flag(Obj_flags::poisoned),
				 act->get_flag(Obj_flags::asleep)});
		gold += act->count_objects(gold_shape);
	}
	if (Game::get_game_type() == BLACK_GATE) {
		st.gold = gold;    // Serpent Isle has three currencies.
	}
	const Game_clock* clock = gwin->get_clock();
	st.day                  = clock->get_day();
	st.minutes              = clock->get_hour() * 60 + clock->get_minute();
	st.load                 = gwin->get_main_actor()->get_weight() / 10;
	st.max_load             = gwin->get_main_actor()->get_max_weight();
	st.combat               = gwin->in_combat();
	st.usable = !g_waiting_for_click && !gwin->get_gump_man()->modal_gump_mode() && !gwin->get_usecode()->in_usecode();
	return st;
}

bool Dual_panel::has_changed(const Dual_screen& screen) {
	// The mode has to follow at once; the numbers can wait a moment.
	const Uint64                    now = SDL_GetTicks();
	const std::vector<std::string>* answers;
	const Mode                      mode = current_mode(screen, answers);
	if (now - last_check >= 200 || mode != shown.mode || (answers != nullptr && *answers != shown.answers)) {
		last_check = now;
		State st   = current_state(screen);
		if (!(st == shown)) {
			shown  = std::move(st);
			redraw = true;
		}
	}
	return redraw;
}

/*
 *  Drawing.
 */

void Dual_panel::load_colors() {
	if (have_colors) {
		return;
	}
	Palette pal;
	pal.load(PALETTES_FLX, PATCH_PALETTES, PALETTE_DAY);
	for (int i = 0; i < 256; i++) {
		colors[i]
				= {static_cast<Uint8>(pal.get_red(i) * 255 / 63), static_cast<Uint8>(pal.get_green(i) * 255 / 63),
				   static_cast<Uint8>(pal.get_blue(i) * 255 / 63)};
	}
	have_colors = true;
}

void Dual_panel::get_pixels(SDL_Surface* s, uint32_t (&pixels)[256]) {
	load_colors();
	for (int i = 0; i < 256; i++) {
		pixels[i] = SDL_MapSurfaceRGB(s, colors[i].r, colors[i].g, colors[i].b);
	}
}

// Copy an 8-bit picture (255 = see through), enlarged 'scale' times.
void Dual_panel::draw_picture(
		SDL_Surface* s, Image_buffer8& from, int w, int h, int x, int y, int scale, const Color* one_color) const {
	for (int py = std::max(0, -y); py < h * scale && y + py < s->h; py++) {
		auto* row = static_cast<Uint8*>(s->pixels) + static_cast<ptrdiff_t>(y + py) * s->pitch;
		for (int px = std::max(0, -x); px < w * scale && x + px < s->w; px++) {
			const unsigned char pix = from.get_pixel8(px / scale, py / scale);
			if (pix != 255) {
				const Color  c     = one_color ? *one_color : colors[pix];
				const Uint32 value = SDL_MapSurfaceRGB(s, c.r, c.g, c.b);
				std::memcpy(row + (x + px) * sizeof(value), &value, sizeof(value));
			}
		}
	}
}

// Center a shape in a box; what does not fit is cut off all around.
void Dual_panel::draw_shape(SDL_Surface* s, Shape_frame* frame, int x, int y, int w, int h, bool enlarge) const {
	if (frame == nullptr || w <= 0 || h <= 0) {
		return;
	}
	const int     fw    = frame->get_width();
	const int     fh    = frame->get_height();
	const int     scale = enlarge && fw * 2 <= w && fh * 2 <= h ? 2 : 1;
	const int     cw    = std::min(fw, w);
	const int     ch    = std::min(fh, h);
	Image_buffer8 buf(cw, ch);
	buf.fill8(255);
	frame->paint(&buf, frame->get_xleft() - (fw - cw) / 2, frame->get_yabove() - (fh - ch) / 2);
	draw_picture(s, buf, cw, ch, x + (w - cw * scale) / 2, y + (h - ch * scale) / 2, scale, nullptr);
}

// align: -1 = right of x, 0 = centered, 1 = left of x.
void Dual_panel::draw_text(SDL_Surface* s, const std::string& text, int x, int y, int align, Color c, int scale) const {
	const std::shared_ptr<Font> font = get_font();
	if (!font || text.empty()) {
		return;
	}
	const int     w = font->get_text_width(text.c_str());
	const int     h = font->get_text_height() + 2;
	Image_buffer8 buf(w + 2, h);
	buf.fill8(255);
	// Fonts always draw to the current render target.
	Game_window*   gwin   = Game_window::get_instance();
	Image_buffer8* before = gwin->push_render_target(&buf);
	font->paint_text(&buf, text.c_str(), 0, 0);
	gwin->pop_render_target(before);
	const int left = align < 0 ? x : (align == 0 ? x - w * scale / 2 : x - w * scale);
	draw_picture(s, buf, w + 2, h, left, y, scale, &c);
}

int Dual_panel::columns() const {
	return shown.party.size() <= max_members / 2 ? max_members / 2 : max_members;
}

int Dual_panel::button_height() const {
	return std::min(max_button, (height - strip_height) / 3);
}

int Dual_panel::buttons_top() const {
	return height - 2 * button_height();
}

int Dual_panel::back_left() const {
	return std::max(max_members * tab_width + 10, width - 2 * back_width);
}

void Dual_panel::draw_member(SDL_Surface* s, const Member& m, Actor* act, int x, int y, int w, int h, bool down) const {
	fill(s, x, y, w, h, down ? face_down : cell);
	const int text_h = h >= least_member - 4 + details_height ? details_height : 0;
	draw_shape(s, get_portrait(act), x + 1, y + 1, w - 2, h - 15 - text_h, false);
	const int   by           = y + h - 13 - text_h;
	const Color health_color = m.poisoned ? poison_bar : (m.health * 3 < m.max_health ? health_low : health_bar);
	draw_bar(s, x + 3, by, w - 6, m.health, m.max_health, health_color);
	if (m.max_mana > 0) {
		draw_bar(s, x + 3, by + 6, w - 6, m.mana, m.max_mana, mana_bar);
	}
	if (text_h > 0) {
		// Cut off names that are too long.
		const std::shared_ptr<Font> font = get_font();
		std::string                 name = act->get_npc_name();
		while (font && !name.empty() && font->get_text_width(name.c_str()) > w) {
			name.pop_back();
		}
		draw_text(s, name, x + w / 2, by + 13, 0, m.asleep ? ink_off : ink);
		char text[32];
		std::snprintf(text, sizeof(text), "%d/%d", std::max(0, m.health), m.max_health);
		draw_text(s, text, x + w / 2, by + 24, 0, m.asleep ? ink_off : ink);
	}
}

void Dual_panel::draw_status(SDL_Surface* s) const {
	fill(s, 0, 0, width, strip_height, pressed == strip_item ? face_down : strip);
	char text[80];
	std::snprintf(text, sizeof(text), "%s %d, %d:%02d", Strings::Day(), shown.day + 1, shown.minutes / 60, shown.minutes % 60);
	draw_text(s, text, 8, 5, -1, ink);
	if (shown.gold >= 0) {
		std::snprintf(text, sizeof(text), "%s %d", Strings::Gold(), shown.gold);
		draw_text(s, text, width / 2, 5, 0, ink);
	}
	std::snprintf(text, sizeof(text), "%s %d/%d", Strings::Load(), shown.load, shown.max_load);
	draw_text(s, text, width - 8, 5, 1, shown.load > shown.max_load ? health_low : ink);

	const int cols = columns();
	const int h    = buttons_top() - strip_height;
	for (size_t i = 0; i < shown.party.size(); i++) {
		const int n = static_cast<int>(i);
		if (Actor* act = get_member(n)) {
			const int x = n * width / cols;
			draw_member(
					s, shown.party[i], act, x + 1, strip_height + 2, (n + 1) * width / cols - x - 2, h - 4,
					pressed == first_member + n);
		}
	}
}

void Dual_panel::draw_buttons(SDL_Surface* s) const {
	const int bh = button_height();
	for (int i = 0; i < n_buttons; i++) {
		const Button& b      = buttons[i];
		const int     left   = i % per_row * width / per_row;
		const int     x      = left + 2;
		const int     y      = buttons_top() + i / per_row * bh + 1;
		const int     w      = (i % per_row + 1) * width / per_row - left - 4;
		const int     h      = bh - 4;
		const bool    active = shown.usable || b.key == SDLK_ESCAPE;
		const Color   color
				= pressed == first_button + i ? face_down : (b.key == SDLK_C && shown.combat ? face_fight : (active ? face : cell));
		draw_box(s, x, y, w, h, color);
		const int cx = x + w / 2;
		if (b.shape >= 0) {
			draw_shape(s, ShapeID(b.shape, 0, SF_SHAPES_VGA).get_shape(), x + 3, y + 3, w - 6, h - 20, true);
		} else if (b.key == SDLK_ESCAPE) {    // Menu: three lines.
			for (int k = 0; k < 3; k++) {
				fill(s, cx - 12, y + 18 + k * 9, 24, 4, ink);
			}
		} else {    // Stats: three bars.
			fill(s, cx - 12, y + 32, 6, 10, health_bar);
			fill(s, cx - 3, y + 24, 6, 18, health_low);
			fill(s, cx + 6, y + 16, 6, 26, mana_bar);
		}
		draw_text(s, get_text_msg(b.label - msg_file_start), cx, y + h - 14, 0, active ? ink : ink_off);
	}
}

// Above the open windows: everyone in the party and the way back.
void Dual_panel::draw_window_bar(SDL_Surface* s) const {
	fill(s, 0, 0, width, bar_height, strip);
	for (size_t i = 0; shown.mode == Mode::windows && i < shown.party.size(); i++) {
		const int n = static_cast<int>(i);
		if (Actor* act = get_member(n)) {
			const int x = n * tab_width + 2;
			fill(s, x, 1, tab_width - 2, bar_height - 2, pressed == first_member + n ? ink : edge);
			draw_shape(s, get_portrait(act), x + 1, 2, tab_width - 4, bar_height - 4, false);
		}
	}
	const int left = back_left();
	draw_box(s, left, 1, width - left - 2, bar_height - 2, pressed == back_item ? face_down : face);
	draw_text(s, Strings::Back(), (width + left) / 2 - 1, 10, 0, ink);
}

Dual_panel::Answer_grid Dual_panel::answer_grid() const {
	const int count = std::max(1, static_cast<int>(shown.answers.size()));
	const int cols  = count <= 4 ? 1 : (count <= 14 ? 2 : 3);
	const int rows  = (count + cols - 1) / cols;
	return {cols, width / cols, std::min(max_answer_height, height / rows)};
}

void Dual_panel::draw_answers(SDL_Surface* s) const {
	const Answer_grid           grid  = answer_grid();
	const std::shared_ptr<Font> font  = get_font();
	int                         scale = grid.h >= 24 ? 2 : 1;
	for (const auto& text : shown.answers) {
		if (font && font->get_text_width(text.c_str()) * 2 > grid.w - 12) {
			scale = 1;
		}
	}
	for (size_t i = 0; i < shown.answers.size(); i++) {
		const int n = static_cast<int>(i);
		const int x = n % grid.cols * grid.w + 2;
		const int y = n / grid.cols * grid.h + 2;
		draw_box(s, x, y, grid.w - 4, grid.h - 4, pressed == first_answer + n ? face_down : face);
		draw_text(s, shown.answers[i], x + grid.w / 2 - 2, y + (grid.h - 4) / 2 - 5 * scale + 1, 0, ink, scale);
	}
}

void Dual_panel::draw(SDL_Surface* s) {
	redraw = false;
	fill(s, 0, 0, s->w, s->h, back);
	if (shown.mode == Mode::empty) {
		return;
	}
	load_colors();
	const int middle = height / 2 - 8;
	switch (shown.mode) {
	case Mode::windows:
	case Mode::modal:
		draw_window_bar(s);
		break;
	case Mode::pick:
		draw_window_bar(s);
		draw_text(s, Strings::Choose_a_target(), width / 2, middle, 0, ink, 2);
		break;
	case Mode::answers:
		draw_answers(s);
		break;
	case Mode::talk:
		draw_text(s, Strings::Touch_to_continue(), width / 2, middle, 0, pressed == continue_item ? edge : ink, 2);
		break;
	default:
		draw_status(s);
		draw_buttons(s);
		break;
	}
}

/*
 *  Touching it.
 */

int Dual_panel::item_at(int x, int y) const {
	if (x < 0 || x >= width || y < 0 || y >= height) {
		return no_item;
	}
	const auto member_at = [this](int i) {
		return shown.usable && i < static_cast<int>(shown.party.size()) ? first_member + i : static_cast<int>(no_item);
	};
	switch (shown.mode) {
	case Mode::empty:
		return no_item;
	case Mode::talk:
		return continue_item;
	case Mode::answers: {
		const Answer_grid grid = answer_grid();
		const int         i    = y / grid.h * grid.cols + std::min(x / grid.w, grid.cols - 1);
		return i < static_cast<int>(shown.answers.size()) ? first_answer + i : static_cast<int>(no_item);
	}
	case Mode::windows:
	case Mode::pick:
	case Mode::modal:
		if (y >= bar_height) {
			return no_item;
		}
		if (x >= back_left()) {
			return back_item;
		}
		return shown.mode == Mode::windows ? member_at(x / tab_width) : static_cast<int>(no_item);
	case Mode::panel:
		break;
	}
	if (y < strip_height) {
		return strip_item;
	}
	if (y < buttons_top()) {
		return member_at(x * columns() / width);
	}
	const int i = (y - buttons_top()) / button_height() * per_row + x * per_row / width;
	return i < n_buttons && (shown.usable || buttons[i].key == SDLK_ESCAPE) ? first_button + i : static_cast<int>(no_item);
}

void Dual_panel::set_pressed(int item) {
	if (pressed != item) {
		pressed = item;
		redraw  = true;
	}
}

SDL_Keycode Dual_panel::get_key(int item) {
	if (item >= first_button && item < first_button + n_buttons) {
		return buttons[item - first_button].key;
	}
	if (item >= first_member && item < first_member + max_members) {
		return SDLK_1 + (item - first_member);
	}
	if (item == back_item) {
		return SDLK_ESCAPE;
	}
	if (item >= first_answer) {    // The keys that get_user_choice_num() knows.
		const int i = item - first_answer;
		if (i < 9) {
			return SDLK_1 + i;
		}
		if (i < 9 + 26) {
			return SDLK_A + (i - 9);
		}
	}
	return SDLK_UNKNOWN;
}
