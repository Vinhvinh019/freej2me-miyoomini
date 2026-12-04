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
package org.recompile.mobile;

import java.net.URI;
import java.net.URL;
import java.nio.file.FileSystem;
import java.nio.file.FileSystems;
import java.nio.file.Paths;
import java.io.InputStream;
import org.recompile.freej2me.CrashLogger;

import java.awt.event.KeyEvent;

import javax.microedition.lcdui.Display;
import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.Displayable;
import javax.microedition.lcdui.game.GameCanvas;
import javax.microedition.lcdui.Image;
import javax.microedition.m3g.Graphics3D;
import javax.microedition.lcdui.TextField;

import java.awt.image.BufferedImage;

/*

	Mobile Platform

*/

public class MobilePlatform {

	private PlatformImage lcd;
	private PlatformGraphics gc;
	public int lcdWidth;
	public int lcdHeight;

	public MIDletLoader loader;

	public Runnable painter;
	public final java.util.List<PlatformPlayer> players = new java.util.concurrent.CopyOnWriteArrayList<>();

	public String dataPath = "";
	public String rootPath = "";
	public String originalJarUrl = "";
	public String gameFileDir = ".";

	public volatile boolean isDestroyed = false;
	public final java.util.List<javax.microedition.shell.custom.Timer> timers = new java.util.concurrent.CopyOnWriteArrayList<>();
	public final java.util.List<Thread> activeThreads = new java.util.concurrent.CopyOnWriteArrayList<>();
	public ThreadGroup sessionThreadGroup;

	public static class TimeState {
		public final double speedMultiplier;
		public final long lastRealTime;
		public final long lastVirtualTime;
		public final long lastNanoReal;
		public final long lastNanoVirtual;

		public TimeState(double speedMultiplier, long lastRealTime, long lastVirtualTime, long lastNanoReal,
				long lastNanoVirtual) {
			this.speedMultiplier = speedMultiplier;
			this.lastRealTime = lastRealTime;
			this.lastVirtualTime = lastVirtualTime;
			this.lastNanoReal = lastNanoReal;
			this.lastNanoVirtual = lastNanoVirtual;
		}
	}

	public volatile TimeState timeState = new TimeState(
			1.2,
			System.currentTimeMillis(),
			System.currentTimeMillis(),
			System.nanoTime(),
			System.nanoTime());

	public synchronized void setSpeedMultiplier(double speed) {
		TimeState current = timeState;
		long nowReal = System.currentTimeMillis();
		long elapsedReal = nowReal - current.lastRealTime;
		long nowVirtual = current.lastVirtualTime + (long) (elapsedReal * current.speedMultiplier);

		long nowNanoReal = System.nanoTime();
		long elapsedNanoReal = nowNanoReal - current.lastNanoReal;
		long nowNanoVirtual = current.lastNanoVirtual + (long) (elapsedNanoReal * current.speedMultiplier);

		timeState = new TimeState(speed, nowReal, nowVirtual, nowNanoReal, nowNanoVirtual);
	}

	public double getSpeedMultiplier() {
		return timeState.speedMultiplier;
	}

	public org.recompile.freej2me.SDLConfig config;
	public String appName = "";
	public int dpadMode = 0; // 0: Directional keys, 1: Numpad 2, 4, 6, 8
	public int okKeyMode = 0; // 0: Middle Softkey, 1: Numpad 5
	public volatile boolean runInBackground = false; // Per-game background execution flag
	public volatile boolean frameThrottle = false; // Per-game 30ms frame-pacing throttle
	private long lastThrottleNs = 0L;

	public void registerTimer(javax.microedition.shell.custom.Timer timer) {
		if (isDestroyed) {
			try {
				timer.cancel();
			} catch (Throwable ignored) {}
			return;
		}
		timers.add(timer);
	}

	public void unregisterTimer(javax.microedition.shell.custom.Timer timer) {
		timers.remove(timer);
	}

	public void registerThread(Thread t) {
		if (isDestroyed) {
			try {
				t.interrupt();
			} catch (Throwable ignored) {}
			return;
		}
		activeThreads.add(t);
	}

	public void unregisterThread(Thread t) {
		activeThreads.remove(t);
	}

