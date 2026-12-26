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
package info.exult;

import android.annotation.SuppressLint;
import android.app.Presentation;
import android.content.Context;
import android.graphics.Color;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.Display;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowManager;
import android.widget.FrameLayout;
import androidx.annotation.NonNull;
import androidx.core.graphics.Insets;
import androidx.core.view.ViewCompat;
import androidx.core.view.WindowCompat;
import androidx.core.view.WindowInsetsCompat;
import androidx.core.view.WindowInsetsControllerCompat;
import org.libsdl.app.SDLActivity;

/**
 * Finds a second display, and shows either the panel or the game on it. The
 * panel itself is drawn by the engine: here, it is only a surface and touches.
 * See DualDisplay_Android.cc for the other half.
 *
 * SDL knows a single window, so the panel can't be one of its windows. To swap
 * the screens, SDL's view moves to the window on the other display. For SDL,
 * that is the same as if the app went to the background and came back.
 *
 * Everything here runs on the UI thread.
 */
final class SecondScreen implements DisplayManager.DisplayListener {
	private static final String TAG = "exult-second-screen";
	// A display may need a moment until it accepts windows.
	private static final int  RETRIES        = 5;
	private static final long RETRY_DELAY_MS = 500;

	// Must match Dual_display::Touch::Type.
	private static final int TOUCH_DOWN   = 0;
	private static final int TOUCH_MOTION = 1;
	private static final int TOUCH_UP     = 2;
	private static final int TOUCH_CANCEL = 3;

	private static native void nativeSurfaceChanged(Surface surface, int width, int height);
	private static native void nativeSurfaceDestroyed();
	private static native void nativeDisconnected();
	private static native void nativeGameSurfaceChanged();
	private static native void nativeTouch(int type, float x, float y);

	private final ExultActivity  mActivity;
	private final ViewGroup      mGameLayout;    // Of the activity.
	private final View           mGameView;      // Where SDL draws.
	private final PanelView      mPanelView;
	private final DisplayManager mDisplayManager;
	private final Handler        mHandler = new Handler(Looper.getMainLooper());
	private final Runnable       mUpdate  = this::update;
	private SecondWindow         mWindow;
	private boolean              mEnabled;
	private boolean              mSwapped;
	private boolean              mStarted;
	private int                  mFailures;

	SecondScreen(ExultActivity activity, ViewGroup gameLayout, SurfaceView gameView) {
		mActivity       = activity;
		mGameLayout     = gameLayout;
		mGameView       = gameView;
		mPanelView      = new PanelView(activity);
		mDisplayManager = (DisplayManager)activity.getSystemService(Context.DISPLAY_SERVICE);
		// SDL's own callback was added before, so SDL already knows the new
		// surface when this one is called.
		gameView.getHolder().addCallback(new SurfaceHolder.Callback() {
			@Override
			public void surfaceCreated(@NonNull SurfaceHolder holder) {
				// surfaceChanged() always follows.
			}

			@Override
			public void surfaceChanged(@NonNull SurfaceHolder holder, int format, int width, int height) {
				nativeGameSurfaceChanged();
			}

			@Override
			public void surfaceDestroyed(@NonNull SurfaceHolder holder) {
				// SDL puts the engine to sleep.
			}
		});
	}

	void setEnabled(boolean enabled) {
		if (mEnabled == enabled) {
			return;
		}
		mEnabled  = enabled;
		mFailures = 0;
		if (enabled) {
			mDisplayManager.registerDisplayListener(this, mHandler);
		} else {
			mDisplayManager.unregisterDisplayListener(this);
		}
		update();
	}

	void setSwapped(boolean swapped) {
		if (mSwapped != swapped) {
			mSwapped = swapped;
			if (mWindow != null) {
				arrangeViews(true);
			}
		}
	}

	void onStart() {
		mStarted  = true;
		mFailures = 0;
		update();
	}

	/**
	 * The second display belongs to others while we are in the background. That
	 * is no reason to rearrange the game: the engine sleeps until we are back.
	 */
	void onStop() {
		mStarted = false;
		mHandler.removeCallbacks(mUpdate);
		// The game may stay in the closed window until update() moves it.
		closeWindow();
	}

