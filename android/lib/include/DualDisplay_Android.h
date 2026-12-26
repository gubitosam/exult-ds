/*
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

#ifndef DUALDISPLAY_ANDROID_H
#define DUALDISPLAY_ANDROID_H

#include <dualscreen_display.h>
#include <jni.h>

/*
 *  The second display of an Android device. SecondScreen.java finds it, and
 *  gives us a surface to draw on and the touches.
 */
class Dual_display_Android final : public Dual_display {
	JNIEnv*   m_jniEnv;
	jobject   m_exultActivityObject = nullptr;
	jmethodID m_setEnabledMethod    = nullptr;
	jmethodID m_setSwappedMethod    = nullptr;

	void call(jmethodID method, bool value);

public:
	Dual_display_Android();
	~Dual_display_Android() final;
	Dual_display_Android(const Dual_display_Android&)            = delete;
	Dual_display_Android& operator=(const Dual_display_Android&) = delete;

	void   set_enabled(bool on) final;
	Status get_status() final;
	bool   next_touch(Touch& touch) final;
	bool   present(SDL_Surface* picture, const SDL_Rect& area, int scale, int left, int top) final;
	void   set_swapped(bool on) final;
};

#endif