	public void destroyAllResources() {
		isDestroyed = true;

		// 1. Cancel all timers
		for (javax.microedition.shell.custom.Timer t : timers) {
			try {
				t.cancel();
			} catch (Throwable ignored) {}
		}
		timers.clear();

		// 2. Interrupt all active threads
		for (Thread t : activeThreads) {
			try {
				if (t != null && t.isAlive() && t != Thread.currentThread()) {
					t.interrupt();
				}
			} catch (Throwable ignored) {}
		}
		activeThreads.clear();

		// 3. Interrupt thread group if present
		if (sessionThreadGroup != null) {
			try {
				sessionThreadGroup.interrupt();
			} catch (Throwable ignored) {}
		}
	}

	private int keyState = 0;
	private int latchedKeyState = 0;

	private int[] keyStateArr = new int[6];
	private int s = 0;
	private int e = 0;

	private static int chr = -1;
	private static int numchr = -1;

	public boolean suppressKeyEvents = false;

	public MobilePlatform(int width, int height) {
		lcdWidth = width;
		lcdHeight = height;

		lcd = new PlatformImage(width, height);
		gc = lcd.getGraphics();

		// Mobile.setGraphics3D(Graphics3D.getInstance());

		painter = new Runnable() {
			public void run() {
				// Placeholder //
			}
		};
	}

	public void push(int state) {
		if ((e + 1) % 6 == s) {
			return;
		}

		keyStateArr[e] = state;
		e = (e + 1) % 6;

	}

	public int pop() {
		if (s == e) {
			return 0;
		}
		int state = keyStateArr[s];
		s = (s + 1) % 6;
		return state;

	}

	public void resizeLCD(int width, int height) {
		lcdWidth = width;
		lcdHeight = height;

		lcd = new PlatformImage(width, height);
		gc = lcd.getGraphics();
		if (org.recompile.freej2me.Anbu.instance != null) {
			org.recompile.freej2me.Anbu.instance.setLcdDimensions(width, height);
		}
	}

	public BufferedImage getLCD() {
		return lcd.getCanvas();
	}

	public void setPainter(Runnable r) {
		painter = r;
		if (r != null) {
			Mobile.globalPainter = r;
		}
	}

	public void keyPressed(final int keycode) {
		Display dispCheck = Mobile.getActiveDisplay();
		Displayable curDisp = (dispCheck != null) ? dispCheck.getCurrent() : null;
		if (curDisp instanceof javax.microedition.lcdui.Form) {
			TextField tf = ((javax.microedition.lcdui.Form) curDisp).getFocusedTextField();
			if (tf != null) {
				if (keycode == Mobile.KEY_NUM6 || keycode == Mobile.NOKIA_RIGHT) {
					chr = (chr + 1) % 26;
					tf.replace((char) (chr + 0x61));
				} else if (keycode == Mobile.KEY_NUM4 || keycode == Mobile.NOKIA_LEFT) {
					chr = (chr + 25) % 26;
					tf.replace((char) (chr + 0x61));
				} else if (keycode == Mobile.KEY_NUM3) {
					numchr = (numchr + 1) % 10;
					tf.replace((char) (numchr + 0x30));
				} else if (keycode == Mobile.KEY_NUM1) {
					numchr = (numchr + 9) % 10;
					tf.replace((char) (numchr + 0x30));
				} else if (keycode == Mobile.KEY_STAR) {
					tf.delete();
				} else if (keycode == Mobile.KEY_POUND) {
					tf.append((char) (chr + 0x61));
				}
			}
		}

		updateKeyState(keycode, 1);
		if (!suppressKeyEvents) {
			Display disp = Mobile.getActiveDisplay();
			if (disp != null) {
				disp.callSerially(new Runnable() {
					public void run() {
						Display disp = Mobile.getActiveDisplay();
						if (disp != null) {
							Displayable cur = disp.getCurrent();
							if (cur != null) {
								cur.keyPressed(keycode);
							}
						}
					}
				});
			}
		}
	}

	public void keyReleased(final int keycode) {
		updateKeyState(keycode, 0);
		if (!suppressKeyEvents) {
			Display disp = Mobile.getActiveDisplay();
			if (disp != null) {
				disp.callSerially(new Runnable() {
					public void run() {
						Display disp = Mobile.getActiveDisplay();
						if (disp != null) {
							Displayable cur = disp.getCurrent();
							if (cur != null) {
								cur.keyReleased(keycode);
							}
						}
					}
				});
			}
		}
	}

