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

import java.io.InputStream;
import org.recompile.freej2me.CrashLogger;

import javax.microedition.lcdui.Display;
import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.TextField;
import javax.microedition.m3g.Graphics3D;

/*

	Mobile

	Provides MobilePlatform access to mobile app

*/

public class Mobile {
	private static MobilePlatform platform;

	private static Display display;

	private static TextField tf = null;

	// private static Graphics3D graphics3d;

	/*
	 * public static boolean quiet = false;
	 * 
	 * public static boolean nokia = false;
	 * 
	 * public static boolean siemens = false;
	 * 
	 * public static boolean motorola = false;
	 * 
	 */

	public static boolean sound = true;
	public static boolean runInBackground = false;
	public static boolean systemMenuOpen = false;
	public static volatile boolean isRestartingSession = false;
	public static final InheritableThreadLocal<MobilePlatform> threadPlatform = new InheritableThreadLocal<>();
	public static final InheritableThreadLocal<Display> threadDisplay = new InheritableThreadLocal<>();

	// Standard keycodes
	public static final int KEY_NUM0 = Canvas.KEY_NUM0; // 48
	public static final int KEY_NUM1 = Canvas.KEY_NUM1; // 49
	public static final int KEY_NUM2 = Canvas.KEY_NUM2; // 50
	public static final int KEY_NUM3 = Canvas.KEY_NUM3; // 51
	public static final int KEY_NUM4 = Canvas.KEY_NUM4; // 52
	public static final int KEY_NUM5 = Canvas.KEY_NUM5; // 53
	public static final int KEY_NUM6 = Canvas.KEY_NUM6; // 54
	public static final int KEY_NUM7 = Canvas.KEY_NUM7; // 55
	public static final int KEY_NUM8 = Canvas.KEY_NUM8; // 56
	public static final int KEY_NUM9 = Canvas.KEY_NUM9; // 57
	public static final int KEY_STAR = Canvas.KEY_STAR; // 42
	public static final int KEY_POUND = Canvas.KEY_POUND; // 35
	public static final int GAME_UP = Canvas.UP; // 1
	public static final int GAME_DOWN = Canvas.DOWN; // 6
	public static final int GAME_LEFT = Canvas.LEFT; // 2
	public static final int GAME_RIGHT = Canvas.RIGHT; // 5
	public static final int GAME_FIRE = Canvas.FIRE; // 8
	public static final int GAME_A = Canvas.GAME_A; // 9
	public static final int GAME_B = Canvas.GAME_B; // 10
	public static final int GAME_C = Canvas.GAME_C; // 11
	public static final int GAME_D = Canvas.GAME_D; // 12

	// Nokia-specific keycodes
	public static final int NOKIA_UP = -1; // KEY_UP_ARROW = -1;
	public static final int NOKIA_DOWN = -2; // KEY_DOWN_ARROW = -2;
	public static final int NOKIA_LEFT = -3; // KEY_LEFT_ARROW = -3;
	public static final int NOKIA_RIGHT = -4; // KEY_RIGHT_ARROW = -4;
	public static final int NOKIA_SOFT1 = -6; // KEY_SOFTKEY1 = -6;
	public static final int NOKIA_SOFT2 = -7; // KEY_SOFTKEY2 = -7;
	public static final int NOKIA_SOFT3 = -5; // KEY_SOFTKEY3 = -5;
	public static final int NOKIA_END = -11; // KEY_END = -11;
	public static final int NOKIA_SEND = -10; // KEY_SEND = -10;

	// Siemens-specific keycodes
	public static final int SIEMENS_UP = -59;
	public static final int SIEMENS_DOWN = -60;
	public static final int SIEMENS_LEFT = -61;
	public static final int SIEMENS_RIGHT = -62;
	public static final int SIEMENS_SOFT1 = -1;
	public static final int SIEMENS_SOFT2 = -4;
	public static final int SIEMENS_FIRE = -26;

	// Motorola-specific keycodes
	public static final int MOTOROLA_UP = -1;
	public static final int MOTOROLA_DOWN = -6;
	public static final int MOTOROLA_LEFT = -2;
	public static final int MOTOROLA_RIGHT = -5;
	public static final int MOTOROLA_SOFT1 = -21;
	public static final int MOTOROLA_SOFT2 = -22;
	public static final int MOTOROLA_FIRE = -20;

