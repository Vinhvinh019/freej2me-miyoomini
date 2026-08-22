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
package org.recompile.freej2me;

//import javax.sound.midi.*;
import org.recompile.mobile.*;

import java.awt.Image;
import java.awt.Canvas;
import java.awt.Graphics;
import java.awt.Graphics2D;
import java.awt.image.BufferedImage;

import java.util.Arrays;
import java.util.Hashtable;
import java.util.Map;
import java.util.Timer;
import java.util.TimerTask;
import java.io.InputStream;
import java.io.OutputStream;
import java.lang.ProcessBuilder;
import java.io.InputStreamReader;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;

public class Anbu {
	public static void main(String[] args) {
		Thread.setDefaultUncaughtExceptionHandler(new Thread.UncaughtExceptionHandler() {
			public void uncaughtException(Thread t, Throwable e) {
				CrashLogger.log("Uncaught Exception in Thread [" + t.getName() + "]", e);
			}
		});

		try {
			String libName = System.mapLibraryName("audio");
			java.io.File localLib = new java.io.File(libName);
			if (localLib.exists()) {
				System.load(localLib.getAbsolutePath());
			} else {
				System.loadLibrary("audio");
			}
		} catch (UnsatisfiedLinkError e) {
			try {
				System.loadLibrary("audio");
			} catch (UnsatisfiedLinkError e2) {
				System.err.println("Error loading audio library: " + e2.getMessage());
			}
		}

		try {
			Anbu app = new Anbu(args);
		} catch (Throwable t) {
			CrashLogger.log("Anbu Initialization", "Fatal error during startup", t);
			System.exit(1);
		}
	}

	private final SDL sdl;
	// public Audio au;

	private static final java.util.concurrent.ExecutorService iconExecutor = java.util.concurrent.Executors
			.newSingleThreadExecutor();

	private int lcdWidth;
	private int lcdHeight;

	private final boolean[] pressedKeys = new boolean[128];

	public final VirtualKeyboard virtualKeyboard = new VirtualKeyboard();

	private final java.util.concurrent.BlockingQueue<int[]> freeFrameBuffers = new java.util.concurrent.ArrayBlockingQueue<>(
			3);
	private final java.util.concurrent.BlockingQueue<int[]> pendingFrameBuffers = new java.util.concurrent.ArrayBlockingQueue<>(
			1);
	private Thread renderThread = null;

	private final Runnable painter;

	private long pretime = 0;

	private int useFlag = 0;
	private int soundLevel = 100;
	private static TimerTask timerTask = null;
	private static final java.util.concurrent.ScheduledExecutorService scheduler = java.util.concurrent.Executors
			.newSingleThreadScheduledExecutor(new java.util.concurrent.ThreadFactory() {
				public Thread newThread(Runnable r) {
					Thread t = new Thread(r, "Anbu-Scheduler");
					t.setDaemon(true);
					return t;
				}
			});

	public static class OverlayText {
		public static volatile String overlayText = null;
		private static final Timer timer = new Timer();

		public static void show(String text) {
			System.out.println("[OverlayText] Show: " + text);
			overlayText = text;
			if (timerTask != null)
				timerTask.cancel();
			timerTask = new TimerTask() {
				public void run() {
					overlayText = null;
					// clear timerTask
					timerTask = null;
				}
			};
			timer.schedule(timerTask, 1000);
		}
	}

	private volatile boolean popupShowing = false;
	private volatile boolean guideShowing = false;
	private long hotkeyPressTime = 0;
	private volatile boolean configuringKeys = false;
	private volatile boolean configCancelled = false;
	private int currentKeyIndex = 0;
	private final String[] keyNames = {
			"Up", "Down", "Left", "Right", "OK",
			"Num1", "Num3", "Num7", "Num9", "Num0",
			"SoftL", "SoftR", "KeyStar", "KeyPound" };
	private final int[] configuredKeys = new int[keyNames.length];
	private int lastPressedCode = 0;
	private int scaleQuality = 0;

	private SDLConfig config;
	private int fps = 16;
	private int showfps = 0;
	private int showFpsPosition = 0;
	private int IncCharWidth = 0;
	private long lastFpsMeasureTime = 0;
	private int fpsCount = 0;
	private int currentFps = 0;

	private static java.awt.Font globalFont = null;

	// private BufferedImage canvas;
	// private Graphics2D gc;

	private final byte[] keyPix = {
			// p
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,

			// n;
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0,
			0, 1, 1, 1, 0, 0, 0, 0, 0, 1, 1, 0,
			0, 1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 1, 1, 0, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 0, 1, 1, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 1, 1, 1, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,

			// e
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,

			// s
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0,
			0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,

			// m
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0,
			0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0,
			0, 1, 1, 0, 0, 1, 1, 0, 0, 1, 1, 0,
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,

	};

	public static java.awt.Font getFont() {
		if (globalFont != null) {
			return globalFont;
		}
		try {
			// Tải phông chữ
			java.awt.Font tmpFont = java.awt.Font.createFont(java.awt.Font.TRUETYPE_FONT, new File("./font.ttf"));

			// Thiết lập kích thước phông chữ
			globalFont = tmpFont.deriveFont(java.awt.Font.PLAIN, 8f); // 10f biểu thị kích thước 10
		} catch (Exception e) {
			System.err.println("Tải file phông chữ thất bại, sử dụng phông mặc định: " + e.getMessage());
			globalFont = new java.awt.Font("MiSans Normal", java.awt.Font.PLAIN, 8);
		}
		return globalFont;
	}

	public Hashtable<String, Integer> keyMap = new Hashtable<>();