	public void keyRepeated(final int keycode) {
		// updateKeyState(keycode, 1);
		if (!suppressKeyEvents) {
			Display disp = Mobile.getActiveDisplay();
			if (disp != null) {
				disp.callSerially(new Runnable() {
					public void run() {
						Display disp = Mobile.getActiveDisplay();
						if (disp != null) {
							Displayable cur = disp.getCurrent();
							if (cur != null) {
								cur.keyRepeated(keycode);
							}
						}
					}
				});
			}
		}
	}

	public void pointerDragged(final int x, final int y) {
		Display disp = Mobile.getActiveDisplay();
		if (disp != null) {
			disp.callSerially(new Runnable() {
				public void run() {
					Display d = Mobile.getActiveDisplay();
					if (d != null && d.getCurrent() != null) {
						d.getCurrent().pointerDragged(x, y);
					}
				}
			});
		}
	}

	public void pointerPressed(final int x, final int y) {
		Display disp = Mobile.getActiveDisplay();
		if (disp != null) {
			disp.callSerially(new Runnable() {
				public void run() {
					Display d = Mobile.getActiveDisplay();
					if (d != null && d.getCurrent() != null) {
						d.getCurrent().pointerPressed(x, y);
					}
				}
			});
		}
	}

	public void pointerReleased(final int x, final int y) {
		Display disp = Mobile.getActiveDisplay();
		if (disp != null) {
			disp.callSerially(new Runnable() {
				public void run() {
					Display d = Mobile.getActiveDisplay();
					if (d != null && d.getCurrent() != null) {
						d.getCurrent().pointerReleased(x, y);
					}
				}
			});
		}
	}

	public int getKeyState() {
		// System.out.println("keyState:" + keyState);

		int ks = 0;

		synchronized (this) {
			ks = keyState | latchedKeyState;
			latchedKeyState = 0;
		}

		return ks;
	}

	private void updateKeyState(int key, int val) {
		/*
		 * // 获取当前线程对象
		 * Thread currentThread = Thread.currentThread();
		 * 
		 * // 获取当前线程的ID
		 * long threadId = currentThread.getId();
		 * 
		 * // 打印线程ID
		 * System.out.println("更新keystate线程的ID是：" + threadId);
		 */

		int mask = 0;
		switch (key) {
			case Mobile.KEY_NUM2:
				mask = GameCanvas.UP_PRESSED;
				break;
			case Mobile.KEY_NUM4:
				mask = GameCanvas.LEFT_PRESSED;
				break;
			case Mobile.KEY_NUM6:
				mask = GameCanvas.RIGHT_PRESSED;
				break;
			case Mobile.KEY_NUM8:
				mask = GameCanvas.DOWN_PRESSED;
				break;
			case Mobile.KEY_NUM5:
			case Mobile.NOKIA_SOFT3:
				mask = GameCanvas.FIRE_PRESSED;
				break;
			// case Mobile.KEY_NUM1: mask = GameCanvas.GAME_A_PRESSED; break;
			case Mobile.KEY_NUM7:
				mask = GameCanvas.GAME_A_PRESSED;
				break;
			// case Mobile.KEY_NUM3: mask = GameCanvas.GAME_B_PRESSED; break;
			case Mobile.KEY_NUM9:
				mask = GameCanvas.GAME_B_PRESSED;
				break;
			// case Mobile.KEY_NUM7: mask = GameCanvas.GAME_C_PRESSED; break;
			case Mobile.KEY_STAR:
				mask = GameCanvas.GAME_C_PRESSED;
				break;
			// case Mobile.KEY_NUM9: mask = GameCanvas.GAME_D_PRESSED; break;
			case Mobile.KEY_POUND:
				mask = GameCanvas.GAME_D_PRESSED;
				break;
			case Mobile.NOKIA_UP:
				mask = GameCanvas.UP_PRESSED;
				break;
			case Mobile.NOKIA_LEFT:
				mask = GameCanvas.LEFT_PRESSED;
				break;
			case Mobile.NOKIA_RIGHT:
				mask = GameCanvas.RIGHT_PRESSED;
				break;
			case Mobile.NOKIA_DOWN:
				mask = GameCanvas.DOWN_PRESSED;
				break;
		}

		if (mask == 0) {
			return;
		}

		synchronized (this) {
			if (val == 1) {
				keyState |= mask;
				latchedKeyState |= mask;
			} else {
				keyState &= ~mask;
			}
		}

		/*
		 * keyState ^= mask;
		 * if(val==1) { keyState |= mask; }
		 */
	}