	public static MobilePlatform getPlatform() {
		MobilePlatform tp = threadPlatform.get();
		if (tp != null) {
			return tp;
		}
		return platform;
	}

	public static MobilePlatform getActivePlatform() {
		return platform;
	}

	public static void setPlatform(MobilePlatform p) {
		platform = p;
		threadPlatform.set(p);
	}

	public static Display getDisplay() {
		Display td = threadDisplay.get();
		if (td != null) {
			return td;
		}
		return display;
	}

	public static Display getActiveDisplay() {
		return display;
	}

	public static void setDisplay(Display d) {
		display = d;
		threadDisplay.set(d);
	}

	public static void setTextField(TextField t) {
		tf = t;
	}

	public static TextField getTextField() {
		return tf;
	}

	/*
	 * public static Graphics3D getGraphics3D()
	 * {
	 * return graphics3d;
	 * }
	 * 
	 * public static void setGraphics3D(Graphics3D g)
	 * {
	 * graphics3d = g;
	 * }
	 */

	public static InputStream getResourceAsStream(Class c, String resource) {
		return getPlatform().loader.getMIDletResourceAsStream(resource);
	}

	public static byte[] getResourceAsBytes(Class c, String resource) {
		return getPlatform().loader.getMIDletResourceAsByteArray(resource);
	}

	public static void destroy() {
		MobilePlatform p = getPlatform();
		if (p != null) {
			if (p.loader != null) {
				p.loader.destroy();
			}
			p.destroyAllResources();
		}
	}

	public static InputStream getMIDletResourceAsStream(String resource) {
		return getPlatform().loader.getMIDletResourceAsStream(resource);
	}

	private static volatile MobilePlatform.TimeState defaultTimeState = new MobilePlatform.TimeState(
			1.2,
			System.currentTimeMillis(),
			System.currentTimeMillis(),
			System.nanoTime(),
			System.nanoTime());

	public static void setSpeedMultiplier(double speed) {
		MobilePlatform p = getActivePlatform();
		if (p != null) {
			p.setSpeedMultiplier(speed);
		} else {
			synchronized (Mobile.class) {
				MobilePlatform.TimeState current = defaultTimeState;
				long nowReal = System.currentTimeMillis();
				long elapsedReal = nowReal - current.lastRealTime;
				long nowVirtual = current.lastVirtualTime + (long) (elapsedReal * current.speedMultiplier);

				long nowNanoReal = System.nanoTime();
				long elapsedNanoReal = nowNanoReal - current.lastNanoReal;
				long nowNanoVirtual = current.lastNanoVirtual + (long) (elapsedNanoReal * current.speedMultiplier);

				defaultTimeState = new MobilePlatform.TimeState(speed, nowReal, nowVirtual, nowNanoReal, nowNanoVirtual);
			}
		}
	}

	public static double getSpeedMultiplier() {
		MobilePlatform p = getPlatform();
		if (p != null) {
			return p.getSpeedMultiplier();
		}
		return defaultTimeState.speedMultiplier;
	}

	public static void registerThread(Thread t) {
		if (t == null) return;
		MobilePlatform p = threadPlatform.get();
		if (p == null) {
			p = getPlatform();
		}
		if (p != null) {
			p.registerThread(t);
		}
	}

	private static long lastGcTime = 0;
	public static void gc() {
		long now = System.currentTimeMillis();
		// Throttle manual GC calls from games to at most once per 60 seconds
		if (now - lastGcTime > 60000) {
			lastGcTime = now;
			System.gc();
		}
	}

	public static boolean shouldPausePlatform(MobilePlatform p) {
		if (p == null) return false;
		if (p.runInBackground) return false;
		if (p != getActivePlatform()) return true;
		if (systemMenuOpen) return true;
		return false;
	}

	public static void sleep(long millis) throws InterruptedException {
		MobilePlatform p = threadPlatform.get();
		if (p != null && p.isDestroyed) {
			Thread.sleep(Long.MAX_VALUE);
			return;
		}
		if (shouldPausePlatform(p)) {
			Thread.sleep(50);
			return;
		}
		double speed = (p != null) ? p.getSpeedMultiplier() : defaultTimeState.speedMultiplier;
		long t = (long) (millis / speed);
		if (millis > 0 && t == 0) {
			t = 1;
		}
		if (t > 150) {
			t = 150;
		}
		Thread.sleep(t);
	}

