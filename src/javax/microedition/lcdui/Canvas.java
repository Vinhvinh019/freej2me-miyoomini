/*
	This file is part of FreeJ2ME.

	FreeJ2ME is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	FreeJ2ME is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with FreeJ2ME.  If not, see http://www.gnu.org/licenses/
*/
package javax.microedition.lcdui;

import org.recompile.mobile.Mobile;
import org.recompile.mobile.PlatformImage;
import org.recompile.mobile.PlatformGraphics;

public abstract class Canvas extends Displayable {
	public static final int UP = 1;
	public static final int LEFT = 2;
	public static final int RIGHT = 5;
	public static final int DOWN = 6;
	public static final int FIRE = 8;

	public static final int GAME_A = 9;
	public static final int GAME_B = 10;
	public static final int GAME_C = 11;
	public static final int GAME_D = 12;

	public static final int KEY_NUM0 = 48;
	public static final int KEY_NUM1 = 49;
	public static final int KEY_NUM2 = 50;
	public static final int KEY_NUM3 = 51;
	public static final int KEY_NUM4 = 52;
	public static final int KEY_NUM5 = 53;
	public static final int KEY_NUM6 = 54;
	public static final int KEY_NUM7 = 55;
	public static final int KEY_NUM8 = 56;
	public static final int KEY_NUM9 = 57;
	public static final int KEY_STAR = 42;
	public static final int KEY_POUND = 35;

	protected Canvas() {
		width = Mobile.getPlatform().lcdWidth;
		height = Mobile.getPlatform().lcdHeight;

		System.out.println("Create Canvas:" + width + ", " + height);

		platformImage = new PlatformImage(width, height);
	}

	public int getGameAction(int keyCode) {
		switch (keyCode) {
			case Mobile.KEY_NUM2:
				return UP;
			case Mobile.KEY_NUM8:
				return DOWN;
			case Mobile.KEY_NUM4:
				return LEFT;
			case Mobile.KEY_NUM6:
				return RIGHT;
			case Mobile.KEY_NUM5:
				return FIRE;

			case Mobile.KEY_NUM7:
				return GAME_A;
			case Mobile.KEY_NUM9:
				return GAME_B;
			case Mobile.KEY_STAR:
				return GAME_C;
			case Mobile.KEY_POUND:
				return GAME_D;
			case Mobile.NOKIA_UP:
				return UP;
			case Mobile.NOKIA_DOWN:
				return DOWN;
			case Mobile.NOKIA_LEFT:
				return LEFT;
			case Mobile.NOKIA_RIGHT:
				return RIGHT;
			case Mobile.NOKIA_SOFT3:
				return FIRE;
		}
		return 0;
	}

	public int getKeyCode(int gameAction) {
		switch (gameAction) {
			// case Mobile.GAME_UP: return Mobile.KEY_NUM2;
			// case Mobile.GAME_DOWN: return Mobile.KEY_NUM8;
			// case Mobile.GAME_LEFT: return Mobile.KEY_NUM4;
			// case Mobile.GAME_RIGHT: return Mobile.KEY_NUM6;
			// case Mobile.GAME_FIRE: return Mobile.KEY_NUM5;
			case Mobile.GAME_UP:
				return Mobile.NOKIA_UP;
			case Mobile.GAME_DOWN:
				return Mobile.NOKIA_DOWN;
			case Mobile.GAME_LEFT:
				return Mobile.NOKIA_LEFT;
			case Mobile.GAME_RIGHT:
				return Mobile.NOKIA_RIGHT;
			case Mobile.GAME_FIRE:
				return Mobile.NOKIA_SOFT3;
			case Mobile.GAME_A:
				return Mobile.KEY_NUM7;
			case Mobile.GAME_B:
				return Mobile.KEY_NUM9;
			case Mobile.GAME_C:
				return Mobile.KEY_STAR;
			case Mobile.GAME_D:
				return Mobile.KEY_POUND;
		}
		return Mobile.NOKIA_SOFT3;
	}

	public String getKeyName(int keyCode) {
		switch (keyCode) {
			case Mobile.NOKIA_UP: // -1
				return "UP";
			case Mobile.NOKIA_DOWN: // -2
				return "DOWN";
			case Mobile.NOKIA_LEFT: // -3
				return "LEFT";
			case Mobile.NOKIA_RIGHT: // -4
				return "RIGHT";
			case Mobile.NOKIA_SOFT3: // -5
				return "SELECT";
			case Mobile.NOKIA_SOFT1: // -6
				return "SOFT1";
			case Mobile.NOKIA_SOFT2: // -7
				return "SOFT2";
			case 1:
				return "UP";
			case 2:
				return "DOWN";
			case 5:
				return "LEFT";
			case 6:
				return "RIGHT";
			case 8:
				return "FIRE";
			case 9:
				return "A";
			case 10:
				return "B";
			case 11:
				return "C";
			case 12:
				return "D";
			case 48:
				return "0";
			case 49:
				return "1";
			case 50:
				return "2";
			case 51:
				return "3";
			case 52:
				return "4";
			case 53:
				return "5";
			case 54:
				return "6";
			case 55:
				return "7";
			case 56:
				return "8";
			case 57:
				return "9";
			case 42:
				return "*";
			case 35:
				return "#";
		}
		if (keyCode < 0) {
			return "SOFTKEY";
		}
		return String.valueOf((char) keyCode);
	}