	public Anbu(String args[]) {
		instance = this;
		sdl = new SDL();
		// au=new Audio();

		if (args.length < 3) {
			String err = "Số lượng tham số không đúng (yêu cầu ít nhất 3 tham số: <jarPath> <width> <height>)";
			System.out.println(err);
			CrashLogger.log("Anbu Initialization", err);
			System.exit(0);
		}

		lcdWidth = Integer.parseInt(args[1]);
		lcdHeight = Integer.parseInt(args[2]);
		String appname = "";
		String[] js = args[0].split("/");
		if (js.length > 0) {
			if (js[js.length - 1].endsWith(".jar")) {
				appname = js[js.length - 1].substring(0, js[js.length - 1].length() - 4);
				System.out.println("jar file name:" + appname);
			}
		}

		Mobile.setPlatform(new MobilePlatform(lcdWidth, lcdHeight));
		Mobile.getPlatform().dataPath = "./";
		/*
		 * String[] candidateRoots = {
		 * "/mnt/union/ROMS/J2ME/",
		 * "/storage/roms/j2me/",
		 * "/mnt/SDCARD/Roms/J2ME/",
		 * "./"
		 * };
		 * String selectedRoot = "./";
		 * for (String candidate : candidateRoots) {
		 * java.io.File dir = new java.io.File(candidate);
		 * if (dir.exists() && dir.isDirectory()) {
		 * selectedRoot = candidate.endsWith("/") ? candidate : candidate + "/";
		 * break;
		 * }
		 * }
		 * Mobile.getPlatform().rootPath = selectedRoot;
		 */
		java.io.File initialJarFile = new java.io.File(args[0]).getAbsoluteFile();
		java.io.File initialParentDir = initialJarFile.getParentFile();
		String initialRootPath = initialParentDir != null ? initialParentDir.getAbsolutePath() : ".";
		if (!initialRootPath.endsWith("/") && !initialRootPath.endsWith("\\")) {
			initialRootPath += "/";
		}
		initialRootPath = initialRootPath.replace('\\', '/');
		Mobile.getPlatform().rootPath = initialRootPath;
		Mobile.getPlatform().gameFileDir = initialRootPath;
		javax.microedition.midlet.MIDlet.gameFileDir = initialRootPath;
		Mobile.saveStateFile();

		soundLevel = Integer.parseInt(args[3]);
		// clear saveStateFile
		java.io.File file = new java.io.File("freej2me_state.txt");
		if (file.exists()) {
			file.delete();
		}
		// Audio.setVol(soundLevel);

		config = new SDLConfig();
		config.init(appname);
		if (Mobile.getActivePlatform() != null) {
			Mobile.getActivePlatform().config = config;
			Mobile.getActivePlatform().appName = appname;
		}
		settingsChanged();
		GetConfigKey();
		if (config.settings.getOrDefault("scaleQuality", "0").equals("1")) {
			scaleQuality = 1;
		}

		// au.start(soundLevel);
		// canvas=new BufferedImage(lcdWidth, lcdHeight, BufferedImage.TYPE_INT_ARGB);
		// gc=canvas.createGraphics();

		painter = new Runnable() {
			private long lastFrameSentRealTime = 0;

			public void run() {
				if (popupShowing || guideShowing) {
					return;
				}
				try {
					double mult = org.recompile.mobile.Mobile.getSpeedMultiplier();
					long now = System.currentTimeMillis();
					if (mult > 1.0 && pendingFrameBuffers.size() > 0) {
						if (now - lastFrameSentRealTime < 16) {
							return;
						}
					}
					lastFrameSentRealTime = now;

					MobilePlatform ap = Mobile.getActivePlatform();
					int curLcdW = (ap != null) ? ap.lcdWidth : lcdWidth;
					int curLcdH = (ap != null) ? ap.lcdHeight : lcdHeight;
					lcdWidth = curLcdW;
					lcdHeight = curLcdH;

					int[] data = freeFrameBuffers.poll();
					if (data == null || data.length != curLcdW * curLcdH) {
						data = new int[curLcdW * curLcdH];
					}

					try {
						if (OverlayText.overlayText != null) {
							java.awt.image.BufferedImage img = (ap != null) ? ap.getLCD() : null;
							if (img != null) {
								java.awt.Graphics2D gg = img.createGraphics();
								gg.setRenderingHint(java.awt.RenderingHints.KEY_TEXT_ANTIALIASING,
										java.awt.RenderingHints.VALUE_TEXT_ANTIALIAS_ON);

								java.awt.Font boldFont = getFont().deriveFont(java.awt.Font.BOLD);
								gg.setFont(boldFont);

								String text = OverlayText.overlayText;
								java.awt.FontMetrics fm = gg.getFontMetrics();
								int textWidth = fm.stringWidth(text);
								int textHeight = fm.getHeight();
								int ascent = fm.getAscent();

								int x = 10;
								int y = 10;
								int paddingX = 8;
								int paddingY = 4;

								gg.setColor(new java.awt.Color(20, 20, 20, 190));
								gg.fillRoundRect(x, y, textWidth + paddingX * 2, textHeight + paddingY * 2, 6, 6);

								gg.setColor(new java.awt.Color(200, 200, 200, 200));
								gg.drawRoundRect(x, y, textWidth + paddingX * 2, textHeight + paddingY * 2, 6, 6);

								gg.setColor(java.awt.Color.BLACK);
								gg.drawString(text, x + paddingX + 1, y + paddingY + ascent + 1);

								gg.setColor(java.awt.Color.WHITE);
								gg.drawString(text, x + paddingX, y + paddingY + ascent);

								gg.dispose();
							}
						}
					} catch (Exception ex) {
					}
					// Keyboard is now rendered by C++ SDL2 - no drawing here

					BufferedImage lcdCanvas = (ap != null) ? ap.getLCD() : null;
					if (lcdCanvas != null
							&& lcdCanvas.getRaster().getDataBuffer() instanceof java.awt.image.DataBufferInt) {
						int[] srcPixels = ((java.awt.image.DataBufferInt) lcdCanvas.getRaster().getDataBuffer())
								.getData();
						System.arraycopy(srcPixels, 0, data, 0, Math.min(srcPixels.length, data.length));
					} else if (lcdCanvas != null) {
						lcdCanvas.getRGB(0, 0, curLcdW, curLcdH, data, 0, curLcdW);
					}

					if (!pendingFrameBuffers.offer(data)) {
						freeFrameBuffers.offer(data);
					}

				} catch (Exception e) {
					System.out.println("Error in EDT painter loop: " + e.getMessage());
				}
			}
		};

		Mobile.getPlatform().setPainter(painter);
		System.out.println("Tệp jar:" + args[0]);
		if (Mobile.getPlatform().loadJar(args[0])) {
			// Extract and save MIDlet icon to box art directory if needed
			checkAndSaveMIDletIcon(args[0], Mobile.getPlatform().loader);

			// Synchronize lcdWidth & lcdHeight after loadJar (which may have loaded custom width & height from game.conf)
			if (Mobile.getPlatform() != null) {
				lcdWidth = Mobile.getPlatform().lcdWidth;
				lcdHeight = Mobile.getPlatform().lcdHeight;
				if (config != null) {
					screenRotation = Integer.parseInt(config.settings.getOrDefault("rotation_" + lcdWidth + "x" + lcdHeight, "0"));
				}
			}

			// Start SDL
			sdl.start();

			if (configuringKeys) {
				runKeyConfigWizard();
			}

			// render();

			// Run jar
			if (!Mobile.getPlatform().runJar()) {
				String errMsg = "Failed to run JAR: " + args[0];
				System.out.println(errMsg);
				CrashLogger.log("Anbu RunJar", errMsg);
				System.exit(0);
			}
		} else {
			String errMsg = "Couldn't load JAR: " + args[0];
			System.out.println(errMsg);
			CrashLogger.log("Anbu LoadJar", errMsg);
			System.exit(0);
		}
	}

	private byte[] reusableFrameBytes;
	private long preNanoTime = 0;

	private byte[] getFrameBytesBuffer(int size) {
		if (reusableFrameBytes == null || reusableFrameBytes.length != size) {
			reusableFrameBytes = new byte[size];
		}
		return reusableFrameBytes;
	}