	public static void sleep(long millis, int nanos) throws InterruptedException {
		MobilePlatform p = threadPlatform.get();
		if (p != null && p.isDestroyed) {
			Thread.sleep(Long.MAX_VALUE);
			return;
		}
		if (shouldPausePlatform(p)) {
			Thread.sleep(50);
			return;
		}
		double speed = (p != null) ? p.getSpeedMultiplier() : defaultTimeState.speedMultiplier;
		long totalNanos = millis * 1000000L + nanos;
		long scaledNanos = (long) (totalNanos / speed);
		if (totalNanos > 0 && scaledNanos == 0) {
			scaledNanos = 1L;
		}
		Thread.sleep(scaledNanos / 1000000L, (int) (scaledNanos % 1000000L));
	}

	public static long currentTimeMillis() {
		MobilePlatform p = threadPlatform.get();
		MobilePlatform.TimeState state = (p != null) ? p.timeState : defaultTimeState;
		long nowReal = System.currentTimeMillis();
		long elapsedReal = nowReal - state.lastRealTime;
		return state.lastVirtualTime + (long) (elapsedReal * state.speedMultiplier);
	}

	public static long nanoTime() {
		MobilePlatform p = threadPlatform.get();
		MobilePlatform.TimeState state = (p != null) ? p.timeState : defaultTimeState;
		long nowNanoReal = System.nanoTime();
		long elapsedNanoReal = nowNanoReal - state.lastNanoReal;
		return state.lastNanoVirtual + (long) (elapsedNanoReal * state.speedMultiplier);
	}

	public static void wait(Object obj, long timeout) throws InterruptedException {
		MobilePlatform p = threadPlatform.get();
		if (p != null && p.isDestroyed) {
			Thread.sleep(Long.MAX_VALUE);
			return;
		}
		if (shouldPausePlatform(p)) {
			Thread.sleep(50);
			return;
		}
		double speed = (p != null) ? p.getSpeedMultiplier() : defaultTimeState.speedMultiplier;
		long t = (long) (timeout / speed);
		if (timeout > 0 && t == 0) {
			t = 1;
		}
		obj.wait(t);
	}

	public static void wait(Object obj, long timeout, int nanos) throws InterruptedException {
		MobilePlatform p = threadPlatform.get();
		if (p != null && p.isDestroyed) {
			Thread.sleep(Long.MAX_VALUE);
			return;
		}
		if (shouldPausePlatform(p)) {
			Thread.sleep(50);
			return;
		}
		double speed = (p != null) ? p.getSpeedMultiplier() : defaultTimeState.speedMultiplier;
		long totalNanos = timeout * 1000000L + nanos;
		long scaledNanos = (long) (totalNanos / speed);
		if (totalNanos > 0 && scaledNanos == 0) {
			scaledNanos = 1L;
		}
		obj.wait(scaledNanos / 1000000L, (int) (scaledNanos % 1000000L));
	}

	public static class GameSession {
		public final String jarPath;
		public final String appName;
		public final MobilePlatform platform;
		public final javax.microedition.lcdui.Display display;
		public final MIDletLoader loader;
		public final java.util.HashMap<String, String> properties;

		public GameSession(String jarPath, String appName, MobilePlatform platform,
				javax.microedition.lcdui.Display display, MIDletLoader loader,
				java.util.HashMap<String, String> properties) {
			this.jarPath = jarPath;
			this.appName = appName;
			this.platform = platform;
			this.display = display;
			this.loader = loader;
			this.properties = properties;
		}
	}

	public static java.util.List<GameSession> sessions = new java.util.ArrayList<>();
	public static int activeSessionIndex = -1;