	private int convertGameKeyCode(int keyCode) {
		switch (keyCode) {
			case Mobile.NOKIA_LEFT:
			case Mobile.KEY_NUM4:
				return GameCanvas.LEFT_PRESSED;
			case Mobile.NOKIA_UP:
			case Mobile.KEY_NUM2:
				return GameCanvas.UP_PRESSED;
			case Mobile.NOKIA_RIGHT:
			case Mobile.KEY_NUM6:
				return GameCanvas.RIGHT_PRESSED;
			case Mobile.NOKIA_DOWN:
			case Mobile.KEY_NUM8:
				return GameCanvas.DOWN_PRESSED;
			case Mobile.NOKIA_SOFT3:
			case Mobile.KEY_NUM5:
				return GameCanvas.FIRE_PRESSED;
			case Mobile.KEY_NUM7:
				return GameCanvas.GAME_A_PRESSED;
			case Mobile.KEY_NUM9:
				return GameCanvas.GAME_B_PRESSED;
			case Mobile.KEY_STAR:
				return GameCanvas.GAME_C_PRESSED;
			case Mobile.KEY_POUND:
				return GameCanvas.GAME_D_PRESSED;
			default:
				return 0;
		}
	}

	/*
	 ******** Jar Loading ********
	 */

	public boolean loadJar(String jarurl) {
		try {
			this.originalJarUrl = new java.io.File(jarurl).getAbsolutePath();
			System.out.println("Loading Jar url: " + jarurl);
			URL jar;
			if (jarurl.startsWith("http://") || jarurl.startsWith("https://") || jarurl.startsWith("file:")) {
				jar = new URL(jarurl);
			} else {
				java.io.File file = new java.io.File(jarurl).getAbsoluteFile();
				jar = file.toURI().toURL();
			}

			System.out.println("[jar file url] " + jar);

			String appname = "";
			java.io.File jarFile = new java.io.File(jarurl).getAbsoluteFile();
			java.io.File parentDir = jarFile.getParentFile();
			String path = parentDir != null ? parentDir.getAbsolutePath() : ".";
			if (!path.endsWith("/") && !path.endsWith("\\")) {
				path += "/";
			}
			path = path.replace('\\', '/');

			String filename = jarFile.getName();
			if (filename.toLowerCase().endsWith(".jar")) {
				appname = filename.substring(0, filename.length() - 4);
			} else {
				appname = filename;
			}
			System.out.println("jar file name:" + appname);

			javax.microedition.midlet.MIDlet.gameFileDir = path;
			this.gameFileDir = path;
			this.rootPath = path;
			System.err.println("set gameFileDir & rootPath: " + path);
			this.appName = appname;
			if (this.config == null) {
				this.config = new org.recompile.freej2me.SDLConfig();
				this.config.init(appname);
			}
			try {
				int confW = Integer.parseInt(this.config.settings.getOrDefault("width", String.valueOf(this.lcdWidth)));
				int confH = Integer.parseInt(this.config.settings.getOrDefault("height", String.valueOf(this.lcdHeight)));
				if (confW > 0 && confH > 0 && (confW != this.lcdWidth || confH != this.lcdHeight)) {
					resizeLCD(confW, confH);
				}
			} catch (Throwable ignored) {}
			double initialSpeed = 1.2;
			try {
				initialSpeed = Double.parseDouble(this.config.settings.getOrDefault("speedMultiplier", "1.2"));
				this.dpadMode = Integer.parseInt(this.config.settings.getOrDefault("dpadMode", "0"));
				this.okKeyMode = Integer.parseInt(this.config.settings.getOrDefault("okKeyMode", "0"));
				this.runInBackground = Boolean.parseBoolean(this.config.settings.getOrDefault("runInBackground", "false"));
				this.frameThrottle = Boolean.parseBoolean(this.config.settings.getOrDefault("frameThrottle", "false"));
			} catch (Throwable ignored) {}
			setSpeedMultiplier(initialSpeed);

			loader = new MIDletLoader(new URL[] { jar }, jarurl, appname);
			// Save box art PNG and temp BMP for menu icons
			try {
				org.recompile.freej2me.Anbu.checkAndSaveMIDletIcon(jarurl, loader);
			} catch (Throwable t) {
				System.err.println("Failed to run checkAndSaveMIDletIcon: " + t.getMessage());
			}
			return true;
		} catch (Exception e) {
			System.out.println(e.getMessage());
			e.printStackTrace();
			CrashLogger.log("MobilePlatform loadJar", "Failed to load JAR file: " + jarurl, e);
			return false;
		}

	}