	private void processAndSendFrame(int[] data) {
		try {
			long targetNanos = 1000000000L / 60L;
			long nowNanos = System.nanoTime();
			if (preNanoTime != 0) {
				long elapsedNanos = nowNanos - preNanoTime;
				long sleepNanos = targetNanos - elapsedNanos;
				if (sleepNanos > 1000000L) {
					Thread.sleep(sleepNanos / 1000000L);
				}
			}
			preNanoTime = System.nanoTime();

			long nowFpsTime = System.currentTimeMillis();
			fpsCount++;
			if (nowFpsTime - lastFpsMeasureTime >= 1000) {
				currentFps = fpsCount;
				fpsCount = 0;
				lastFpsMeasureTime = nowFpsTime;
			}

			if (showFpsPosition > 0) {
				String fpsStr = "FPS:" + currentFps;
				int actualWidth = fpsStr.length() * 6 - 1;
				int x = 5;
				int y = 5;
				switch (showFpsPosition) {
					case 1: // Top-Left
						x = 5;
						y = 5;
						break;
					case 2: // Top-Right
						x = lcdWidth - actualWidth - 5;
						y = 5;
						break;
					case 3: // Bottom-Left
						x = 5;
						y = lcdHeight - 7 - 5;
						break;
					case 4: // Bottom-Right
						x = lcdWidth - actualWidth - 5;
						y = lcdHeight - 7 - 5;
						break;
				}
				PixelFontRenderer.drawFpsString(data, lcdWidth, lcdHeight, fpsStr, x, y);
			}

			if (showfps < 60) {
				int index = useFlag * 144;
				for (int i = 0; i < 12; i++) {
					for (int j = 0; j < 12; j++) {
						int val = keyPix[index + (i * 12) + j];
						if (val == 0) {
							data[(10 + i) * lcdWidth + (10 + j)] = 0xFF000000;
						} else if (val == 1) {
							data[(10 + i) * lcdWidth + (10 + j)] = 0xFF780078;
						}
					}
				}
				showfps += 1;
			}

			MobilePlatform ap = Mobile.getActivePlatform();
			int W = (ap != null) ? ap.lcdWidth : lcdWidth;
			int H = (ap != null) ? ap.lcdHeight : lcdHeight;
			if (data == null || data.length != W * H) {
				return;
			}
			int effectiveWidth = (screenRotation == 1 || screenRotation == 3) ? H : W;
			int effectiveHeight = (screenRotation == 1 || screenRotation == 3) ? W : H;
			int numBytes = effectiveWidth * effectiveHeight * 2;
			byte[] frameBytes = getFrameBytesBuffer(8 + numBytes);

			// 8-byte frame header for dynamic resolution & rotation synchronization
			frameBytes[0] = (byte) 0x55;
			frameBytes[1] = (byte) 0xAA;
			frameBytes[2] = (byte) ((effectiveWidth >> 8) & 0xFF);
			frameBytes[3] = (byte) (effectiveWidth & 0xFF);
			frameBytes[4] = (byte) ((effectiveHeight >> 8) & 0xFF);
			frameBytes[5] = (byte) (effectiveHeight & 0xFF);
			frameBytes[6] = (byte) (screenRotation & 0xFF);
			frameBytes[7] = 0;

			if (screenRotation == 0) {
				int ptr = 8;
				for (int i = 0; i < data.length; i++) {
					int c = data[i];
					int rgb565 = ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
					frameBytes[ptr++] = (byte) (rgb565 & 0xFF);
					frameBytes[ptr++] = (byte) ((rgb565 >> 8) & 0xFF);
				}
			} else {
				for (int y = 0; y < H; y++) {
					for (int x = 0; x < W; x++) {
						int c = data[y * W + x];
						int rgb565 = ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);

						int dest_idx;
						if (screenRotation == 1) {
							dest_idx = x * H + (H - 1 - y);
						} else if (screenRotation == 2) {
							dest_idx = (H - 1 - y) * W + (W - 1 - x);
						} else { // 3
							dest_idx = (W - 1 - x) * H + y;
						}

						frameBytes[8 + 2 * dest_idx] = (byte) (rgb565 & 0xFF);
						frameBytes[8 + 2 * dest_idx + 1] = (byte) ((rgb565 >> 8) & 0xFF);
					}
				}
			}

			if (sdl.frame != null) {
				sdl.frame.write(frameBytes, 0, 8 + numBytes);
				sdl.frame.flush();
			} else if (!sdl.restarting) {
				throw new java.io.IOException("SDL frame stream is null");
			}
		} catch (Exception e) {
			if (!sdl.restarting) {
				System.out.println("Failed to write sdl_interface");
				System.out.println(e.getMessage());

				new Thread(new Runnable() {
					@Override
					public void run() {
						try {
							Thread.sleep(1000);
						} catch (InterruptedException ex) {
							ex.printStackTrace();
						}
						System.exit(0);
					}
				}).start();

				Mobile.destroy();
				sdl.stop();
				SdlMixerManager.shutdown();
				System.exit(0);
			} else {
				System.out.println("Ignoring write failure during SDL restart: " + e.getMessage());
			}
		}
	}

	public static void checkAndSaveMIDletIcon(String jarPath, org.recompile.mobile.MIDletLoader loader) {
		if (loader == null) {
			return;
		}
		try {
			// 1. Get the base name of the jar file (e.g. game.jar -> game)
			File jarFile = new File(jarPath);
			String jarName = jarFile.getName();
			String baseName = jarName;
			int lastDot = jarName.lastIndexOf('.');
			if (lastDot > 0) {
				baseName = jarName.substring(0, lastDot);
			}

			// 2. Define paths
			String targetDirPath = "/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/";
			File targetDir = new File(targetDirPath);
			File targetFile = new File(targetDir, baseName + ".png");
			File tmpBmpFile = new File("/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + baseName + ".bmp");

			// If both target PNG and tmp BMP exist, we have nothing to do
			if (targetFile.exists() && tmpBmpFile.exists()) {
				return;
			}

			// Try to find the icon path inside the JAR
			String iconPath = loader.icon;
			if (iconPath == null || iconPath.trim().isEmpty()) {
				iconPath = loader.getProperty("MIDlet-Icon");
			}

			java.awt.image.BufferedImage img = null;

			// If PNG exists but BMP is missing, load PNG to convert to BMP
			if (targetFile.exists() && !tmpBmpFile.exists()) {
				try {
					img = javax.imageio.ImageIO.read(targetFile);
				} catch (Exception ex) {
					System.out.println("Failed to read existing PNG: " + ex.getMessage());
				}
			}

			// If we need the image and haven't loaded it yet
			if (img == null && ((!targetFile.exists()) || (!tmpBmpFile.exists()))) {
				if (iconPath != null && !iconPath.trim().isEmpty()) {
					InputStream is = loader.getMIDletResourceAsStream(iconPath);
					if (is == null && !iconPath.startsWith("/")) {
						is = loader.getMIDletResourceAsStream("/" + iconPath);
					}
					if (is == null && iconPath.startsWith("/")) {
						is = loader.getMIDletResourceAsStream(iconPath.substring(1));
					}

					if (is != null) {
						// Read into byte array to allow processing
						java.io.ByteArrayOutputStream baos = new java.io.ByteArrayOutputStream();
						byte[] buffer = new byte[4096];
						int bytesRead;
						while ((bytesRead = is.read(buffer)) != -1) {
							baos.write(buffer, 0, bytesRead);
						}
						byte[] iconData = baos.toByteArray();
						is.close();

						try {
							java.io.ByteArrayInputStream bais = new java.io.ByteArrayInputStream(iconData);
							img = javax.imageio.ImageIO.read(bais);
						} catch (Throwable t) {
							System.out.println("ImageIO failed to read icon: " + t.getMessage());
						}

						// If ImageIO failed, but PNG is missing, write raw bytes directly to PNG
						if (img == null && !targetFile.exists()) {
							if (!targetDir.exists()) {
								targetDir.mkdirs();
							}
							try (java.io.FileOutputStream fos = new java.io.FileOutputStream(targetFile)) {
								fos.write(iconData);
								System.out.println(
										"Saved raw icon bytes successfully to: " + targetFile.getAbsolutePath());
							}
						}
					}
				}
			}

			// If we successfully got a BufferedImage, process and save
			if (img != null) {
				int width = img.getWidth();
				int height = img.getHeight();
				if (width + height > 0) {
					int upscale = 200 / (width + height);
					if (upscale > 1) {
						int newWidth = width * upscale;
						int newHeight = height * upscale;
						java.awt.image.BufferedImage scaledImg = new java.awt.image.BufferedImage(newWidth, newHeight,
								java.awt.image.BufferedImage.TYPE_INT_ARGB);
						java.awt.Graphics2D g2d = scaledImg.createGraphics();
						g2d.setRenderingHint(java.awt.RenderingHints.KEY_INTERPOLATION,
								java.awt.RenderingHints.VALUE_INTERPOLATION_NEAREST_NEIGHBOR);
						g2d.drawImage(img, 0, 0, newWidth, newHeight, null);
						g2d.dispose();
						img = scaledImg;
					}
					int downscale = (width + height) / 200;
					if (downscale > 1) {
						int newWidth = width / downscale;
						int newHeight = height / downscale;
						java.awt.image.BufferedImage scaledImg = new java.awt.image.BufferedImage(newWidth, newHeight,
								java.awt.image.BufferedImage.TYPE_INT_ARGB);
						java.awt.Graphics2D g2d = scaledImg.createGraphics();
						g2d.setRenderingHint(java.awt.RenderingHints.KEY_INTERPOLATION,
								java.awt.RenderingHints.VALUE_INTERPOLATION_NEAREST_NEIGHBOR);
						g2d.drawImage(img, 0, 0, newWidth, newHeight, null);
						g2d.dispose();
						img = scaledImg;
					}
				}

				// Save PNG if missing
				if (!targetFile.exists()) {
					if (!targetDir.exists()) {
						targetDir.mkdirs();
					}
					javax.imageio.ImageIO.write(img, "png", targetFile);
					System.out.println("Saved PNG icon to: " + targetFile.getAbsolutePath());
				}

				// Save BMP (always write to correct any old 32-bit black BMP files)
				boolean savedBmp = writeBmp(img, tmpBmpFile);
				if (savedBmp) {
					System.out.println("Saved BMP icon to: " + tmpBmpFile.getAbsolutePath());
				} else {
					System.out.println("Failed to save BMP icon to: " + tmpBmpFile.getAbsolutePath());
				}
			}
		} catch (Exception e) {
			System.err.println("Error saving/converting MIDlet icon: " + e.getMessage());
			e.printStackTrace();
		}
	}

	private static boolean writeBmp(java.awt.image.BufferedImage img, File file) {
		try {
			int width = img.getWidth();
			int height = img.getHeight();
			int rowSize = ((width * 3 + 3) / 4) * 4;
			int pixelDataSize = rowSize * height;
			int fileSize = 14 + 40 + pixelDataSize;

			byte[] header = new byte[54];

			// File Header
			header[0] = 'B';
			header[1] = 'M';
			header[2] = (byte) (fileSize & 0xFF);
			header[3] = (byte) ((fileSize >> 8) & 0xFF);
			header[4] = (byte) ((fileSize >> 16) & 0xFF);
			header[5] = (byte) ((fileSize >> 24) & 0xFF);
			header[10] = 54;

			// Info Header
			header[14] = 40;
			header[18] = (byte) (width & 0xFF);
			header[19] = (byte) ((width >> 8) & 0xFF);
			header[20] = (byte) ((width >> 16) & 0xFF);
			header[21] = (byte) ((width >> 24) & 0xFF);
			header[22] = (byte) (height & 0xFF);
			header[23] = (byte) ((height >> 8) & 0xFF);
			header[24] = (byte) ((height >> 16) & 0xFF);
			header[25] = (byte) ((height >> 24) & 0xFF);
			header[26] = 1;
			header[28] = 24; // 24-bit BMP
			header[34] = (byte) (pixelDataSize & 0xFF);
			header[35] = (byte) ((pixelDataSize >> 8) & 0xFF);
			header[36] = (byte) ((pixelDataSize >> 16) & 0xFF);
			header[37] = (byte) ((pixelDataSize >> 24) & 0xFF);

			File parent = file.getParentFile();
			if (parent != null && !parent.exists()) {
				parent.mkdirs();
			}

			try (java.io.FileOutputStream fos = new java.io.FileOutputStream(file)) {
				fos.write(header);

				int[] pixels = new int[width * height];
				img.getRGB(0, 0, width, height, pixels, 0, width);

				byte[] rowBuffer = new byte[rowSize];
				for (int y = height - 1; y >= 0; y--) {
					for (int x = 0; x < width; x++) {
						int argb = pixels[y * width + x];
						int a = (argb >> 24) & 0xFF;

						int offset = x * 3;
						if (a < 128) {
							// Transparent: write Magenta (R=255, G=0, B=255)
							rowBuffer[offset] = (byte) 255; // B
							rowBuffer[offset + 1] = (byte) 0; // G
							rowBuffer[offset + 2] = (byte) 255; // R
						} else {
							int r = (argb >> 16) & 0xFF;
							int g = (argb >> 8) & 0xFF;
							int b = argb & 0xFF;

							// Shift slightly if pixel is exactly Magenta to avoid transparent hole
							if (r == 255 && g == 0 && b == 255) {
								g = 1;
							}
							rowBuffer[offset] = (byte) b;
							rowBuffer[offset + 1] = (byte) g;
							rowBuffer[offset + 2] = (byte) r;
						}
					}
					fos.write(rowBuffer);
				}
				return true;
			}
		} catch (Exception e) {
			System.err.println("Error writing custom BMP: " + e.getMessage());
			e.printStackTrace();
			return false;
		}
	}

	private void GetConfigKey() {
		// load file "Key_rotate.txt"
		String keyfile = "Key_" + screenRotation + ".txt";
		File file = new File(keyfile);
		if (file.exists()) {
			System.out.println("Loading key config from " + keyfile);
			try {
				BufferedReader reader = new BufferedReader(new FileReader(file));
				String line;
				String[] kv;

				while ((line = reader.readLine()) != null) {
					kv = line.split("=");
					if (kv.length == 2) {
						keyMap.put(kv[0], Integer.parseInt(kv[1]));
					}
				}
			} catch (Exception e) {
				System.err.println("Problem Reading key Config: " + keyfile);
				System.err.println(e.getMessage());
				// Load default
				loadDefaultKeys();
			}
			currentKeyIndex = 0;
			configuringKeys = false;
		} else {
			loadDefaultKeys();
			currentKeyIndex = 0;
		}

	}

	private void loadDefaultKeys() {
		// Load standard mapping values
		keyMap.put("Up", 0x40000052);
		keyMap.put("Down", 0x40000051);
		keyMap.put("Left", 0x40000050);
		keyMap.put("Right", 0x4000004F);
		keyMap.put("Num7", 114);
		keyMap.put("Num1", 100);
		keyMap.put("Num9", 8);
		keyMap.put("Num3", 117);
		keyMap.put("SoftL", 9);
		keyMap.put("SoftR", 55);
		keyMap.put("KeyPound", 101);
		keyMap.put("KeyStar", 51);
		keyMap.put("OK", 13);
		keyMap.put("Num0", 49);
	}

	private void runKeyConfigWizard() {
		System.out.println("Starting key configuration wizard...");
		popupShowing = true;
		menuWasShown = true;
		org.recompile.mobile.Mobile.systemMenuOpen = true;
		System.out.println("popupShowing " + popupShowing);
		configCancelled = false;
		while (configuringKeys && currentKeyIndex < keyNames.length) {
			drawConfigScreen();
			try {
				Thread.sleep(50);
			} catch (InterruptedException e) {
				// ignore
			}
		}
		if (!configCancelled) {
			saveKeyConfigFile();
		} else {
			System.out.println("Key configuration cancelled, not saving.");
		}
		popupShowing = false;
		org.recompile.mobile.Mobile.systemMenuOpen = false;
		System.out.println("popupShowing " + popupShowing);
		configuringKeys = false;
	}

	private void drawConfigScreen() {
		try {
			BufferedImage img = new BufferedImage(lcdWidth, lcdHeight, BufferedImage.TYPE_INT_RGB);
			java.awt.Graphics2D g = img.createGraphics();

			// Clear screen with a nice dark color (e.g. dark blue/gray for premium look)
			g.setColor(new java.awt.Color(30, 30, 40));
			g.fillRect(0, 0, lcdWidth, lcdHeight);

			// Draw a test red rectangle to verify graphics rendering
			g.setColor(java.awt.Color.RED);
			g.fillRect(lcdWidth / 4, lcdHeight / 4, lcdWidth / 2, lcdHeight / 2);

			// Draw title
			g.setColor(java.awt.Color.YELLOW);
			java.awt.Font titleFont = getFont().deriveFont(java.awt.Font.BOLD, (float) (lcdHeight * 0.08));
			g.setFont(titleFont);
			String title = "CẤU HÌNH PHÍM";
			java.awt.FontMetrics fm = g.getFontMetrics();
			int titleX = (lcdWidth - fm.stringWidth(title)) / 2;
			int titleY = (int) (lcdHeight * 0.2);
			g.drawString(title, titleX, titleY);

			// Draw instruction
			g.setColor(java.awt.Color.WHITE);
			java.awt.Font textFont = getFont().deriveFont(java.awt.Font.PLAIN, (float) (lcdHeight * 0.06));
			g.setFont(textFont);
			fm = g.getFontMetrics();

			String prompt = "Hãy nhấn phím cho:";
			int promptX = (lcdWidth - fm.stringWidth(prompt)) / 2;
			int promptY = (int) (lcdHeight * 0.45);
			g.drawString(prompt, promptX, promptY);

			// Draw current key name in a highlighted color
			g.setColor(java.awt.Color.GREEN);
			java.awt.Font keyFont = getFont().deriveFont(java.awt.Font.BOLD, (float) (lcdHeight * 0.09));
			g.setFont(keyFont);
			fm = g.getFontMetrics();
			String keyName = currentKeyIndex < keyNames.length ? keyNames[currentKeyIndex] : "";
			int keyX = (lcdWidth - fm.stringWidth(keyName)) / 2;
			int keyY = (int) (lcdHeight * 0.65);
			g.drawString(keyName, keyX, keyY);

			// Draw progress
			g.setColor(java.awt.Color.LIGHT_GRAY);
			g.setFont(textFont);
			fm = g.getFontMetrics();
			String progress = (currentKeyIndex + 1) + " / " + keyNames.length;
			int progX = (lcdWidth - fm.stringWidth(progress)) / 2;
			int progY = (int) (lcdHeight * 0.85);
			g.drawString(progress, progX, progY);

			g.dispose();

			// Convert BufferedImage to RGB565 byte array
			int[] data = new int[lcdWidth * lcdHeight];
			img.getRGB(0, 0, lcdWidth, lcdHeight, data, 0, lcdWidth);

			byte[] frame = new byte[lcdWidth * lcdHeight * 2];
			int W = lcdWidth;
			int H = lcdHeight;
			if (screenRotation == 0) {
				for (int i = 0; i < data.length; i++) {
					byte R = (byte) (data[i] >> 16);
					byte G = (byte) (data[i] >> 8);
					byte B = (byte) (data[i]);

					R = (byte) (R >> 3);
					G = (byte) (G >> 2);
					B = (byte) (B >> 3);
					short tmp = (short) (R << 11 & 0xF800
							| G << 5 & 0x07E0
							| B & 0x001f);

					frame[2 * i] = (byte) (tmp & 0x00FF);
					frame[2 * i + 1] = (byte) ((tmp >> 8) & 0x00FF);
				}
			} else {
				for (int y = 0; y < H; y++) {
					for (int x = 0; x < W; x++) {
						int rgb = data[y * W + x];
						byte R = (byte) (rgb >> 16);
						byte G = (byte) (rgb >> 8);
						byte B = (byte) (rgb);

						R = (byte) (R >> 3);
						G = (byte) (G >> 2);
						B = (byte) (B >> 3);
						short tmp = (short) (R << 11 & 0xF800
								| G << 5 & 0x07E0
								| B & 0x001f);

						int dest_idx;
						if (screenRotation == 1) {
							dest_idx = x * H + (H - 1 - y);
						} else if (screenRotation == 2) {
							dest_idx = (H - 1 - y) * W + (W - 1 - x);
						} else { // 3
							dest_idx = (W - 1 - x) * H + y;
						}

						frame[2 * dest_idx] = (byte) (tmp & 0x00FF);
						frame[2 * dest_idx + 1] = (byte) ((tmp >> 8) & 0x00FF);
					}
				}
			}

			// Send to SDL
			if (sdl.frame != null) {
				sdl.frame.write(frame);
				sdl.frame.flush();
			} else {
				System.err.println("Cannot send wizard frame: sdl.frame is null");
			}
		} catch (Throwable t) {
			System.err.println("Exception in drawConfigScreen: " + t.getMessage());
			t.printStackTrace();
		}
	}

	private void saveKeyConfigFile() {
		String keyfile = "Key_" + screenRotation + ".txt";
		File file = new File(keyfile);
		try {
			java.io.BufferedWriter writer = new java.io.BufferedWriter(new java.io.FileWriter(file));
			for (int i = 0; i < keyNames.length; i++) {
				writer.write(keyNames[i] + "=" + configuredKeys[i]);
				writer.newLine();
			}
			writer.close();
			System.out.println("Saved key settings to: " + keyfile);

			// Update the fields in Anbu object
			for (int i = 0; i < keyNames.length; i++) {
				keyMap.put(keyNames[i], configuredKeys[i]);
			}

		} catch (Exception e) {
			System.err.println("Failed to save key settings: " + e.getMessage());
		}
	}

	private boolean isValidHotkey(int keycode) {
		return keycode == 9 || keycode == 55 || keycode == 100 || keycode == 117 || keycode == 51 || keycode == 49
				|| keycode == 13;
	}

	private void handleConfigKey(int code) {
		if (currentKeyIndex < keyNames.length) {
			configuredKeys[currentKeyIndex] = code;
			System.out.println("Key " + keyNames[currentKeyIndex] + " configured to: " + code);
			currentKeyIndex++;
			if (currentKeyIndex >= keyNames.length) {
				configuringKeys = false;
			}
		}
	}

	private void settingsChanged() {
		fps = Integer.parseInt(config.settings.get("fps"));
		if (fps > 0) {
			fps = 1000 / fps;
		}

		String phone = config.settings.get("phone");
		/*
		 * useNokiaControls = false;
		 * useSiemensControls = false;
		 * useMotorolaControls = false;
		 * Mobile.nokia = false;
		 * Mobile.siemens = false;
		 * Mobile.motorola = false;
		 */
		useFlag = 0;
		if (phone.equals("n")) {
			/* Mobile.nokia = true; useNokiaControls = true; */ useFlag = 1;
		} else if (phone.equals("e")) {
			/* Mobile.nokia = true; useNokiaControls = true; */ useFlag = 2;
		} else if (phone.equals("s")) {
			/* Mobile.siemens = true; useSiemensControls = true; */ useFlag = 3;
		} else if (phone.equals("m")) {
			/* Mobile.motorola = true; useMotorolaControls = true; */ useFlag = 4;
		}

		screenRotation = Integer.parseInt(config.settings.getOrDefault("rotation_" + lcdWidth + "x" + lcdHeight, "0"));
		speedMultiplier = Float.parseFloat(config.settings.getOrDefault("speedMultiplier", "1.2"));
		org.recompile.mobile.Mobile.setSpeedMultiplier(speedMultiplier);
		showKey = Boolean.parseBoolean(config.settings.getOrDefault("showKey", "false"));
		try {
			showFpsPosition = Integer.parseInt(config.settings.getOrDefault("showFpsPosition", "0"));
		} catch (Exception e) {
			showFpsPosition = 0;
		}
		try {
			IncCharWidth = Integer.parseInt(config.settings.getOrDefault("IncCharWidth", "0"));
			if (IncCharWidth < 0)
				IncCharWidth = 0;
			if (IncCharWidth > 20)
				IncCharWidth = 20;
		} catch (Exception e) {
			IncCharWidth = 0;
		}
		// set to font.IncCharWidth of current game
		applyIncCharWidth(IncCharWidth);
		org.recompile.mobile.Mobile.runInBackground = Boolean
				.parseBoolean(config.settings.getOrDefault("runInBackground", "false"));
	}

	private class SDL {
		private Timer keytimer;
		private TimerTask keytask;

		private Process proc;
		private InputStream keys;
		public volatile OutputStream frame;
		public volatile boolean restarting = false;
		// public BufferedReader processErrorOutput;

		public void start() {
			try {
				int width = (screenRotation == 1 || screenRotation == 3) ? lcdHeight : lcdWidth;
				int height = (screenRotation == 1 || screenRotation == 3) ? lcdWidth : lcdHeight;

				StringBuilder sb = new StringBuilder();
				for (int i = 0; i < org.recompile.mobile.Mobile.sessions.size(); i++) {
					if (i > 0)
						sb.append("|");
					sb.append(org.recompile.mobile.Mobile.sessions.get(i).appName);
				}
				String sessionsNames = sb.toString();

				String[] args = {
						"./sdl_interface",
						String.valueOf(width),
						String.valueOf(height),
						String.valueOf(scaleQuality),
						String.valueOf(screenRotation),
						String.valueOf(speedMultiplier),
						String.valueOf(showKey ? 1 : 0),
						String.valueOf(showFpsPosition),
						String.valueOf(org.recompile.mobile.Mobile.runInBackground ? 1 : 0),
						String.valueOf(org.recompile.mobile.Mobile.activeSessionIndex),
						String.valueOf(org.recompile.mobile.Mobile.sessions.size()),
						sessionsNames,
						String.valueOf(IncCharWidth)
				};

				ProcessBuilder processBuilder = new ProcessBuilder(args);
				processBuilder.redirectOutput(ProcessBuilder.Redirect.INHERIT);

				proc = processBuilder.start();

				// Luồng xuất chuẩn — lấy phím nhập từ giao diện
				// keys = proc.getInputStream(); // miyoo mini/x64-linux
				keys = proc.getErrorStream(); // gkdminiplus
				// Trước hết xóa dữ liệu trong luồng lỗi
				InputStreamReader eisr = new InputStreamReader(keys);
				BufferedReader procErrorOutput = new BufferedReader(eisr);
				String output;
				while (procErrorOutput.ready() && (output = procErrorOutput.readLine()) != null) {
					// System.out.println(output);
				}

				// Luồng đầu vào — gửi khung hình tới giao diện
				frame = proc.getOutputStream();

				// Luồng lỗi chuẩn
				// InputStream errorStream = proc.getErrorStream();
				/*
				 * InputStream errorStream = proc.getInputStream();
				 * InputStreamReader eisr = new InputStreamReader(errorStream);
				 * processErrorOutput = new BufferedReader(eisr);
				 * 
				 * String output;
				 * System.out.println(">>>sdl interface err");
				 * while (processErrorOutput.ready() && (output = processErrorOutput.readLine())
				 * != null) {
				 * System.out.println(output);
				 * }
				 * System.out.println("sdl interface err<<<");
				 */

				keytimer = new Timer();
				keytask = new SDLKeyTimerTask();
				keytimer.schedule(keytask, 0, 5); // Làm mới 5 ms

				freeFrameBuffers.clear();
				pendingFrameBuffers.clear();
				for (int i = 0; i < 3; i++) {
					freeFrameBuffers.add(new int[lcdWidth * lcdHeight]);
				}

				renderThread = new Thread(new Runnable() {
					public void run() {
						try {
							while (!Thread.currentThread().isInterrupted()) {
								int[] data = pendingFrameBuffers.take();
								try {
									processAndSendFrame(data);
								} finally {
									freeFrameBuffers.offer(data);
								}
							}
						} catch (InterruptedException e) {
							// Thread interrupted, exit gracefully
						} catch (Exception e) {
							System.err.println("Error in render thread: " + e.getMessage());
							e.printStackTrace();
						}
					}
				}, "Anbu-RenderThread");
				renderThread.setDaemon(true);
				renderThread.start();

			} catch (Exception e) {
				String errMsg = "Failed to start sdl_interface: " + e.getMessage();
				System.out.println(errMsg);
				CrashLogger.log("Anbu SDL", errMsg, e);
				System.exit(0);
			}
		}

		public void stop() {
			keytimer.cancel();
			if (renderThread != null) {
				renderThread.interrupt();
				try {
					renderThread.join(500);
				} catch (InterruptedException e) {
					Thread.currentThread().interrupt();
				}
				renderThread = null;
			}
			if (proc != null) {
				proc.destroy();
				try {
					proc.waitFor();
				} catch (InterruptedException e) {
					Thread.currentThread().interrupt();
				}
			}
			frame = null;
			keys = null;
		}

		public void restart() {
			restarting = true;
			stop();
			start();
			restarting = false;
			forceRepaint();
		}

		private class SDLKeyTimerTask extends TimerTask {
			private int bin;
			private byte[] din = new byte[6];
			private int count = 0;
			private int code = 0;
			private int mobikey;
			private int mobikeyN;
			private int x, y;
			private boolean press = false;

			public void run() {
				try // to read keys
				{
					keyReadLoop: while (true) {
						bin = keys.read();
						if (bin == -1) {
							return;
						}
						// ~ System.out.print(" "+bin);
						din[count] = (byte) (bin & 0xFF);
						count++;
						if (count == 5) {
							count = 0;
							// System.out.println(" ("+din[0]+") <- din[0]");

							switch (din[0] >>> 4) {
								case 0: // Chế độ phím
									code = (din[1] << 24) | (din[2] << 16) | (din[3] << 8) | din[4];
									boolean isPressed = din[0] % 2 != 0;

									if (code == 0x1B || code == -1 || code == 0x4000004a) {
										Mobile.destroy();
										sdl.stop();
										SdlMixerManager.shutdown();
										System.exit(0);
										return;
									}
									if (code == 12) {
										if (isPressed) {
											virtualKeyboard.toggleActive();
											forceRepaint();
										}
										continue keyReadLoop;
									}
									boolean justPressed = false;
									if (!isPressed) {
										// Key released
										if (code == lastPressedCode) {
											lastPressedCode = 0; // reset
										}
									} else {
										// Key pressed or repeated
										if (code != lastPressedCode) {
											lastPressedCode = code;
											justPressed = true;
										}
									}

									if (guideShowing) {
										return;
									}
									if (configuringKeys) {
										System.out.println("configuringKeys lastPressedCode: " + lastPressedCode
												+ " isPressed: " + isPressed);
										if (lastPressedCode != 0 && isPressed) {
											handleConfigKey(lastPressedCode);
										}
										return;
									}

									mobikey = getMobileKey(code, isPressed);
									break;
								case 2: // Chế độ Lệnh hệ thống (Command Mode)
								{
									int cmdId = din[1];
									int cmdVal = ((din[2] & 0xFF) << 16) | ((din[3] & 0xFF) << 8) | (din[4] & 0xFF);
									handleSdlCommand(cmdId, cmdVal);
								}
									return;
								case 3: // Bàn phím ảo - ký tự (Keyboard Char, 0x30)
								{
									char kbChar = (char) (din[1] & 0xFF);
									virtualKeyboard.insertChar(kbChar);
								}
									return;
								case 4: // Bàn phím ảo - hành động (Keyboard Action, 0x40)
								{
									int kbAction = din[1] & 0xFF;
									if (kbAction == 0) { // DEL
										virtualKeyboard.deleteChar();
									} else if (kbAction == 1) { // OK - close keyboard
										virtualKeyboard.handleOK();
									} else if (kbAction == 2) { // SHOW - C++ signals keyboard became active
										virtualKeyboard.setActive(true);
									} else if (kbAction == 3) { // HIDE - C++ signals keyboard closed
										virtualKeyboard.setActive(false);
									}
								}
									return;
								case 1: // Chế độ cảm ứng (chạm)
								{
									int rawX = ((din[1] & 0xFF) << 8) | (din[2] & 0xFF);
									int rawY = ((din[3] & 0xFF) << 8) | (din[4] & 0xFF);

									int canvasX = rawX;
									int canvasY = rawY;
									int W = lcdWidth;
									int H = lcdHeight;

									if (screenRotation == 1) { // 90 deg clockwise
										canvasX = rawY;
										canvasY = H - 1 - rawX;
									} else if (screenRotation == 2) { // 180 deg
										canvasX = W - 1 - rawX;
										canvasY = H - 1 - rawY;
									} else if (screenRotation == 3) { // 270 deg
										canvasX = W - 1 - rawY;
										canvasY = rawX;
									}

									if (canvasX < 0) canvasX = 0;
									if (canvasY < 0) canvasY = 0;
									if (canvasX >= W && W > 0) canvasX = W - 1;
									if (canvasY >= H && H > 0) canvasY = H - 1;

									boolean isTouchPressed = (din[0] & 0x01) != 0;

									MobilePlatform ap = Mobile.getActivePlatform();
									if (ap != null) {
										if (isTouchPressed) {
											if (!press) {
												ap.pointerPressed(canvasX, canvasY);
												press = true;
											} else {
												ap.pointerDragged(canvasX, canvasY);
											}
										} else {
											ap.pointerReleased(canvasX, canvasY);
											press = false;
										}
									}
								}
									return;
								/*
								 * case 1: mobikey = getMobileKeyPad(code); break;
								 * case 2: mobikey = getMobileKeyJoy(code); break;
								 */
								default:
									continue;
							}

							if (mobikey == 0) // Ignore events from keys not mapped to a phone keypad key
							{
								return;
							}

							mobikeyN = (mobikey + 64) & 0x7F; // Normalized value for indexing the pressedKeys array

							MobilePlatform ap = Mobile.getActivePlatform();
							if (din[0] % 2 == 0) {
								// Key released
								if (ap != null) ap.keyReleased(mobikey);
								pressedKeys[mobikeyN] = false;
							} else {
								// Key pressed or repeated
								if (ap != null) {
									if (pressedKeys[mobikeyN] == false) {
										ap.keyPressed(mobikey);
									} else {
										ap.keyRepeated(mobikey);
									}
								}
								pressedKeys[mobikeyN] = true;
							}

						}
					}
				} catch (Exception e) {
				}
			}
		} // timer
	} // sdl

	public static Anbu instance;
	public static Boolean hotKeyPress = false;
	public static volatile boolean menuWasShown = false;
	public static float speedMultiplier = 1.2f;
	public static Boolean showKey = false;
	public static int screenRotation = 0;
	public static volatile int leftJoyX = 0;
	public static volatile int leftJoyY = 0;
	public static volatile int rightJoyX = 0;
	public static volatile int rightJoyY = 0;

	public static final int[][] RESOLUTION_PRESETS = {
		{ 128, 128 },
		{ 128, 160 },
		{ 240, 320 },
		{ 320, 240 },
		{ 360, 640 },
		{ 640, 480 }
	};

	public void setLcdDimensions(int w, int h) {
		this.lcdWidth = w;
		this.lcdHeight = h;
		if (config != null) {
			this.screenRotation = Integer.parseInt(config.settings.getOrDefault("rotation_" + w + "x" + h, "0"));
		}
	}

	private void applyIncCharWidth(int value) {
	}

	public void onSessionSwitched() {
		guideShowing = false;
		java.util.Arrays.fill(pressedKeys, false);
		lastPressedCode = 0;
		org.recompile.mobile.MobilePlatform p = org.recompile.mobile.Mobile.getActivePlatform();
		if (p != null) {
			p.clearKeyStates();
			lcdWidth = p.lcdWidth;
			lcdHeight = p.lcdHeight;
			if (p.config != null) {
				config = p.config;
			}
			speedMultiplier = (float) p.getSpeedMultiplier();
			screenRotation = Integer
					.parseInt(config.settings.getOrDefault("rotation_" + lcdWidth + "x" + lcdHeight, "0"));
			IncCharWidth = Integer.parseInt(config.settings.getOrDefault("IncCharWidth", "0"));
		}
		GetConfigKey();
		configuringKeys = false;
		applyIncCharWidth(IncCharWidth);
		org.recompile.mobile.Mobile.saveStateFile();
		forceRepaint();
	}

	public static void forceRepaint() {
		final javax.microedition.lcdui.Display disp = org.recompile.mobile.Mobile.getActiveDisplay();
		if (disp != null && disp.getCurrent() != null) {
			javax.microedition.lcdui.Displayable current = disp.getCurrent();
			if (current instanceof javax.microedition.lcdui.Canvas) {
				((javax.microedition.lcdui.Canvas) current).repaint();
			} else {
				current.render();
			}
			try {
				disp.callSerially(new Runnable() {
					public void run() {
						javax.microedition.lcdui.Display d = org.recompile.mobile.Mobile.getActiveDisplay();
						if (d != null && d.getCurrent() != null) {
							javax.microedition.lcdui.Displayable c = d.getCurrent();
							if (c instanceof javax.microedition.lcdui.Canvas) {
								((javax.microedition.lcdui.Canvas) c).repaint();
							} else {
								c.render();
							}
						}
					}
				});
			} catch (Throwable ignored) {
			}
		}
		org.recompile.mobile.MobilePlatform ap = org.recompile.mobile.Mobile.getActivePlatform();
		if (ap != null && ap.painter != null) {
			ap.painter.run();
		}
	}

	private void handleSdlCommand(int cmdId, int value) {
		System.out.println("handleSdlCommand: cmdId=" + cmdId + ", value=" + value);
		switch (cmdId) {
			case 0x01: // CMD_OPEN_MENU
				guideShowing = true; // Block painter rendering loop
				org.recompile.mobile.Mobile.systemMenuOpen = true;
				org.recompile.mobile.SdlMixerManager.systemMute = true;
				org.recompile.mobile.SdlMixerManager tempMute = new org.recompile.mobile.SdlMixerManager();
				tempMute.sdlMixerSetVolume(0);
				tempMute.sdlMixerSetVolumeWav(0);
				java.util.Arrays.fill(pressedKeys, false);
				lastPressedCode = 0;
				Mobile.getPlatform().clearKeyStates();
				break;

			case 0x02: // CMD_CLOSE_MENU
				guideShowing = false; // Resume painter rendering loop
				org.recompile.mobile.Mobile.systemMenuOpen = false;
				org.recompile.mobile.SdlMixerManager.systemMute = false;
				org.recompile.mobile.SdlMixerManager tempRestore = new org.recompile.mobile.SdlMixerManager();
				tempRestore.sdlMixerSetVolume(soundLevel);
				tempRestore.sdlMixerSetVolumeWav(soundLevel);
				java.util.Arrays.fill(pressedKeys, false);
				lastPressedCode = 0;
				Mobile.getPlatform().clearKeyStates();
				forceRepaint();
				break;

			case 0x03: // CMD_SET_ROTATION
				screenRotation = value;
				org.recompile.mobile.MobilePlatform apRot = org.recompile.mobile.Mobile.getActivePlatform();
				if (apRot != null && apRot.config != null) {
					apRot.config.settings.put("rotation_" + apRot.lcdWidth + "x" + apRot.lcdHeight, String.valueOf(screenRotation));
					apRot.config.saveConfig();
				} else if (config != null) {
					config.settings.put("rotation_" + lcdWidth + "x" + lcdHeight, String.valueOf(screenRotation));
					config.saveConfig();
				}
				guideShowing = false;
				GetConfigKey();
				forceRepaint();
				org.recompile.mobile.Mobile.saveStateFile();
				break;

			case 0x04: // CMD_SET_SPEED
				float speed = value / 10.0f; // Decode speed factor
				speedMultiplier = speed;
				org.recompile.mobile.Mobile.setSpeedMultiplier(speed);
				org.recompile.mobile.MobilePlatform currentP = org.recompile.mobile.Mobile.getActivePlatform();
				if (currentP != null && currentP.config != null) {
					currentP.config.settings.put("speedMultiplier", String.valueOf(speed));
					currentP.config.saveConfig();
				} else if (config != null) {
					config.settings.put("speedMultiplier", String.valueOf(speed));
					config.saveConfig();
				}
				org.recompile.mobile.Mobile.saveStateFile();
				break;

			case 0x05: // CMD_SET_SHOW_KEY
				showKey = (value == 1);
				break;

			case 0x06: // CMD_SET_SHOW_FPS
				showFpsPosition = value;
				break;

			case 0x07: // CMD_SET_RUN_IN_BG
				org.recompile.mobile.Mobile.runInBackground = (value == 1);
				if (config != null) {
					config.settings.put("runInBackground", String.valueOf(value == 1));
					config.saveConfig();
				}
				break;

			case 0x08: // CMD_SWITCH_GAME
				if (value >= 0 && value < org.recompile.mobile.Mobile.sessions.size()
						&& value != org.recompile.mobile.Mobile.activeSessionIndex) {
					guideShowing = false;
					org.recompile.mobile.Mobile.switchToSession(value);
					forceRepaint();
				}
				break;

			case 0x09: // CMD_SET_SCALE_QUALITY
				scaleQuality = value;
				config.settings.put("scaleQuality", String.valueOf(scaleQuality));
				config.saveConfig();
				guideShowing = false;
				forceRepaint();
				break;

			case 0x10: // CMD_SET_RESOLUTION
				if (value >= 0 && value < RESOLUTION_PRESETS.length) {
					int newW = RESOLUTION_PRESETS[value][0];
					int newH = RESOLUTION_PRESETS[value][1];
					org.recompile.mobile.MobilePlatform ap = org.recompile.mobile.Mobile.getActivePlatform();
					if (ap != null) {
						boolean resChanged = (ap.lcdWidth != newW || ap.lcdHeight != newH);
						ap.lcdWidth = newW;
						ap.lcdHeight = newH;
						lcdWidth = newW;
						lcdHeight = newH;
						if (ap.config != null) {
							ap.config.settings.put("width", String.valueOf(newW));
							ap.config.settings.put("height", String.valueOf(newH));
							ap.config.saveConfig();
						}
						if (resChanged) {
							new Thread(new Runnable() {
								public void run() {
									OverlayText.show("Restarting...");
									org.recompile.mobile.Mobile.restartSession(org.recompile.mobile.Mobile.activeSessionIndex);
								}
							}).start();
						} else {
							forceRepaint();
							org.recompile.mobile.Mobile.saveStateFile();
						}
					}
				}
				break;

			case 0x0A: // CMD_KEY_CONFIG
				guideShowing = false;
				new Thread(new Runnable() {
					public void run() {
						configuringKeys = true;
						currentKeyIndex = 0;
						if (Mobile.getPlatform() != null && Mobile.getPlatform().loader != null) {
							if (!org.recompile.mobile.Mobile.runInBackground) {
								Mobile.getPlatform().loader.pause();
							} else {
								Mobile.getPlatform().pauseAudio();
								Mobile.getPlatform().clearKeyStates();
							}
						}
						runKeyConfigWizard();
						if (Mobile.getPlatform() != null && Mobile.getPlatform().loader != null) {
							if (!org.recompile.mobile.Mobile.runInBackground) {
								Mobile.getPlatform().loader.resume();
							} else {
								Mobile.getPlatform().resumeAudio();
							}
						}
						forceRepaint();
					}
				}).start();
				break;

			case 0x0B: // CMD_SET_MIN_CHAR_WIDTH
				IncCharWidth = value;
				applyIncCharWidth(IncCharWidth);
				config.settings.put("IncCharWidth", String.valueOf(IncCharWidth));
				config.saveConfig();
				break;

			case 0x0C: // CMD_RUN_NEW_GAME
				final int gameIdx = value;
				guideShowing = false;
				org.recompile.mobile.Mobile.systemMenuOpen = false;
				new Thread(new Runnable() {
					public void run() {
						try {
							File dir = new File(Mobile.getPlatform().rootPath);
							if (!dir.exists()) {
								dir = new File("./");
							}
							File[] files = dir.listFiles(new java.io.FilenameFilter() {
								public boolean accept(File d, String name) {
									return name.endsWith(".jar");
								}
							});
							if (files != null && gameIdx >= 0 && gameIdx < files.length) {
								java.util.Arrays.sort(files, new java.util.Comparator<File>() {
									public int compare(File f1, File f2) {
										return f1.getName().compareTo(f2.getName());
									}
								});
								String targetJar = files[gameIdx].getAbsolutePath();
								System.out
										.println("[Anbu] Launching new game from index " + gameIdx + ": " + targetJar);
								org.recompile.mobile.Mobile.loadAndSwitchToJar(targetJar);
							}
						} catch (Exception ex) {
							System.err.println("Error running new game: " + ex.getMessage());
							ex.printStackTrace();
						}
					}
				}).start();
				break;

			case 0x0D: // CMD_GENERATE_ICON
				final int iconGameIdx = value;
				iconExecutor.submit(new Runnable() {
					public void run() {
						try {
							File dir = new File(Mobile.getPlatform().rootPath);
							if (!dir.exists()) {
								dir = new File("./");
							}
							File[] files = dir.listFiles(new java.io.FilenameFilter() {
								public boolean accept(File d, String name) {
									return name.endsWith(".jar");
								}
							});
							if (files != null && iconGameIdx >= 0 && iconGameIdx < files.length) {
								java.util.Arrays.sort(files, new java.util.Comparator<File>() {
									public int compare(File f1, File f2) {
										return f1.getName().compareTo(f2.getName());
									}
								});
								String targetJar = files[iconGameIdx].getAbsolutePath();
								System.out.println(
										"[Anbu] Generating icon for game index " + iconGameIdx + ": " + targetJar);
								org.recompile.mobile.MIDletLoader loader = new org.recompile.mobile.MIDletLoader(
										new java.net.URL[] { files[iconGameIdx].toURI().toURL() }, targetJar,
										files[iconGameIdx].getName());
								checkAndSaveMIDletIcon(targetJar, loader);
							}
						} catch (Throwable ex) {
							System.err.println("Error generating icon: " + ex.getMessage());
						}
					}
				});
				break;

			case 0x0E: // CMD_CLOSE_GAME_SESSION
				final int sessIdxToClose = value;
				new Thread(new Runnable() {
					public void run() {
						org.recompile.mobile.Mobile.closeSession(sessIdxToClose);
					}
				}).start();
				break;

			case 0x0F: // CMD_DELETE_GAME_FILE
				final int delGameIdx = value;
				new Thread(new Runnable() {
					public void run() {
						try {
							File dir = new File(Mobile.getPlatform().rootPath);
							if (!dir.exists()) dir = new File("./");
							File[] files = dir.listFiles(new java.io.FilenameFilter() {
								public boolean accept(File d, String name) {
									return name.endsWith(".jar");
								}
							});
							if (files != null && delGameIdx >= 0 && delGameIdx < files.length) {
								java.util.Arrays.sort(files, new java.util.Comparator<File>() {
									public int compare(File f1, File f2) {
										return f1.getName().compareTo(f2.getName());
									}
								});
								File jarToDelete = files[delGameIdx];
								String targetFilename = jarToDelete.getName();

								// Check if this game is currently running in any session
								for (int i = 0; i < Mobile.sessions.size(); i++) {
									String sessFilename = new File(Mobile.sessions.get(i).jarPath).getName();
									if (sessFilename.equalsIgnoreCase(targetFilename)) {
										System.out.println("[Anbu] Game to delete is currently running. Closing session " + i);
										Mobile.closeSession(i);
										break;
									}
								}

								String baseName = targetFilename;
								int lastDot = targetFilename.lastIndexOf('.');
								if (lastDot > 0) baseName = targetFilename.substring(0, lastDot);

								System.out.println("[Anbu] Deleting JAR file: " + jarToDelete.getAbsolutePath());
								if (jarToDelete.exists()) jarToDelete.delete();

								File tmpBmp = new File("/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/tmp/" + baseName + ".bmp");
								if (tmpBmp.exists()) tmpBmp.delete();

								File boxPng = new File("/mnt/mmc/MUOS/info/catalogue/Java J2ME/box/" + baseName + ".png");
								if (boxPng.exists()) boxPng.delete();
							}
						} catch (Exception ex) {
							System.err.println("Error deleting game file: " + ex.getMessage());
							ex.printStackTrace();
						}
					}
				}).start();
				break;

			case 0x20: // CMD_LEFT_JOY_X
				leftJoyX = (value << 8) >> 8;
				break;
			case 0x21: // CMD_LEFT_JOY_Y
				leftJoyY = (value << 8) >> 8;
				break;
			case 0x22: // CMD_RIGHT_JOY_X
				rightJoyX = (value << 8) >> 8;
				break;
			case 0x23: // CMD_RIGHT_JOY_Y
				rightJoyY = (value << 8) >> 8;
				break;
		}
	}

	private int getMobileKey(int keycode, boolean isPressed) {
		if (isPressed) {
			if (showKey)
				OverlayText.show("Mã phím:" + keycode);
			// System.out.println("Mã phím:" + keycode);
		}

		if (keycode == keyMap.get("Up")) {
			return Mobile.NOKIA_UP;
		}
		if (keycode == keyMap.get("Down")) {
			return Mobile.NOKIA_DOWN;
		}
		if (keycode == keyMap.get("Left")) {
			return Mobile.NOKIA_LEFT;
		}

		if (keycode == keyMap.get("Right")) {
			return Mobile.NOKIA_RIGHT;
		}

		else if (keycode == keyMap.get("Num1")) {
			return Mobile.KEY_NUM1;
		} else if (keycode == keyMap.get("Num3")) {
			return Mobile.KEY_NUM3;
		} else if (keycode == keyMap.get("Num7")) {
			return Mobile.KEY_NUM7;
		} else if (keycode == keyMap.get("Num9")) {
			return Mobile.KEY_NUM9;
		} else if (keycode == keyMap.get("SoftL")) {
			return Mobile.NOKIA_SOFT1;
		} else if (keycode == keyMap.get("SoftR"))
			return Mobile.NOKIA_SOFT2;
		else if (keycode == keyMap.get("KeyPound"))
			return Mobile.KEY_POUND;
		else if (keycode == keyMap.get("KeyStar")) {
			return Mobile.KEY_STAR;
		} else if (keycode == keyMap.get("OK"))
			return Mobile.NOKIA_SOFT3;
		else if (keycode == keyMap.get("Num0")) {
			return Mobile.KEY_NUM0;
		}
		return 0;
	}
	/*
	 * private void ScreenRotation(boolean next) {
	 * if (next) {
	 * screenRotation++;
	 * } else {
	 * screenRotation--;
	 * }
	 * if (screenRotation < 0)
	 * screenRotation = 3;
	 * else if (screenRotation > 3)
	 * screenRotation = 0;
	 * if (configuringKeys) {
	 * configCancelled = true;
	 * configuringKeys = false;
	 * try {
	 * Thread.sleep(100);
	 * } catch (Exception e) {
	 * }
	 * }
	 * 
	 * config.settings.put("rotation_" + lcdWidth + "x" + lcdHeight,
	 * String.valueOf(screenRotation));
	 * config.saveConfig();
	 * 
	 * sdl.restart();
	 * GetConfigKey();
	 * if (configuringKeys) {
	 * new Thread(new Runnable() {
	 * public void run() {
	 * if (Mobile.getPlatform() != null && Mobile.getPlatform().loader != null) {
	 * Mobile.getPlatform().loader.pause();
	 * }
	 * runKeyConfigWizard();
	 * if (Mobile.getPlatform() != null && Mobile.getPlatform().loader != null) {
	 * Mobile.getPlatform().loader.resume();
	 * }
	 * }
	 * }).start();
	 * }
	 * }
	 */}