	public static void saveStateFile() {
		try {
			java.io.File file = new java.io.File("freej2me_state.txt");
			java.io.PrintWriter pw = new java.io.PrintWriter(new java.io.FileWriter(file));
			pw.println(activeSessionIndex);
			pw.println(sessions.size());

			StringBuilder sb = new StringBuilder();
			for (int i = 0; i < sessions.size(); i++) {
				if (i > 0)
					sb.append("|");
				sb.append(sessions.get(i).appName);
			}
			pw.println(sb.toString());
			MobilePlatform ap = getActivePlatform();
			if (ap != null && ap.rootPath != null && !ap.rootPath.isEmpty()) {
				pw.println(ap.rootPath);
			} else {
				pw.println("");
			}
			StringBuilder sbSpeeds = new StringBuilder();
			for (int i = 0; i < sessions.size(); i++) {
				if (i > 0)
					sbSpeeds.append("|");
				double sp = 1.0;
				if (sessions.get(i).platform != null) {
					sp = sessions.get(i).platform.getSpeedMultiplier();
				}
				sbSpeeds.append(sp);
			}
			pw.println(sbSpeeds.toString());

			// Line 6: Resolutions of all sessions
			StringBuilder sbRes = new StringBuilder();
			for (int i = 0; i < sessions.size(); i++) {
				if (i > 0)
					sbRes.append("|");
				int w = 240, h = 320;
				if (sessions.get(i).platform != null) {
					w = sessions.get(i).platform.lcdWidth;
					h = sessions.get(i).platform.lcdHeight;
				}
				sbRes.append(w).append("x").append(h);
			}
			pw.println(sbRes.toString());

			// Line 7: Preset Rotations of all sessions (global per resolution)
			StringBuilder sbRot = new StringBuilder();
			for (int i = 0; i < sessions.size(); i++) {
				if (i > 0)
					sbRot.append("|");
				for (int r = 0; r < org.recompile.freej2me.Anbu.RESOLUTION_PRESETS.length; r++) {
					if (r > 0)
						sbRot.append(",");
					int pw_preset = org.recompile.freej2me.Anbu.RESOLUTION_PRESETS[r][0];
					int ph_preset = org.recompile.freej2me.Anbu.RESOLUTION_PRESETS[r][1];
					int rot = 0;
					try {
						rot = Integer.parseInt(org.recompile.freej2me.SDLConfig.getGlobal("rotation_" + pw_preset + "x" + ph_preset, "0"));
					} catch (Throwable ignored) {}
					sbRot.append(rot);
				}
			}
			pw.println(sbRot.toString());

			// Line 8: Preset Scale Qualities of all sessions (global per resolution)
			StringBuilder sbSq = new StringBuilder();
			for (int i = 0; i < sessions.size(); i++) {
				if (i > 0)
					sbSq.append("|");
				for (int r = 0; r < org.recompile.freej2me.Anbu.RESOLUTION_PRESETS.length; r++) {
					if (r > 0)
						sbSq.append(",");
					int pw_preset = org.recompile.freej2me.Anbu.RESOLUTION_PRESETS[r][0];
					int ph_preset = org.recompile.freej2me.Anbu.RESOLUTION_PRESETS[r][1];
					int sq = 1;
					try {
						sq = Integer.parseInt(org.recompile.freej2me.SDLConfig.getGlobal(
								"scaleQuality_" + pw_preset + "x" + ph_preset,
								org.recompile.freej2me.SDLConfig.getGlobal("scaleQuality", "1")));
					} catch (Throwable ignored) {}
					sbSq.append(sq);
				}
			}
			pw.println(sbSq.toString());

			// Line 9: Dpad modes of all sessions
			StringBuilder sbDpad = new StringBuilder();
			for (int i = 0; i < sessions.size(); i++) {
				if (i > 0)
					sbDpad.append("|");
				int dm = 0;
				if (sessions.get(i).platform != null && sessions.get(i).platform.config != null) {
					try {
						dm = Integer.parseInt(sessions.get(i).platform.config.settings.getOrDefault("dpadMode", "0"));
					} catch (Throwable ignored) {}
				}
				sbDpad.append(dm);
			}
			pw.println(sbDpad.toString());

			// Line 10: OK key modes of all sessions
			StringBuilder sbOk = new StringBuilder();
			for (int i = 0; i < sessions.size(); i++) {
				if (i > 0)
					sbOk.append("|");
				int om = 0;
				if (sessions.get(i).platform != null && sessions.get(i).platform.config != null) {
					try {
						om = Integer.parseInt(sessions.get(i).platform.config.settings.getOrDefault("okKeyMode", "0"));
					} catch (Throwable ignored) {}
				}
				sbOk.append(om);
			}
			pw.println(sbOk.toString());

			// Line 11: Per-game runInBackground flags of all sessions (0 or 1)
			StringBuilder sbBg = new StringBuilder();
			for (int i = 0; i < sessions.size(); i++) {
				if (i > 0)
					sbBg.append("|");
				int bg = 0;
				if (sessions.get(i).platform != null) {
					bg = sessions.get(i).platform.runInBackground ? 1 : 0;
				}
				sbBg.append(bg);
			}
			pw.println(sbBg.toString());

			// Line 12: Per-game frameThrottle flags of all sessions (0 or 1)
			StringBuilder sbThr = new StringBuilder();
			for (int i = 0; i < sessions.size(); i++) {
				if (i > 0)
					sbThr.append("|");
				int thr = 0;
				if (sessions.get(i).platform != null) {
					thr = sessions.get(i).platform.frameThrottle ? 1 : 0;
				}
				sbThr.append(thr);
			}
			pw.println(sbThr.toString());

			// Line 13: Per-game swap0And2 flags of all sessions (0 or 1)
			StringBuilder sbSwap = new StringBuilder();
			for (int i = 0; i < sessions.size(); i++) {
				if (i > 0)
					sbSwap.append("|");
				int sw = 0;
				if (sessions.get(i).platform != null) {
					sw = sessions.get(i).platform.swap0And2 ? 1 : 0;
				}
				sbSwap.append(sw);
			}
			pw.println(sbSwap.toString());

			// Line 14: Global showFpsPosition (0..4)
			int fpsPos = org.recompile.freej2me.Anbu.showFpsPosition;
			if (fpsPos < 0 || fpsPos > 4) {
				fpsPos = 0;
			}
			pw.println(fpsPos);

			pw.close();
			System.out.println("[SessionManager] Saved state to freej2me_state.txt. Active=" + activeSessionIndex
					+ ", Count=" + sessions.size() + ", Speeds=" + sbSpeeds.toString() + ", Res=" + sbRes.toString()
					+ ", Rot=" + sbRot.toString() + ", Sq=" + sbSq.toString() + ", Dpad=" + sbDpad.toString()
					+ ", Ok=" + sbOk.toString() + ", Bg=" + sbBg.toString() + ", Thr=" + sbThr.toString()
					+ ", Swap=" + sbSwap.toString() + ", FpsPos=" + fpsPos);
		} catch (Exception e) {
			e.printStackTrace();
		}
	}