	void onDestroy() {
		onStop();
		if (mEnabled) {
			mEnabled = false;
			mDisplayManager.unregisterDisplayListener(this);
		}
	}

	@Override
	public void onDisplayAdded(int displayId) {
		mFailures = 0;
		update();
	}

	@Override
	public void onDisplayRemoved(int displayId) {
		update();
	}

	@Override
	public void onDisplayChanged(int displayId) {
		// It may have been turned on or off, but this also happens each time
		// that the refresh rate changes.
		update();
	}

	/**
	 * Find the display to use, or null.
	 */
	private Display findDisplay() {
		final Display own = mActivity.getWindowManager().getDefaultDisplay();
		for (Display display : mDisplayManager.getDisplays(DisplayManager.DISPLAY_CATEGORY_PRESENTATION)) {
			if (display.getDisplayId() != own.getDisplayId() && display.isValid() && display.getState() != Display.STATE_OFF) {
				return display;
			}
		}
		return null;
	}

	/**
	 * Open or close the window on the second display, as needed.
	 */
	private void update() {
		mHandler.removeCallbacks(mUpdate);
		if (!mStarted) {
			return;
		}
		final Display display = mEnabled ? findDisplay() : null;
		if (mWindow != null && (display == null || display.getDisplayId() != mWindow.getDisplay().getDisplayId())) {
			closeWindow();
		}
		if (display == null) {
			arrangeViews(false);
			nativeDisconnected();
		} else if (mWindow == null) {
			openWindow(display);
		}
	}

	private void openWindow(Display display) {
		final SecondWindow window = new SecondWindow(mActivity, display);
		try {
			window.show();
		} catch (WindowManager.InvalidDisplayException | WindowManager.BadTokenException e) {
			Log.w(TAG, "Can't use display " + display.getDisplayId(), e);
			if (++mFailures < RETRIES) {
				mHandler.postDelayed(mUpdate, RETRY_DELAY_MS);
			} else {
				arrangeViews(false);
				nativeDisconnected();
			}
			return;
		}
		Log.i(TAG, "Using display " + display.getDisplayId() + " (" + display.getName() + ")");
		mFailures = 0;
		mWindow   = window;
		// Android closes the window by itself if the display goes away or gets
		// another resolution.
		window.setOnDismissListener(dialog -> {
			if (mWindow == window) {
				closeWindow();
				mHandler.postDelayed(mUpdate, RETRY_DELAY_MS);
			}
		});
		arrangeViews(true);
	}

	private void closeWindow() {
		if (mWindow != null) {
			final SecondWindow window = mWindow;
			mWindow                   = null;
			window.dismiss();
		}
	}

	/**
	 * Put the game and the panel where they belong. Without a second display,
	 * there is only the game.
	 */
	private void arrangeViews(boolean usePanel) {
		final boolean   swap     = usePanel && mSwapped;
		final ViewGroup forGame  = swap ? mWindow.mContent : mGameLayout;
		ViewGroup       forPanel = null;
		if (usePanel) {
			forPanel = swap ? mGameLayout : mWindow.mContent;
		}
		if (mPanelView.getParent() != forPanel) {
			detach(mPanelView);
		}
		if (mGameView.getParent() != forGame) {
			detach(mGameView);
			attach(mGameView, forGame);
		}
		if (forPanel != null && mPanelView.getParent() == null) {
			attach(mPanelView, forPanel);
		}
		// The keys go to the activity's window, whatever it shows.
		(swap ? mPanelView : mGameView).requestFocus();
	}

	private static void detach(View view) {
		if (view.getParent() != null) {
			((ViewGroup)view.getParent()).removeView(view);
		}
	}