	public boolean runJar() {
		try {
			loader.start();
			return true;
		} catch (Throwable e) {
			System.out.println("Error Running Jar");
			e.printStackTrace();
			CrashLogger.log("MobilePlatform runJar", "Failed to start/run MIDlet loader for JAR: " + originalJarUrl, e);
			return false;
		}
	}

	public void pauseAudio() {
		for (PlatformPlayer p : players) {
			if (p.getState() == javax.microedition.media.Player.STARTED) {
				try {
					p.pauseUnderlyingPlayer();
				} catch (Exception e) {
					// ignore
				}
			}
		}
	}

	public void resumeAudio() {
		for (PlatformPlayer p : players) {
			if (p.getState() == javax.microedition.media.Player.STARTED) {
				try {
					p.resumeUnderlyingPlayer();
				} catch (Exception e) {
					// ignore
				}
			}
		}
	}

	public void clearKeyStates() {
		synchronized (this) {
			keyState = 0;
			latchedKeyState = 0;
			java.util.Arrays.fill(keyStateArr, 0);
			s = 0;
			e = 0;
		}
	}

	/*
	 ********* Graphics ********
	 */

	/*
	 * ******** Auto Content-Rate Pacing ********
	 * Many J2ME engines (e.g. Pipy vs Boba) run fixed-step logic at N ticks/s via an
	 * adaptive delay controller, but repaint far more often. When repaint period is
	 * coarse relative to the logic period, ticks jitter (25ms <-> 50ms). We detect the
	 * real content-change rate (frames whose pixels actually differ) and, when it is
	 * stable and clearly lower than the repaint rate, pace repaint() to that rate so
	 * every repaint carries exactly one logic tick -> perfectly even motion.
	 */
	private volatile long autoPaceNs = 0L;
	private int acLastHash = 0;
	private boolean acHasHash = false;
	private long acWinStartNs = 0L;
	private int acFrames = 0;
	private int acChanges = 0;
	private double acPrevRate = 0.0;
	private double acRateSum = 0.0;
	private int acStable = 0;
	private int acHighRatioWins = 0;
	private boolean acGaveUp = false;
	private double acSpeed = -1.0;
	private boolean acThrottle = false;
	private static final double[] AC_SNAP_RATES = { 10.0, 12.0, 12.5, 15.0, 50.0 / 3.0, 20.0, 24.0, 25.0, 30.0 };

	public void resetAutoPacing() {
		autoPaceNs = 0L;
		acHasHash = false;
		acWinStartNs = 0L;
		acFrames = 0;
		acChanges = 0;
		acPrevRate = 0.0;
		acRateSum = 0.0;
		acStable = 0;
		acHighRatioWins = 0;
		acGaveUp = false;
	}

	public long getAutoPaceNs() {
		return autoPaceNs;
	}

	private int computeFrameHash() {
		if (Gpu2dCommandBuffer.hasPendingFrame()) {
			return Gpu2dCommandBuffer.pendingCrc();
		}
		BufferedImage img = getLCD();
		if (img == null) return 0;
		java.awt.image.DataBuffer db = img.getRaster().getDataBuffer();
		if (db instanceof java.awt.image.DataBufferInt) {
			int[] px = ((java.awt.image.DataBufferInt) db).getData();
			int h = 1;
			for (int i = 0; i < px.length; i++) {
				h = 31 * h + px[i];
			}
			return h;
		}
		return 0;
	}