	public static void saveCurrentSession(String jarPath) {
		if (platform == null)
			return;
		if (jarPath == null)
			jarPath = "";

		// Extract appName
		String appName = "";
		String[] parts = jarPath.split("/");
		if (parts.length > 0) {
			String last = parts[parts.length - 1];
			if (last.endsWith(".jar")) {
				appName = last.substring(0, last.length() - 4);
			} else {
				appName = last;
			}
		}

		// First check if platform instance is already one of the sessions
		for (int i = 0; i < sessions.size(); i++) {
			if (sessions.get(i).platform == platform) {
				sessions.set(i, new GameSession(sessions.get(i).jarPath, appName.isEmpty() ? sessions.get(i).appName : appName, platform, display, platform.loader,
						javax.microedition.midlet.MIDlet.properties));
				activeSessionIndex = i;
				System.out.println("[SessionManager] Updated session by platform at index " + i + " for JAR: " + appName);
				saveStateFile();
				return;
			}
		}

		// Check if jarPath is already registered (compare only by filename)
		String targetFilename = new java.io.File(jarPath).getName();
		for (int i = 0; i < sessions.size(); i++) {
			String sessFilename = new java.io.File(sessions.get(i).jarPath).getName();
			if (sessFilename.equalsIgnoreCase(targetFilename)) {
				sessions.set(i, new GameSession(jarPath, appName, platform, display, platform.loader,
						javax.microedition.midlet.MIDlet.properties));
				activeSessionIndex = i;
				System.out.println("[SessionManager] Updated session at index " + i + " for JAR: " + appName);
				saveStateFile();
				return;
			}
		}

		// Create a new session
		GameSession newSession = new GameSession(jarPath, appName, platform, display, platform.loader,
				javax.microedition.midlet.MIDlet.properties);
		sessions.add(newSession);
		activeSessionIndex = sessions.size() - 1;
		System.out.println(
				"[SessionManager] Registered new session at index " + activeSessionIndex + " for JAR: " + appName);
		org.recompile.freej2me.SessionLogger.log("GAME_INIT", "Runtime", "Session registered at index " + activeSessionIndex + ": " + appName + " (" + jarPath + ")");
		saveStateFile();
	}