	public boolean hasPointerEvents() {
		return false;
	}

	public boolean hasPointerMotionEvents() {
		return false;
	}

	public boolean hasRepeatEvents() {
		return true;
	}

	public void hideNotify() {
	}

	public boolean isDoubleBuffered() {
		return true;
	}

	public void keyPressed(int keyCode) {
	}

	public void keyReleased(int keyCode) {
	}

	public void keyRepeated(int keyCode) {
	}

	protected abstract void paint(Graphics g);

	public void pointerDragged(int x, int y) {
	}

	public void pointerPressed(int x, int y) {
	}

	public void pointerReleased(int x, int y) {
	}

	private Thread paintingThread = null;
	private final Object stateLock = new Object();
	private volatile boolean repaintPending = false;
	private volatile boolean repaintFullPending = false;
	private volatile boolean recursiveRepaintScheduled = false;

	public void repaint() {
		repaintFullPending = true;
		triggerRepaint(0, 0, width, height);
	}

	public void repaint(int x, int y, int width, int height) {
		triggerRepaint(x, y, width, height);
	}

	private void triggerRepaint(final int x, final int y, final int w, final int h) {
		synchronized (stateLock) {
			if (paintingThread == Thread.currentThread()) {
				if (!recursiveRepaintScheduled) {
					recursiveRepaintScheduled = true;
					Display disp = Mobile.getDisplay();
					if (disp != null) {
						disp.callSerially(new RepaintRunnable(this, x, y, w, h, true));
					} else {
						repaintPending = true;
					}
				}
				return;
			}
			if (paintingThread != null) {
				repaintPending = true;
				return;
			}
			paintingThread = Thread.currentThread();
		}

		try {
			int cx = x, cy = y, cw = w, ch = h;
			PlatformGraphics graphics = platformImage.getGraphics();
			graphics.reset();
			paint(graphics);

			if (Mobile.getActiveDisplay() != null && Mobile.getActiveDisplay().getCurrent() == this) {
				if (repaintFullPending) {
					repaintFullPending = false;
					cx = 0;
					cy = 0;
					cw = width;
					ch = height;
				}
				if (cx < 0) {
					cw += cx;
					cx = 0;
				}
				if (cy < 0) {
					ch += cy;
					cy = 0;
				}
				if (cx + cw > platformImage.width)
					cw = platformImage.width - cx;
				if (cy + ch > platformImage.height)
					ch = platformImage.height - cy;

				if (cw > 0 && ch > 0 && Mobile.getPlatform() != null) {
					Mobile.getPlatform().repaint(platformImage, cx, cy, cw, ch);
				}
			}
		} catch (Throwable e) {
			System.out.print("Canvas repaint(): " + e.getMessage());
			e.printStackTrace();
		} finally {
			boolean shouldRepaint = false;
			synchronized (stateLock) {
				paintingThread = null;
				stateLock.notifyAll();
				if (repaintPending) {
					repaintPending = false;
					shouldRepaint = true;
				}
			}
			if (shouldRepaint) {
				Display disp = Mobile.getDisplay();
				if (disp != null) {
					disp.callSerially(new RepaintRunnable(this, x, y, w, h, false));
				} else {
					repaint(x, y, w, h);
				}
			}
		}
	}

	public void serviceRepaints() {
		if (Thread.currentThread() == Display.eventThread) {
			return;
		}
		synchronized (stateLock) {
			if (paintingThread == Thread.currentThread()) {
				return;
			}
			if (repaintPending || paintingThread != null) {
				try {
					stateLock.wait(50);
				} catch (InterruptedException e) {
					Thread.currentThread().interrupt();
				}
			}
		}
	}

	public void setFullScreenMode(boolean mode) {
		// System.out.print("Set Canvas Full Screen Mode ");
		fullScreen = mode;
		if (fullScreen) {
			width = Mobile.getPlatform().lcdWidth;
			height = Mobile.getPlatform().lcdHeight;
		}
	}

	public void showNotify() {
	}

	protected void sizeChanged(int w, int h) {
		width = w;
		height = h;
	}

	public void notifySetCurrent() {
		repaint();
	}

	static class RepaintRunnable implements Runnable {
		final Canvas canvas;
		int x, y, w, h;
		private final boolean isRecursive;

		public RepaintRunnable(Canvas canvas, int x, int y, int w, int h, boolean isRecursive) {
			this.canvas = canvas;
			this.x = x;
			this.y = y;
			this.w = w;
			this.h = h;
			this.isRecursive = isRecursive;
		}

		public void run() {
			if (isRecursive) {
				synchronized (canvas.stateLock) {
					canvas.recursiveRepaintScheduled = false;
				}
			}
			canvas.triggerRepaint(x, y, w, h);
		}

		public void merge(RepaintRunnable other) {
			int nx = Math.min(this.x, other.x);
			int ny = Math.min(this.y, other.y);
			int nw = Math.max(this.x + this.w, other.x + other.w) - nx;
			int nh = Math.max(this.y + this.h, other.y + other.h) - ny;
			this.x = nx;
			this.y = ny;
			this.w = nw;
			this.h = nh;
		}

		@Override
		public boolean equals(Object obj) {
			if (obj instanceof RepaintRunnable) {
				return ((RepaintRunnable) obj).canvas == this.canvas;
			}
			return false;
		}

		@Override
		public int hashCode() {
			return canvas.hashCode();
		}
	}

}
