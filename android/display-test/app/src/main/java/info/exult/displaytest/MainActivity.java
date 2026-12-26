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

package info.exult.displaytest;

import android.app.Activity;
import android.app.Presentation;
import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Point;
import android.hardware.display.DisplayManager;
import android.os.Bundle;
import android.util.Log;
import android.view.Display;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.View;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowManager;

/**
 * Checks what Exult needs from a device with two screens, without Exult: lists
 * the displays, shows different things on two of them, and shows where touches
 * and keys arrive.
 */
public final class MainActivity extends Activity implements DisplayManager.DisplayListener {
	private static final String TAG = "exult-display-test";

	private DisplayManager mDisplays;
	private TestView       mMain;
	private Presentation   mSecond;
	private TestView       mSecondView;

	@Override
	protected void onCreate(Bundle savedInstanceState) {
		super.onCreate(savedInstanceState);
		mDisplays = (DisplayManager)getSystemService(Context.DISPLAY_SERVICE);
		mMain     = new TestView(this, "Main screen (the game)", Color.rgb(0, 70, 0));
		setContentView(mMain);
	}

	@Override
	protected void onStart() {
		super.onStart();
		mDisplays.registerDisplayListener(this, null);
		update();
	}

	@Override
	protected void onStop() {
		mDisplays.unregisterDisplayListener(this);
		closeSecond();
		super.onStop();
	}

	@Override
	public void onDisplayAdded(int id) {
		log("display " + id + " added");
		update();
	}

	@Override
	public void onDisplayRemoved(int id) {
		log("display " + id + " removed");
		update();
	}

	@Override
	public void onDisplayChanged(int id) {
		update();
	}

	private void log(String message) {
		Log.i(TAG, message);
		mMain.setEvent(message);
	}

	private void closeSecond() {
		if (mSecond != null) {
			mSecond.dismiss();
			mSecond     = null;
			mSecondView = null;
		}
	}

	private void update() {
		final int           own    = getWindowManager().getDefaultDisplay().getDisplayId();
		final StringBuilder info   = new StringBuilder();
		Display             second = null;
		for (Display display : mDisplays.getDisplays()) {
			final boolean usable = (display.getFlags() & Display.FLAG_PRESENTATION) != 0 && display.getDisplayId() != own;
			info.append(describe(display))
					.append(display.getDisplayId() == own ? "  <- this one" : "")
					.append(usable ? "  <- usable as second screen" : "")
					.append('\n');
			if (usable && second == null) {
				second = display;
			}
		}
		mMain.setInfo(info.toString());
		if (mSecond != null && (second == null || second.getDisplayId() != mSecond.getDisplay().getDisplayId())) {
			closeSecond();
		}
		if (second != null && mSecond == null) {
			openSecond(second);
		}
		Log.i(TAG, info.toString());
	}

	private static String describe(Display display) {
		final Point size = new Point();
		display.getRealSize(size);
		return "Display " + display.getDisplayId() + " \"" + display.getName() + "\": " + size.x + " x " + size.y + ", rotation "
				+ display.getRotation() + ", " + Math.round(display.getRefreshRate()) + " Hz, flags 0x"
				+ Integer.toHexString(display.getFlags());
	}

	private void openSecond(Display display) {
		final Presentation window = new Presentation(this, display);
		mSecondView               = new TestView(this, "Second screen (the panel)", Color.rgb(80, 40, 0));
		mSecondView.setInfo(describe(display));
		window.getWindow().addFlags(
				WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL);
		window.getWindow().setLayout(WindowManager.LayoutParams.MATCH_PARENT, WindowManager.LayoutParams.MATCH_PARENT);
		window.requestWindowFeature(Window.FEATURE_NO_TITLE);
		window.setContentView(mSecondView);
		window.setCancelable(false);
		window.setOnDismissListener(dialog -> {
			if (mSecond == window) {
				log("Android closed the second window");
				mSecond     = null;
				mSecondView = null;
			}
		});
		try {
			window.show();
			mSecond = window;
			log("second window is open");
		} catch (WindowManager.InvalidDisplayException e) {
			mSecondView = null;
			log("can't open a window there: " + e.getMessage());
		}
	}

