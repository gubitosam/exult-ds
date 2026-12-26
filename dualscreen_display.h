/*
 *  dualscreen_display.h - The device's second screen.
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

#ifndef DUALSCREEN_DISPLAY_H
#define DUALSCREEN_DISPLAY_H

#ifdef __GNUC__
#	pragma GCC diagnostic push
#	pragma GCC diagnostic ignored "-Wold-style-cast"
#	pragma GCC diagnostic ignored "-Wzero-as-null-pointer-constant"
#	if !defined(__llvm__) && !defined(__clang__)
#		pragma GCC diagnostic ignored "-Wuseless-cast"
#	endif
#endif    // __GNUC__
#include <SDL3/SDL.h>
#ifdef __GNUC__
#	pragma GCC diagnostic pop
#endif    // __GNUC__

/*
 *  What a platform has to provide for the panel on a second screen: pixels go
 *  out, touches come in. Everything here is called from the main thread; an
 *  implementation has to do its own locking against other threads.
 */
class Dual_display {
public:
	struct Status {
		bool     connected = false;    // There is a second screen, and we may use it.
		int      width     = 0;        // The part of it that we may use, in its own pixels.
		int      height    = 0;
		unsigned serial    = 0;    // Changes when all that was presented got lost.
		unsigned window    = 0;    // Changes when the system gave the game's window a new surface.
	};

	struct Touch {
		enum Type {
			down,
			motion,
			up,
			cancel
		};

		Type  type = cancel;
		float x    = 0;    // In pixels, like the size.
		float y    = 0;
	};

	virtual ~Dual_display() = default;

	// Turn the use of the second screen on or off. It is off at first.
	virtual void set_enabled(bool on) = 0;

	virtual Status get_status() = 0;
	// Get the next touch, if there was one. (Only one finger counts.)
	virtual bool next_touch(Touch& touch) = 0;

	// Show an area of the picture (32-bit XRGB), with each pixel enlarged 'scale'
	// times and the picture's upper left corner at (left, top) of the screen.
	// Returns false if that was not possible right now.
	virtual bool present(SDL_Surface* picture, const SDL_Rect& area, int scale, int left, int top) = 0;

	// Exchange what the two screens show: the game goes to the second one.
	// The sizes of the game's window and of this display change soon after.
	virtual void set_swapped(bool on) = 0;
};

#endif