	private static void attach(View view, ViewGroup parent) {
		// Below the buttons that the activity has on top of the game.
		parent.addView(
				view, 0, new ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
	}

	/**
	 * The window on the second display.
	 */
	private static final class SecondWindow extends Presentation {
		final FrameLayout mContent;

		SecondWindow(Context context, Display display) {
			super(context, display);
			mContent = new FrameLayout(context);
		}

		@Override
		protected void onCreate(Bundle savedInstanceState) {
			super.onCreate(savedInstanceState);
			final Window window = getWindow();
			// Keys and the gamepad have to stay with the activity, even after
			// this window was touched.
			window.addFlags(
					WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL
					| WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON | WindowManager.LayoutParams.FLAG_HARDWARE_ACCELERATED);
			window.setBackgroundDrawableResource(android.R.color.black);
			window.setLayout(WindowManager.LayoutParams.MATCH_PARENT, WindowManager.LayoutParams.MATCH_PARENT);
			WindowCompat.setDecorFitsSystemWindows(window, false);
			setCancelable(false);

			mContent.setBackgroundColor(Color.BLACK);
			// A window without focus may not be allowed to hide the system's
			// bars: then stay clear of them.
			ViewCompat.setOnApplyWindowInsetsListener(mContent, (v, insets) -> {
				final Insets bars
						= insets.getInsets(WindowInsetsCompat.Type.systemBars() | WindowInsetsCompat.Type.displayCutout());
				v.setPadding(bars.left, bars.top, bars.right, bars.bottom);
				return insets;
			});
			setContentView(mContent);

			final WindowInsetsControllerCompat controller = WindowCompat.getInsetsController(window, window.getDecorView());
			controller.setSystemBarsBehavior(WindowInsetsControllerCompat.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
			controller.hide(WindowInsetsCompat.Type.systemBars());
		}
	}

	/**
	 * What the engine draws the panel on.
	 */
	private static final class PanelView extends SurfaceView implements SurfaceHolder.Callback {
		private int mPointer = MotionEvent.INVALID_POINTER_ID;

		PanelView(Context context) {
			super(context);
			getHolder().addCallback(this);
			setFocusable(true);
			setFocusableInTouchMode(true);
		}

		@Override
		public void surfaceCreated(@NonNull SurfaceHolder holder) {
			// surfaceChanged() always follows.
		}

		@Override
		public void surfaceChanged(@NonNull SurfaceHolder holder, int format, int width, int height) {
			nativeSurfaceChanged(holder.getSurface(), width, height);
		}

		@Override
		public void surfaceDestroyed(@NonNull SurfaceHolder holder) {
			nativeSurfaceDestroyed();
		}

		/**
		 * Only the first finger counts, until it is lifted.
		 */
		@SuppressLint("ClickableViewAccessibility")
		@Override
		public boolean onTouchEvent(MotionEvent event) {
			final int index = event.getActionIndex();
			switch (event.getActionMasked()) {
			case MotionEvent.ACTION_DOWN:
				mPointer = event.getPointerId(0);
				nativeTouch(TOUCH_DOWN, event.getX(), event.getY());
				break;
			case MotionEvent.ACTION_MOVE: {
				final int moved = event.findPointerIndex(mPointer);
				if (moved >= 0) {
					nativeTouch(TOUCH_MOTION, event.getX(moved), event.getY(moved));
				}
				break;
			}
			case MotionEvent.ACTION_UP:
			case MotionEvent.ACTION_POINTER_UP:
				if (event.getPointerId(index) == mPointer) {
					mPointer = MotionEvent.INVALID_POINTER_ID;
					nativeTouch(TOUCH_UP, event.getX(index), event.getY(index));
				}
				break;
			case MotionEvent.ACTION_CANCEL:
				if (mPointer != MotionEvent.INVALID_POINTER_ID) {
					mPointer = MotionEvent.INVALID_POINTER_ID;
					nativeTouch(TOUCH_CANCEL, event.getX(), event.getY());
				}
				break;
			default:
				break;
			}
			return true;
		}

		// With the panel in the activity's window, SDL's view doesn't get the
		// keys and the gamepad.
		@Override
		public boolean dispatchKeyEvent(KeyEvent event) {
			return SDLActivity.handleKeyEvent(this, event.getKeyCode(), event, null) || super.dispatchKeyEvent(event);
		}

		@Override
		public boolean onGenericMotionEvent(MotionEvent event) {
			if (event.isFromSource(InputDevice.SOURCE_JOYSTICK)) {
				final OnGenericMotionListener listener = SDLActivity.getMotionListener();
				return listener.onGenericMotion(this, event);
			}
			return super.onGenericMotionEvent(event);
		}
	}
}