	@Override
	public void onWindowFocusChanged(boolean hasFocus) {
		super.onWindowFocusChanged(hasFocus);
		Log.i(TAG, "main window has focus: " + hasFocus);
		mMain.setFocus(hasFocus);
	}

	@Override
	public boolean dispatchKeyEvent(KeyEvent event) {
		if (event.getAction() == KeyEvent.ACTION_DOWN) {
			Log.i(TAG, "key " + KeyEvent.keyCodeToString(event.getKeyCode()));
			mMain.setKey(KeyEvent.keyCodeToString(event.getKeyCode()));
		}
		return super.dispatchKeyEvent(event);
	}

	@Override
	public boolean dispatchGenericMotionEvent(MotionEvent event) {
		mMain.setKey("stick " + event.getAxisValue(MotionEvent.AXIS_X) + " " + event.getAxisValue(MotionEvent.AXIS_Y));
		return super.dispatchGenericMotionEvent(event);
	}

	private static final class TestView extends View {
		private final Paint  mPaint = new Paint(Paint.ANTI_ALIAS_FLAG);
		private final String mTitle;
		private final int    mColor;
		private String       mInfo  = "";
		private String       mEvent = "";
		private String       mKey   = "none yet";
		private String       mBars  = "none";
		private boolean      mFocus;
		private float        mX = -1;
		private float        mY = -1;

		TestView(Context context, String title, int color) {
			super(context);
			mTitle = title;
			mColor = color;
		}

		void setInfo(String info) {
			mInfo = info;
			invalidate();
		}

		void setEvent(String event) {
			mEvent = event;
			invalidate();
		}

		void setKey(String key) {
			mKey = key;
			invalidate();
		}

		void setFocus(boolean focus) {
			mFocus = focus;
			invalidate();
		}

		@Override
		public WindowInsets onApplyWindowInsets(WindowInsets insets) {
			mBars = insets.getSystemWindowInsetLeft() + ", " + insets.getSystemWindowInsetTop() + ", "
					+ insets.getSystemWindowInsetRight() + ", " + insets.getSystemWindowInsetBottom();
			Log.i(TAG, mTitle + ": covered by system bars: " + mBars);
			invalidate();
			return insets;
		}

		@Override
		public boolean onTouchEvent(MotionEvent event) {
			mX = event.getX();
			mY = event.getY();
			if (event.getActionMasked() == MotionEvent.ACTION_DOWN) {
				Log.i(TAG, mTitle + ": touch at " + mX + ", " + mY);
			}
			invalidate();
			return true;
		}

		@Override
		protected void onDraw(Canvas canvas) {
			canvas.drawColor(mColor);
			final float size = getHeight() / 32f;
			mPaint.setColor(Color.WHITE);
			mPaint.setStyle(Paint.Style.STROKE);
			mPaint.setStrokeWidth(4);
			// If all of this frame is visible, nothing covers the screen.
			canvas.drawRect(4, 4, getWidth() - 4, getHeight() - 4, mPaint);
			mPaint.setStyle(Paint.Style.FILL);
			mPaint.setTextSize(size);
			final String text = mTitle + "\nView: " + getWidth() + " x " + getHeight() + "\nCovered by system bars "
								+ "(left, top, right, bottom): " + mBars + "\n" + mInfo
								+ "\nLast touch: " + (mX < 0 ? "none yet" : Math.round(mX) + ", " + Math.round(mY))
								+ "\nLast key: " + mKey + "\nHas focus: " + mFocus + "\n" + mEvent;
			float y = 2 * size;
			for (String line : text.split("\n")) {
				canvas.drawText(line, size, y, mPaint);
				y += 1.4f * size;
			}
			if (mX >= 0) {
				mPaint.setColor(Color.YELLOW);
				canvas.drawLine(mX, 0, mX, getHeight(), mPaint);
				canvas.drawLine(0, mY, getWidth(), mY, mPaint);
			}
		}
	}
}
