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

#include "DualDisplay_Android.h"

#include "ignore_unused_variable_warning.h"

#include <SDL3/SDL_system.h>
#include <android/native_window_jni.h>

#include <algorithm>
#include <cstring>
#include <deque>
#include <mutex>
#include <vector>

namespace {
	/*
	 *  What Java's UI thread and the engine's thread share. There is only one
	 *  second screen, and Java may call before or after the engine uses it.
	 */
	struct Shared {
		std::mutex                      mutex;
		ANativeWindow*                  window = nullptr;    // Null while there is nothing to draw on.
		Dual_display::Status            status;
		std::deque<Dual_display::Touch> touches;
	};

	Shared& get_shared() {
		// Never destroyed, because Java's thread is still there while the
		// engine's leaves with exit().
		static auto* shared = new Shared;
		return *shared;
	}

	// Call this with the mutex locked.
	void release_window(Shared& shared) {
		if (shared.window != nullptr) {
			ANativeWindow_release(shared.window);
			shared.window = nullptr;
		}
	}

	// Nobody takes touches out while the engine is busy or asleep.
	constexpr size_t max_touches = 256;

	// From SDL's XRGB (as a number) to Android's RGBX (in memory).
	constexpr uint32_t to_android(uint32_t pixel) {
		return 0xff000000U | ((pixel & 0xffU) << 16U) | (pixel & 0xff00U) | ((pixel >> 16U) & 0xffU);
	}
}    // namespace

extern "C" JNIEXPORT void JNICALL
		Java_info_exult_SecondScreen_nativeSurfaceChanged(JNIEnv* env, jclass self, jobject surface, jint width, jint height) {
	ignore_unused_variable_warning(self);
	Shared&                           shared = get_shared();
	const std::lock_guard<std::mutex> lock(shared.mutex);
	release_window(shared);
	shared.window = ANativeWindow_fromSurface(env, surface);
	if (shared.window == nullptr || ANativeWindow_setBuffersGeometry(shared.window, width, height, WINDOW_FORMAT_RGBX_8888) != 0) {
		SDL_Log("Second screen: can't draw on its surface");
		release_window(shared);
		return;
	}
	shared.status.connected = true;
	shared.status.width     = width;
	shared.status.height    = height;
	++shared.status.serial;
}

/*
 *  The surface also goes when the app is in the background or the screens are
 *  being swapped, so this doesn't mean that the screen is gone. Android doesn't
 *  allow any drawing after this returns.
 */
extern "C" JNIEXPORT void JNICALL Java_info_exult_SecondScreen_nativeSurfaceDestroyed(JNIEnv* env, jclass self) {
	ignore_unused_variable_warning(env, self);
	Shared&                           shared = get_shared();
	const std::lock_guard<std::mutex> lock(shared.mutex);
	release_window(shared);
}

extern "C" JNIEXPORT void JNICALL Java_info_exult_SecondScreen_nativeGameSurfaceChanged(JNIEnv* env, jclass self) {
	ignore_unused_variable_warning(env, self);
	Shared&                           shared = get_shared();
	const std::lock_guard<std::mutex> lock(shared.mutex);
	++shared.status.window;
}

extern "C" JNIEXPORT void JNICALL Java_info_exult_SecondScreen_nativeDisconnected(JNIEnv* env, jclass self) {
	ignore_unused_variable_warning(env, self);
	Shared&                           shared = get_shared();
	const std::lock_guard<std::mutex> lock(shared.mutex);
	release_window(shared);
	shared.status.connected = false;
	shared.touches.clear();
}

extern "C" JNIEXPORT void JNICALL
		Java_info_exult_SecondScreen_nativeTouch(JNIEnv* env, jclass self, jint type, jfloat x, jfloat y) {
	ignore_unused_variable_warning(env, self);
	using Touch = Dual_display::Touch;
	Touch touch;
	touch.type                               = static_cast<Touch::Type>(type);
	touch.x                                  = x;
	touch.y                                  = y;
	Shared&                           shared = get_shared();
	const std::lock_guard<std::mutex> lock(shared.mutex);
	if (touch.type == Touch::motion) {
		if (!shared.touches.empty() && shared.touches.back().type == Touch::motion) {
			shared.touches.back() = touch;    // Only the latest position matters.
			return;
		}
	} else if (shared.touches.size() >= max_touches && touch.type == Touch::down) {
		shared.touches.clear();
		// Whatever was down is let go.
		shared.touches.push_back(Touch{});
	}
	shared.touches.push_back(touch);
}