	public static void switchToSession(int targetIndex) {
		if (targetIndex < 0 || targetIndex >= sessions.size()) {
			return;
		}

		GameSession target = sessions.get(targetIndex);
		if (targetIndex == activeSessionIndex && platform == target.platform) {
			return;
		}

		// 1. Save current active session
		if (activeSessionIndex >= 0 && activeSessionIndex < sessions.size()
				&& platform == sessions.get(activeSessionIndex).platform) {
			GameSession current = sessions.get(activeSessionIndex);
			sessions.set(activeSessionIndex, new GameSession(
					current.jarPath, current.appName, platform, display, platform.loader,
					javax.microedition.midlet.MIDlet.properties));
			if (platform != null) {
				platform.clearKeyStates();
				if (platform.runInBackground) {
					platform.pauseAudio();
				} else {
					if (platform.loader != null && platform.loader.mainInst != null) {
						platform.loader.mainInst._invokePauseApp();
					}
				}
			}
		}

		// 2. Load target session
		activeSessionIndex = targetIndex;

		// 3. Swap the active references
		tf = null;
		setPlatform(target.platform);
		setDisplay(target.display);
		javax.microedition.lcdui.Display.display = target.display;
		javax.microedition.midlet.MIDlet.properties = target.properties;
		if (target.platform != null) {
			javax.microedition.midlet.MIDlet.gameFileDir = target.platform.gameFileDir;
			runInBackground = target.platform.runInBackground;
		}

		// 4. Resume the new active game
		if (platform != null) {
			if (platform.runInBackground) {
				platform.resumeAudio();
			} else {
				if (platform.loader != null && platform.loader.mainInst != null) {
					platform.loader.mainInst._invokeStartApp();
				}
			}
		}

		System.out.println("[SessionManager] Switched to session: " + target.appName);
		org.recompile.freej2me.SessionLogger.log("GAME_SWITCH", "User", "Switched to session " + targetIndex + ": " + target.appName);
		if (org.recompile.freej2me.Anbu.instance != null) {
			org.recompile.freej2me.Anbu.instance.onSessionSwitched();
		} else {
			saveStateFile();
		}
	}

	private static void safeDestroyLoader(final MIDletLoader loader) {
		if (loader == null) {
			return;
		}
		Thread t = new Thread(new Runnable() {
			@Override
			public void run() {
				try {
					loader.destroy();
				} catch (Throwable ex) {
					ex.printStackTrace();
				}
			}
		}, "MIDlet-Destroy");
		t.setDaemon(true);
		t.start();
		try {
			t.join(500);
			if (t.isAlive()) {
				System.err.println("[SessionManager] loader.destroy() timed out after 500ms, forcing cleanup.");
				t.interrupt();
			}
		} catch (InterruptedException ignored) {
			Thread.currentThread().interrupt();
		}
	}