	private void autoPaceSample() {
		double sp = getSpeedMultiplier();
		if (sp != acSpeed || frameThrottle != acThrottle) {
			acSpeed = sp;
			acThrottle = frameThrottle;
			resetAutoPacing();
		}
		if (frameThrottle || autoPaceNs > 0L || acGaveUp) {
			return;
		}
		int h = computeFrameHash();
		long now = System.nanoTime();
		if (acWinStartNs == 0L) {
			acWinStartNs = now;
		}
		acFrames++;
		if (!acHasHash || h != acLastHash) {
			acChanges++;
		}
		acLastHash = h;
		acHasHash = true;

		long elapsed = now - acWinStartNs;
		if (elapsed < 1_000_000_000L) {
			return;
		}
		double secs = elapsed / 1e9;
		double rate = acChanges / secs;
		double ratio = acFrames > 0 ? (double) acChanges / acFrames : 1.0;
		acWinStartNs = now;
		acFrames = 0;
		acChanges = 0;

		if (ratio > 0.9) {
			// Every repaint shows new content: game is already paced by itself.
			acStable = 0;
			acRateSum = 0.0;
			if (++acHighRatioWins >= 20) {
				acGaveUp = true;
			}
			acPrevRate = rate;
			return;
		}
		acHighRatioWins = 0;

		boolean candidate = rate >= 8.0 && rate <= 40.0 && ratio >= 0.15 && ratio <= 0.85;
		if (candidate && acPrevRate > 0.0 && Math.abs(rate - acPrevRate) <= acPrevRate * 0.05) {
			acStable++;
			acRateSum += rate;
		} else {
			acStable = candidate ? 1 : 0;
			acRateSum = candidate ? rate : 0.0;
		}
		acPrevRate = rate;

		if (acStable >= 3) {
			double avg = acRateSum / acStable;
			double lockRate = avg;
			for (double c : AC_SNAP_RATES) {
				if (Math.abs(avg - c) <= c * 0.04) {
					lockRate = c;
					break;
				}
			}
			autoPaceNs = (long) (1e9 / lockRate);
			System.err.println(String.format("[AutoPace] Content %.1f fps (repaint ratio %.2f) -> pacing repaint at %.2f ms",
					avg, ratio, autoPaceNs / 1e6));
		}
	}

	private void applyFrameThrottle() {
		if (isDestroyed) {
			lastThrottleNs = 0L;
			return;
		}
		double speed = Math.max(0.1, getSpeedMultiplier());
		// Default 60Hz LCD VSync ceiling (16.67ms) keeps adaptive-FPS J2ME engines stable
		// with 0ms overhead for games <= 60 FPS; per-game frameThrottle uses 30ms (~33 FPS).
		// Auto content-rate pacing (measured at current speed) overrides the 60Hz ceiling.
		double baseNs = frameThrottle ? 30_000_000.0 : 16_666_667.0;
		long targetNs = (long) (baseNs / speed);
		long ap = autoPaceNs;
		if (!frameThrottle && ap > targetNs) {
			targetNs = ap;
		}
		long now = System.nanoTime();
		if (lastThrottleNs != 0L) {
			long remainNs = targetNs - (now - lastThrottleNs);
			if (remainNs > 500_000L) {
				try {
					Thread.sleep(remainNs / 1_000_000L, (int) (remainNs % 1_000_000L));
				} catch (InterruptedException e) {
					Thread.currentThread().interrupt();
				}
				now = System.nanoTime();
			}
		}
		lastThrottleNs = now;
	}

	public void flushGraphics(Image img, int x, int y, int width, int height) {
		gc.flushGraphics(img, x, y, width, height);

		if (this == Mobile.getActivePlatform()) {
			autoPaceSample();
			painter.run();
			applyFrameThrottle();
		} else {
			try {
				Thread.sleep(50);
			} catch (InterruptedException e) {
				Thread.currentThread().interrupt();
			}
		}

		// System.gc();
	}

	public void repaint(Image img, int x, int y, int width, int height) {
		gc.flushGraphics(img, x, y, width, height);

		if (this == Mobile.getActivePlatform()) {
			autoPaceSample();
			painter.run();
			applyFrameThrottle();
		} else {
			try {
				Thread.sleep(50);
			} catch (InterruptedException e) {
				Thread.currentThread().interrupt();
			}
		}

		// System.gc();
	}

}