Dual_display_Android::Dual_display_Android() : m_jniEnv(static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv())) {
	auto* jclass   = m_jniEnv->FindClass("info/exult/ExultActivity");
	auto* jmethod  = m_jniEnv->GetStaticMethodID(jclass, "instance", "()Linfo/exult/ExultActivity;");
	auto* activity = m_jniEnv->CallStaticObjectMethod(jclass, jmethod);
	// This object lives longer than any local reference has to.
	m_exultActivityObject = m_jniEnv->NewGlobalRef(activity);
	m_setEnabledMethod    = m_jniEnv->GetMethodID(jclass, "setSecondScreenEnabled", "(Z)V");
	m_setSwappedMethod    = m_jniEnv->GetMethodID(jclass, "setScreensSwapped", "(Z)V");
	m_jniEnv->DeleteLocalRef(activity);
	m_jniEnv->DeleteLocalRef(jclass);
}

Dual_display_Android::~Dual_display_Android() {
	// The screens stay as they are: the activity closes its window itself. Moving
	// SDL's view now would wake up SDL, which may already have quit.
	m_jniEnv->DeleteGlobalRef(m_exultActivityObject);
}

void Dual_display_Android::call(jmethodID method, bool value) {
	m_jniEnv->CallVoidMethod(m_exultActivityObject, method, static_cast<jboolean>(value ? JNI_TRUE : JNI_FALSE));
}

void Dual_display_Android::set_enabled(bool on) {
	call(m_setEnabledMethod, on);
}

void Dual_display_Android::set_swapped(bool on) {
	call(m_setSwappedMethod, on);
}

Dual_display::Status Dual_display_Android::get_status() {
	Shared&                           shared = get_shared();
	const std::lock_guard<std::mutex> lock(shared.mutex);
	return shared.status;
}

bool Dual_display_Android::next_touch(Touch& touch) {
	Shared&                           shared = get_shared();
	const std::lock_guard<std::mutex> lock(shared.mutex);
	if (shared.touches.empty()) {
		return false;
	}
	touch = shared.touches.front();
	shared.touches.pop_front();
	return true;
}

/*
 *  The panel is small, changes rarely, and then mostly in small areas. So write
 *  the pixels directly, instead of having a second graphics context next to the
 *  one that SDL has.
 */
bool Dual_display_Android::present(SDL_Surface* picture, const SDL_Rect& area, int scale, int left, int top) {
	Shared&                           shared = get_shared();
	const std::lock_guard<std::mutex> lock(shared.mutex);
	if (shared.window == nullptr) {
		return false;
	}
	ARect dirty;
	dirty.left   = left + area.x * scale;
	dirty.top    = top + area.y * scale;
	dirty.right  = dirty.left + area.w * scale;
	dirty.bottom = dirty.top + area.h * scale;
	ANativeWindow_Buffer buffer;
	// This enlarges the area if the buffer didn't get what was drawn before, and
	// then expects all of it to be drawn.
	if (ANativeWindow_lock(shared.window, &buffer, &dirty) != 0) {
		return false;
	}
	const int x0 = std::max<int>(dirty.left, 0);
	const int y0 = std::max<int>(dirty.top, 0);
	const int x1 = std::min<int>(dirty.right, buffer.width);
	const int y1 = std::min<int>(dirty.bottom, buffer.height);
	if (x0 < x1 && y0 < y1 && SDL_LockSurface(picture)) {
		const size_t          bytes = static_cast<size_t>(x1 - x0) * sizeof(uint32_t);
		std::vector<uint32_t> line(static_cast<size_t>(x1 - x0));
		int                   last_row = -2;
		for (int y = y0; y < y1; ++y) {
			// Around the picture, the screen is black.
			const int row = y >= top && y < top + picture->h * scale ? (y - top) / scale : -1;
			if (row != last_row) {
				last_row = row;
				std::fill(line.begin(), line.end(), to_android(0));
				if (row >= 0) {
					const auto* from = reinterpret_cast<const uint32_t*>(
							static_cast<const uint8_t*>(picture->pixels) + row * picture->pitch);
					const int from_x = std::max(x0, left);
					const int to_x   = std::min(x1, left + picture->w * scale);
					for (int x = from_x; x < to_x; ++x) {
						line[static_cast<size_t>(x - x0)] = to_android(from[(x - left) / scale]);
					}
				}
			}
			// The stride is in pixels.
			auto* to = static_cast<uint32_t*>(buffer.bits) + static_cast<ptrdiff_t>(y) * buffer.stride + x0;
			std::memcpy(to, line.data(), bytes);
		}
		SDL_UnlockSurface(picture);
	}
	return ANativeWindow_unlockAndPost(shared.window) == 0;
}