	public static synchronized void restartSession(int index) {
		if (index < 0 || index >= sessions.size())
			return;

		isRestartingSession = true;
		try {
			GameSession oldSession = sessions.get(index);
			String jarPath = oldSession.jarPath;
			if (jarPath == null || jarPath.isEmpty()) {
				if (oldSession.platform != null && oldSession.platform.originalJarUrl != null) {
					jarPath = oldSession.platform.originalJarUrl;
				}
			}

			System.out.println("[SessionManager] Restarting session " + index + ": " + oldSession.appName + " (" + jarPath + ")");
			org.recompile.freej2me.SessionLogger.log("GAME_RESTART", "User", "Restarting session " + index + ": " + oldSession.appName + " (" + jarPath + ")");

			// 1. Clean up old platform and resources
			Gpu2dCommandBuffer.resetFrame();
			if (org.recompile.freej2me.Anbu.instance != null && org.recompile.freej2me.Anbu.instance.virtualKeyboard != null) {
				org.recompile.freej2me.Anbu.instance.virtualKeyboard.setActive(false);
			}
			if (oldSession.platform != null) {
				oldSession.platform.clearKeyStates();
				oldSession.platform.pauseAudio();
				safeDestroyLoader(oldSession.platform.loader);
				oldSession.platform.destroyAllResources();
			}

			// 2. Create new MobilePlatform
			int defaultW = 240, defaultH = 320;
			MobilePlatform newPlatform = new MobilePlatform(defaultW, defaultH);
			newPlatform.dataPath = oldSession.platform != null ? oldSession.platform.dataPath : "./";
			newPlatform.setPainter(platform != null ? platform.painter : (oldSession.platform != null ? oldSession.platform.painter : null));

			// Set as active platform and session placeholder
			activeSessionIndex = index;
			Mobile.setPlatform(newPlatform);
			sessions.set(index, new GameSession(jarPath, oldSession.appName, newPlatform, null, null,
					javax.microedition.midlet.MIDlet.properties));

			// 3. Load and run JAR
			if (newPlatform.loadJar(jarPath)) {
				sessions.set(index, new GameSession(jarPath, oldSession.appName, newPlatform, display, newPlatform.loader,
						javax.microedition.midlet.MIDlet.properties));

				if (!newPlatform.runJar()) {
					System.err.println("[SessionManager] Failed to run restarted JAR: " + jarPath);
					CrashLogger.log("SessionManager restartSession", "Failed to run JAR: " + jarPath);
					org.recompile.freej2me.Anbu.OverlayText.show("Restart failed!");
				} else {
					System.out.println("[SessionManager] Successfully restarted session: " + oldSession.appName);
					if (org.recompile.freej2me.Anbu.instance != null) {
						org.recompile.freej2me.Anbu.instance.onSessionSwitched();
					}
					org.recompile.freej2me.Anbu.OverlayText.show("Restarted");
				}
			} else {
				System.err.println("[SessionManager] Failed to load restarted JAR: " + jarPath);
				CrashLogger.log("SessionManager restartSession", "Failed to load JAR: " + jarPath);
				org.recompile.freej2me.Anbu.OverlayText.show("Restart failed!");
			}
			saveStateFile();
		} finally {
			isRestartingSession = false;
		}
	}

	public static synchronized void closeSession(int index) {
		if (index < 0 || index >= sessions.size())
			return;

		GameSession sessionToClose = sessions.get(index);
		System.out.println("[SessionManager] Closing session " + index + ": " + sessionToClose.appName);
		org.recompile.freej2me.SessionLogger.log("GAME_CLOSE", "User", "Closed session " + index + ": " + sessionToClose.appName);

		if (sessionToClose.platform != null) {
			sessionToClose.platform.clearKeyStates();
			sessionToClose.platform.pauseAudio();
			safeDestroyLoader(sessionToClose.platform.loader);
			sessionToClose.platform.destroyAllResources();
		}

		boolean alreadyRemoved = !sessions.contains(sessionToClose);
		if (!alreadyRemoved) {
			sessions.remove(sessionToClose);

			if (sessions.isEmpty()) {
				activeSessionIndex = -1;
				setPlatform(null);
				display = null;
				if (org.recompile.freej2me.Anbu.instance != null) {
					org.recompile.freej2me.Anbu.instance.onSessionSwitched();
				}
			} else {
				if (activeSessionIndex == index) {
					int nextIdx = Math.min(index, sessions.size() - 1);
					switchToSession(nextIdx);
				} else if (activeSessionIndex > index) {
					activeSessionIndex--;
				}
			}
		}
		saveStateFile();
	}

	public static String globalRootPath = "/mnt/mmc/ROMS/J2ME";
	public static Runnable globalPainter = null;

	public static void loadAndSwitchToJar(final String jarPath) {
		org.recompile.freej2me.SessionLogger.log("GAME_LOAD", "User", "Requesting load of game JAR: " + jarPath);
		try {
			// If the game is already open in an existing session, switch to it (compare
			// only by filename)
			String targetFilename = new java.io.File(jarPath).getName();
			for (int i = 0; i < sessions.size(); i++) {
				String sessFilename = new java.io.File(sessions.get(i).jarPath).getName();
				if (sessFilename.equalsIgnoreCase(targetFilename)) {
					System.out.println("[SessionManager] Game already running. Switching to existing session: "
							+ sessions.get(i).appName);
					org.recompile.freej2me.SessionLogger.log("GAME_SWITCH", "User", "Game already open in session " + i + ", switched to it: " + sessions.get(i).appName);
					switchToSession(i);
					return;
				}
			}

			int oldActiveIndex = activeSessionIndex;

			// Save current active session first
			if (activeSessionIndex >= 0 && activeSessionIndex < sessions.size()) {
				GameSession current = sessions.get(activeSessionIndex);
				sessions.set(activeSessionIndex, new GameSession(
						current.jarPath, current.appName, platform, display, platform.loader,
						javax.microedition.midlet.MIDlet.properties));
				if (platform != null) {
					platform.clearKeyStates();
					if (platform.runInBackground) {
						platform.pauseAudio();
					} else {
						if (platform.loader != null && platform.loader.mainInst != null) {
							platform.loader.mainInst._invokePauseApp();
						}
					}
				}
			}

			// Create a new platform for the new game
			int width = platform != null ? platform.lcdWidth : 240;
			int height = platform != null ? platform.lcdHeight : 320;

			MobilePlatform newPlatform = new MobilePlatform(width, height);
			newPlatform.dataPath = platform != null ? platform.dataPath : "./";
			newPlatform.rootPath = (platform != null && platform.rootPath != null && !platform.rootPath.isEmpty()) ? platform.rootPath : globalRootPath;
			newPlatform.gameFileDir = newPlatform.rootPath;
			Runnable pnt = (platform != null && platform.painter != null) ? platform.painter : globalPainter;
			newPlatform.setPainter(pnt);

			// Set the platform as active so the new JAR can load and set its Display
			Mobile.setPlatform(newPlatform);

			// Load the JAR
			if (newPlatform.loadJar(jarPath)) {
				// Run the JAR
				if (!newPlatform.runJar()) {
					handleFailedGameLaunch(newPlatform, jarPath, oldActiveIndex, "Failed to run JAR: " + jarPath);
				} else {
					org.recompile.freej2me.SessionLogger.log("GAME_START", "Runtime", "Game MIDlet launched successfully: " + jarPath);
					if (org.recompile.freej2me.Anbu.instance != null) {
						org.recompile.freej2me.Anbu.instance.onSessionSwitched();
					}
					org.recompile.freej2me.Anbu.OverlayText.show("Runing");
				}
			} else {
				handleFailedGameLaunch(newPlatform, jarPath, oldActiveIndex, "Failed to load JAR: " + jarPath);
			}

		} catch (Throwable e) {
			CrashLogger.log("SessionManager loadNewGame", "Exception while loading new game: " + jarPath, e);
			org.recompile.freej2me.SessionLogger.log("CRASH_ERROR", "Runtime", "Exception while loading game: " + jarPath, e);
			handleFailedGameLaunch(null, jarPath, activeSessionIndex, "Exception while loading game: " + jarPath);
			e.printStackTrace();
		}
	}

	private static void handleFailedGameLaunch(MobilePlatform failedPlatform, String jarPath, int targetFallbackIndex, String logMessage) {
		if (failedPlatform != null) {
			if (failedPlatform.loader != null) {
				try {
					failedPlatform.loader.destroy();
				} catch (Throwable ignored) {}
			}
			failedPlatform.destroyAllResources();
			for (int i = sessions.size() - 1; i >= 0; i--) {
				if (sessions.get(i).platform == failedPlatform) {
					sessions.remove(i);
				}
			}
		}
		CrashLogger.log("SessionManager loadNewGame", logMessage);
		org.recompile.freej2me.SessionLogger.log("GAME_FAIL", "Runtime", logMessage);
		org.recompile.freej2me.Anbu.OverlayText.show("Can't run this game!");

		if (targetFallbackIndex >= 0 && targetFallbackIndex < sessions.size()) {
			switchToSession(targetFallbackIndex);
		} else if (!sessions.isEmpty()) {
			switchToSession(0);
		} else {
			activeSessionIndex = -1;
			setPlatform(null);
			setDisplay(null);
			saveStateFile();
			if (org.recompile.freej2me.Anbu.instance != null) {
				org.recompile.freej2me.Anbu.instance.onSessionSwitched();
			}
		}
	}

	public static javax.microedition.shell.MidletRuntime getRuntime() {
		return javax.microedition.shell.MidletRuntime.getRuntime();
	}

	public static long totalMemory(Object r) {
		return javax.microedition.shell.MidletRuntime.getRuntime().totalMemory();
	}

	public static long freeMemory(Object r) {
		return javax.microedition.shell.MidletRuntime.getRuntime().freeMemory();
	}

	public static long maxMemory(Object r) {
		return javax.microedition.shell.MidletRuntime.getRuntime().maxMemory();
	}

	public static void gc(Object r) {
		gc();
	}

	public static void exit(Object r, int status) {
		javax.microedition.shell.MidletRuntime.getRuntime().exit(status);
	}
}
