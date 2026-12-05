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
import java.lang.reflect.Field;
import java.lang.reflect.Modifier;
import javax.microedition.lcdui.Display;
import javax.microedition.lcdui.Displayable;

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
		String embedded = System.getenv("FREEJ2ME_EMBEDDED");
		if (!"1".equals(embedded)) {
			String err = "Lỗi khởi chạy: FreeJ2ME bắt buộc phải được khởi chạy thông qua chương trình C++ (./sdl_interface <game.jar>).";
			System.err.println(err);
			CrashLogger.log("Security / Launch Error", err);
			System.exit(1);
		}

		System.setOut(System.err);
		SessionLogger.init();
		SessionLogger.log("SYS_START", "Runtime", "FreeJ2ME Java runtime started.");

		Thread.setDefaultUncaughtExceptionHandler(new Thread.UncaughtExceptionHandler() {
			public void uncaughtException(Thread t, Throwable e) {
				SessionLogger.log("CRASH_ERROR", "Thread-" + t.getName(), "Uncaught exception in thread", e);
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
	private volatile String configDuplicateKeyName = null;
	private volatile long configDuplicateWarningTime = 0;
	private int currentKeyIndex = 0;
	private final String[] keyNames = {
			"Up", "Down", "Left", "Right", "OK",
			"SoftL", "SoftR", "Num0", "KeyStar", "KeyPound", "Num1", "Num3", "Num7", "Num9",
	};
	private final int[] configuredKeys = new int[keyNames.length];
	private int lastPressedCode = 0;
	private int scaleQuality = 1;

	private SDLConfig config;
	private int fps = 16;
	private int showfps = 0;
	public static int showFpsPosition = 0;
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

		String embedded = System.getenv("FREEJ2ME_EMBEDDED");
		if (!"1".equals(embedded)) {
			String err = "Lỗi khởi chạy: FreeJ2ME bắt buộc phải được khởi chạy thông qua chương trình C++ (./sdl_interface <game.jar>).";
			System.err.println(err);
			CrashLogger.log("Security / Launch Error", err);
			System.exit(1);
		}

		if (args.length < 1) {
			String err = "Số lượng tham số không đúng (yêu cầu ít nhất 1 tham số: <jarPath> [width] [height] [soundLevel])";
			System.out.println(err);
			CrashLogger.log("Anbu Initialization", err);
			System.exit(0);
		}

		lcdWidth = (args.length > 1) ? Integer.parseInt(args[1]) : 320;
		lcdHeight = (args.length > 2) ? Integer.parseInt(args[2]) : 240;
		soundLevel = (args.length > 3) ? Integer.parseInt(args[3]) : 100;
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

		java.io.File initialJarFile = new java.io.File(args[0]).getAbsoluteFile();
		java.io.File initialParentDir = initialJarFile.getParentFile();
		String initialRootPath = initialParentDir != null ? initialParentDir.getAbsolutePath() : ".";
		if (!initialRootPath.endsWith("/") && !initialRootPath.endsWith("\\")) {
			initialRootPath += "/";
		}
		initialRootPath = initialRootPath.replace('\\', '/');
		Mobile.globalRootPath = initialRootPath;
		Mobile.getPlatform().rootPath = initialRootPath;
		Mobile.getPlatform().gameFileDir = initialRootPath;
		javax.microedition.midlet.MIDlet.gameFileDir = initialRootPath;

		config = new SDLConfig();
		config.init(appname);
		if (Mobile.getActivePlatform() != null) {
			Mobile.getActivePlatform().config = config;
			Mobile.getActivePlatform().appName = appname;
		}
		settingsChanged();
		GetConfigKey();
		String sqVal = SDLConfig.getGlobal("scaleQuality_" + lcdWidth + "x" + lcdHeight,
				SDLConfig.getGlobal("scaleQuality", "1"));
		try {
			scaleQuality = Integer.parseInt(sqVal);
			if (scaleQuality < 0 || scaleQuality >= 4) scaleQuality = 1;
		} catch (Throwable ignored) {
			scaleQuality = 1;
		}

		// au.start(soundLevel);
		// canvas=new BufferedImage(lcdWidth, lcdHeight, BufferedImage.TYPE_INT_ARGB);
		// gc=canvas.createGraphics();

		painter = new Runnable() {
			// Physical LCD is 60 Hz: never present more than 60 frames/s to sdl_interface,
			// regardless of Speed Hack (game logic still runs at speed x).
			private static final long PRESENT_PERIOD_NS = 16_666_667L;
			private static final long PRESENT_SLACK_NS = 2_000_000L;
			private long nextPresentNs = 0L;
			private final java.util.concurrent.atomic.AtomicBoolean deferredPending = new java.util.concurrent.atomic.AtomicBoolean(false);
			private final java.util.concurrent.ScheduledExecutorService deferExec =
					java.util.concurrent.Executors.newSingleThreadScheduledExecutor(r -> {
						Thread t = new Thread(r, "Anbu-PresentDefer");
						t.setDaemon(true);
						return t;
					});

			private void scheduleTrailingFrame(long delayNs) {
				if (!deferredPending.compareAndSet(false, true)) {
					return;
				}
				final Runnable self = this;
				deferExec.schedule(() -> {
					deferredPending.set(false);
					// Level 3B frames are flushed by the game thread itself (avoid partial cmd buffers)
					if (!org.recompile.mobile.Gpu2dCommandBuffer.hasPendingFrame()) {
						self.run();
					}
				}, Math.max(1_000_000L, delayNs), java.util.concurrent.TimeUnit.NANOSECONDS);
			}

			public void run() {
				if (popupShowing || guideShowing) {
					return;
				}
				synchronized (this) {
					long nowNs = System.nanoTime();
					if (nextPresentNs != 0L && nowNs < nextPresentNs - PRESENT_SLACK_NS) {
						scheduleTrailingFrame(nextPresentNs - nowNs);
						return;
					}
					if (nextPresentNs == 0L || nowNs - nextPresentNs > PRESENT_PERIOD_NS) {
						nextPresentNs = nowNs + PRESENT_PERIOD_NS;
					} else {
						nextPresentNs += PRESENT_PERIOD_NS;
					}
					presentFrame();
				}
			}

			private void presentFrame() {
				try {
					MobilePlatform ap = Mobile.getActivePlatform();
					int curLcdW = (ap != null) ? ap.lcdWidth : lcdWidth;
					int curLcdH = (ap != null) ? ap.lcdHeight : lcdHeight;
					lcdWidth = curLcdW;
					lcdHeight = curLcdH;

					// Level 3B Modular GPU 2D Batch Renderer fast path (0x55 0xAC)
					if (org.recompile.mobile.Gpu2dCommandBuffer.hasPendingFrame()) {
						int cmdSlot = org.recompile.mobile.Gpu2dCommandBuffer.commitToShm();
						if (cmdSlot >= 0 && sdl.frame != null) {
							long nowFpsTime = System.currentTimeMillis();
							fpsCount++;
							if (nowFpsTime - lastFpsMeasureTime >= 1000) {
								currentFps = fpsCount;
								fpsCount = 0;
								lastFpsMeasureTime = nowFpsTime;
							}
							byte[] cmdHdr = new byte[8];
							cmdHdr[0] = (byte) 0x55;
							cmdHdr[1] = (byte) 0xAC;
							cmdHdr[2] = (byte) ((curLcdW >> 8) & 0xFF);
							cmdHdr[3] = (byte) (curLcdW & 0xFF);
							cmdHdr[4] = (byte) ((curLcdH >> 8) & 0xFF);
							cmdHdr[5] = (byte) (curLcdH & 0xFF);
							cmdHdr[6] = (byte) (screenRotation & 0xFF);
							cmdHdr[7] = (byte) (cmdSlot & 0xFF);
							synchronized (sdl) {
								sdl.frame.write(cmdHdr, 0, 8);
								sdl.frame.flush();
							}
							return;
						}
					}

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

		// Start SDL interface immediately so loading.bmp displays as early as possible
		sdl.start();

		Mobile.getPlatform().setPainter(painter);
		System.out.println("Tệp jar:" + args[0]);
		if (Mobile.getPlatform().loadJar(args[0])) {
			// Extract and save MIDlet icon to box art directory asynchronously in
			// background
			final String jarToSave = args[0];
			final org.recompile.mobile.MIDletLoader loaderToSave = Mobile.getPlatform().loader;
			iconExecutor.submit(new Runnable() {
				public void run() {
					checkAndSaveMIDletIcon(jarToSave, loaderToSave);
				}
			});

			// Synchronize lcdWidth & lcdHeight after loadJar (which may have loaded custom
			// width & height from game.conf)
			if (Mobile.getPlatform() != null) {
				lcdWidth = Mobile.getPlatform().lcdWidth;
				lcdHeight = Mobile.getPlatform().lcdHeight;
				screenRotation = Integer
						.parseInt(SDLConfig.getGlobal("rotation_" + lcdWidth + "x" + lcdHeight, "0"));
				scaleQuality = Integer
						.parseInt(SDLConfig.getGlobal("scaleQuality_" + lcdWidth + "x" + lcdHeight,
								SDLConfig.getGlobal("scaleQuality", "1")));
			}

			if (configuringKeys) {
				runKeyConfigWizard();
			}

			// Run jar
			if (!Mobile.getPlatform().runJar()) {
				String errMsg = "Failed to run JAR: " + args[0];
				System.out.println(errMsg);
				CrashLogger.log("Anbu RunJar", errMsg);
				sdl.stop();
				System.exit(0);
			}
		} else {
			String errMsg = "Couldn't load JAR: " + args[0];
			System.out.println(errMsg);
			CrashLogger.log("Anbu LoadJar", errMsg);
			sdl.stop();
			System.exit(0);
		}
	}

	private byte[] reusableFrameBytes;

	// Double-buffered POSIX Shared Memory framebuffer (fast path for GLES 3.2 sdl_interface)
	private static final int SHM_SLOT_BYTES = 2 * 1024 * 1024;
	private static final int SHM_SLOT_INTS = SHM_SLOT_BYTES / 4;
	private static final int SHM_TOTAL_BYTES = SHM_SLOT_BYTES * 2;
	private boolean shmInitAttempted = false;
	private java.io.RandomAccessFile shmRaf = null;
	private java.nio.MappedByteBuffer shmBuffer = null;
	private java.nio.IntBuffer shmIntBuffer = null;
	private int shmSlot = 0;
	private final byte[] shmHeaderBytes = new byte[8];

	private void ensureSharedMemoryInitialized() {
		if (shmInitAttempted) {
			return;
		}
		shmInitAttempted = true;
		String shmPath = System.getenv("FREEJ2ME_SHM_PATH");
		if (shmPath == null || shmPath.isEmpty()) {
			return;
		}
		try {
			shmRaf = new java.io.RandomAccessFile(shmPath, "rw");
			shmBuffer = shmRaf.getChannel().map(java.nio.channels.FileChannel.MapMode.READ_WRITE, 0, SHM_TOTAL_BYTES);
			shmBuffer.order(java.nio.ByteOrder.nativeOrder());
			shmIntBuffer = shmBuffer.asIntBuffer();
			System.err.println("[SHM] Attached to shared memory framebuffer: " + shmPath);
		} catch (Throwable t) {
			System.err.println("[SHM] Failed to map shared memory (" + shmPath + "), using pipe fallback: " + t.getMessage());
			shmBuffer = null;
			shmIntBuffer = null;
			if (shmRaf != null) {
				try { shmRaf.close(); } catch (Exception ignored) {}
				shmRaf = null;
			}
		}
	}

	private byte[] getFrameBytesBuffer(int size) {
		if (reusableFrameBytes == null || reusableFrameBytes.length != size) {
			reusableFrameBytes = new byte[size];
		}
		return reusableFrameBytes;
	}

	private void processAndSendFrame(int[] data) {
		try {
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

			MobilePlatform ap = Mobile.getActivePlatform();
			int W = (ap != null) ? ap.lcdWidth : lcdWidth;
			int H = (ap != null) ? ap.lcdHeight : lcdHeight;
			if (data == null || data.length != W * H) {
				return;
			}

			ensureSharedMemoryInitialized();
			if (shmIntBuffer != null && data.length <= SHM_SLOT_INTS) {
				int slot = (shmSlot ^= 1);
				shmIntBuffer.position(slot * SHM_SLOT_INTS);
				shmIntBuffer.put(data, 0, data.length);

				// 8-byte SHM frame notification (0x55 0xAB): raw W, raw H, rotation, slot index
				// GPU OpenGL ES 3.2 shader handles ARGB->RGBA swizzle and rotation at zero CPU cost.
				shmHeaderBytes[0] = (byte) 0x55;
				shmHeaderBytes[1] = (byte) 0xAB;
				shmHeaderBytes[2] = (byte) ((W >> 8) & 0xFF);
				shmHeaderBytes[3] = (byte) (W & 0xFF);
				shmHeaderBytes[4] = (byte) ((H >> 8) & 0xFF);
				shmHeaderBytes[5] = (byte) (H & 0xFF);
				shmHeaderBytes[6] = (byte) (screenRotation & 0xFF);
				shmHeaderBytes[7] = (byte) (slot & 0xFF);

				if (sdl.frame != null) {
					synchronized (sdl) {
						sdl.frame.write(shmHeaderBytes, 0, 8);
						sdl.frame.flush();
					}
				} else if (!sdl.restarting) {
					throw new java.io.IOException("SDL frame stream is null");
				}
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
				synchronized (sdl) {
					sdl.frame.write(frameBytes, 0, 8 + numBytes);
					sdl.frame.flush();
				}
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

			File tmpPart = new File(file.getAbsolutePath() + ".tmp");
			try (java.io.FileOutputStream fos = new java.io.FileOutputStream(tmpPart)) {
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
				fos.flush();
			}
			if (tmpPart.exists()) {
				if (file.exists()) {
					file.delete();
				}
				tmpPart.renameTo(file);
			}
			return true;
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
		// Load standard mapping values for handheld gamepad
		keyMap.put("Up", 0x40000052);
		keyMap.put("Down", 0x40000051);
		keyMap.put("Left", 0x40000050);
		keyMap.put("Right", 0x4000004F);
		keyMap.put("OK", 119); // 'w' -> Button A (Action / OK / Num5)
		keyMap.put("SoftL", 101); // 'q' -> Button Y (Softkey Left / Menu)
		keyMap.put("SoftR", 114); // '\r' -> Button X (Softkey Right)
		keyMap.put("Num0", 48); // '0' -> Button B (Num0 / Back)
		keyMap.put("KeyStar", 113); // 'e' -> Select (Key *)
		keyMap.put("KeyPound", 13); // 'r' -> Start (Key #)
		keyMap.put("Num1", 55); // '1' -> L1
		keyMap.put("Num3", 57); // '3' -> R1
		keyMap.put("Num7", 49); // '7' -> L2
		keyMap.put("Num9", 51); // '9' -> R2
	}

	private void runKeyConfigWizard() {
		System.out.println("Starting key configuration wizard...");
		popupShowing = true;
		menuWasShown = true;
		org.recompile.mobile.Mobile.systemMenuOpen = true;
		configCancelled = false;
		configDuplicateKeyName = null;
		configDuplicateWarningTime = 0;
		java.util.Arrays.fill(configuredKeys, 0);
		lastPressedCode = 0;
		while (configuringKeys && currentKeyIndex < keyNames.length) {
			drawConfigScreen();
			try {
				Thread.sleep(30);
			} catch (InterruptedException e) {
				// ignore
			}
		}
		if (!configCancelled && currentKeyIndex >= keyNames.length) {
			saveKeyConfigFile();
		} else {
			System.out.println("Key configuration cancelled, not saving.");
		}
		popupShowing = false;
		org.recompile.mobile.Mobile.systemMenuOpen = false;
		configuringKeys = false;
	}

	private String getKeyDisplayName(String key) {
		switch (key) {
			case "Up":
				return "LÊN (UP)";
			case "Down":
				return "XUỐNG (DOWN)";
			case "Left":
				return "TRÁI (LEFT)";
			case "Right":
				return "PHẢI (RIGHT)";
			case "OK":
				return "CHỌN / OK (5)";
			case "Num1":
				return "PHÍM SỐ 1";
			case "Num3":
				return "PHÍM SỐ 3";
			case "Num7":
				return "PHÍM SỐ 7";
			case "Num9":
				return "PHÍM SỐ 9";
			case "Num0":
				return "PHÍM SỐ 0";
			case "SoftL":
				return "MỀM TRÁI (SOFT 1)";
			case "SoftR":
				return "MỀM PHẢI (SOFT 2)";
			case "KeyStar":
				return "PHÍM SAO (*)";
			case "KeyPound":
				return "PHÍM THĂNG (#)";
			default:
				return key.toUpperCase();
		}
	}

	private String getKeyDescription(String key) {
		switch (key) {
			case "Up":
				return "Di chuyển lên / Nhảy";
			case "Down":
				return "Di chuyển xuống / Ngồi";
			case "Left":
				return "Di chuyển sang trái";
			case "Right":
				return "Di chuyển sang phải";
			case "OK":
				return "Hành động / Bắn / Đồng ý";
			case "Num1":
				return "Hành động phụ 1 (Góc trên trái)";
			case "Num3":
				return "Hành động phụ 3 (Góc trên phải)";
			case "Num7":
				return "Hành động phụ 7 (Góc dưới trái)";
			case "Num9":
				return "Hành động phụ 9 (Góc dưới phải)";
			case "Num0":
				return "Phím số 0 / Đổi vũ khí";
			case "SoftL":
				return "Phím chọn bên trái (Menu / Tùy chọn)";
			case "SoftR":
				return "Phím chọn bên phải (Quay lại / Thoát)";
			case "KeyStar":
				return "Phím Sao (*) / Tạm dừng";
			case "KeyPound":
				return "Phím Thăng (#) / Khóa phím";
			default:
				return "";
		}
	}

	private void drawConfigScreen() {
		try {
			MobilePlatform ap = Mobile.getActivePlatform();
			int targetW = (ap != null) ? ap.lcdWidth : lcdWidth;
			int targetH = (ap != null) ? ap.lcdHeight : lcdHeight;
			BufferedImage img = new BufferedImage(targetW, targetH, BufferedImage.TYPE_INT_RGB);
			java.awt.Graphics2D g = img.createGraphics();

			// Enable high quality rendering hints
			g.setRenderingHint(java.awt.RenderingHints.KEY_ANTIALIASING, java.awt.RenderingHints.VALUE_ANTIALIAS_ON);
			g.setRenderingHint(java.awt.RenderingHints.KEY_TEXT_ANTIALIASING,
					java.awt.RenderingHints.VALUE_TEXT_ANTIALIAS_ON);
			g.setRenderingHint(java.awt.RenderingHints.KEY_RENDERING, java.awt.RenderingHints.VALUE_RENDER_QUALITY);

			// Background Gradient
			java.awt.GradientPaint bgGradient = new java.awt.GradientPaint(
					0, 0, new java.awt.Color(15, 18, 28),
					0, targetH, new java.awt.Color(26, 32, 48));
			g.setPaint(bgGradient);
			g.fillRect(0, 0, targetW, targetH);

			// Main Card Panel
			int cardMarginX = Math.max(4, (int) (targetW * 0.05));
			int cardMarginY = Math.max(4, (int) (targetH * 0.04));
			int cardW = targetW - cardMarginX * 2;
			int cardH = targetH - cardMarginY * 2;
			int cardArc = Math.max(6, (int) (Math.min(targetW, targetH) * 0.06));

			// Glassmorphism Card Background
			g.setColor(new java.awt.Color(22, 28, 44, 235));
			g.fillRoundRect(cardMarginX, cardMarginY, cardW, cardH, cardArc, cardArc);

			// Subtle Card Border
			boolean hasDupWarning = (configDuplicateKeyName != null
					&& (System.currentTimeMillis() - configDuplicateWarningTime < 3000));
			if (hasDupWarning) {
				g.setColor(new java.awt.Color(220, 70, 70, 220));
			} else {
				g.setColor(new java.awt.Color(55, 75, 115, 200));
			}
			g.drawRoundRect(cardMarginX, cardMarginY, cardW, cardH, cardArc, cardArc);

			java.awt.Font baseFont = getFont();
			if (baseFont == null) {
				baseFont = new java.awt.Font("SansSerif", java.awt.Font.PLAIN, 12);
			}

			// 1. Header Title (Bội số của 8)
			float titleFontSize = (targetW >= 480 && targetH >= 480) ? 24.0f
					: ((targetW <= 160 || targetH <= 160) ? 8.0f : 16.0f);
			java.awt.Font titleFont = baseFont.deriveFont(java.awt.Font.BOLD, titleFontSize);
			g.setFont(titleFont);
			java.awt.FontMetrics fmTitle = g.getFontMetrics();

			String title = "CẤU HÌNH PHÍM";
			int titleX = (targetW - fmTitle.stringWidth(title)) / 2;
			int titleY = cardMarginY + (int) (cardH * 0.12) + fmTitle.getAscent() / 2;

			// Title Glow & Text
			g.setColor(new java.awt.Color(0, 220, 255));
			g.drawString(title, titleX, titleY);

			// Header Divider Line
			int divY = titleY + (int) (cardH * 0.04);
			int divW = (int) (cardW * 0.85);
			int divX = (targetW - divW) / 2;
			java.awt.GradientPaint divGrad = new java.awt.GradientPaint(
					divX, divY, new java.awt.Color(0, 220, 255, 30),
					targetW / 2, divY, new java.awt.Color(0, 220, 255, 180),
					true);
			g.setPaint(divGrad);
			g.drawLine(divX, divY, divX + divW, divY);

			// 2. Prompt Text & Warning (Bội số của 8)
			float promptFontSize = (targetW >= 480 && targetH >= 480) ? 16.0f : 8.0f;
			java.awt.Font promptFont = baseFont.deriveFont(java.awt.Font.PLAIN, promptFontSize);
			g.setFont(promptFont);
			java.awt.FontMetrics fmPrompt = g.getFontMetrics();

			String prompt = hasDupWarning ? ("TRÙNG PHÍM: ĐÃ GÁN CHO " + configDuplicateKeyName + "!")
					: "Nhấn phím trên máy để gán cho:";
			int promptX = (targetW - fmPrompt.stringWidth(prompt)) / 2;
			int promptY = divY + (int) (cardH * 0.11) + fmPrompt.getAscent() / 2;
			if (hasDupWarning) {
				g.setColor(new java.awt.Color(255, 90, 90));
			} else {
				g.setColor(new java.awt.Color(200, 215, 235));
			}
			g.drawString(prompt, promptX, promptY);

			// 3. Central Key Display Badge (Keycap Box)
			String rawKeyName = currentKeyIndex < keyNames.length ? keyNames[currentKeyIndex] : "";
			String displayName = getKeyDisplayName(rawKeyName);
			String keyDesc = getKeyDescription(rawKeyName);

			int badgeW = (int) (cardW * 0.84);
			int badgeH = (int) (cardH * 0.32);
			int badgeX = (targetW - badgeW) / 2;
			int badgeY = promptY + (int) (cardH * 0.05);
			int badgeArc = Math.max(4, (int) (badgeH * 0.2));

			// Keycap background
			java.awt.GradientPaint badgeGrad = new java.awt.GradientPaint(
					badgeX, badgeY, new java.awt.Color(35, 48, 72),
					badgeX, badgeY + badgeH, new java.awt.Color(25, 34, 52));
			g.setPaint(badgeGrad);
			g.fillRoundRect(badgeX, badgeY, badgeW, badgeH, badgeArc, badgeArc);

			// Keycap outer glow border
			if (hasDupWarning) {
				g.setColor(new java.awt.Color(255, 80, 80, 230));
			} else {
				g.setColor(new java.awt.Color(0, 180, 240, 220));
			}
			g.drawRoundRect(badgeX, badgeY, badgeW, badgeH, badgeArc, badgeArc);

			// Key Name Text (Bội số của 8)
			float keyFontSize = (targetW >= 480 && targetH >= 480) ? 24.0f
					: ((targetW <= 160 || targetH <= 160) ? 8.0f : 16.0f);
			java.awt.Font keyFont = baseFont.deriveFont(java.awt.Font.BOLD, keyFontSize);
			g.setFont(keyFont);
			java.awt.FontMetrics fmKey = g.getFontMetrics();

			int keyTextX = (targetW - fmKey.stringWidth(displayName)) / 2;
			int keyTextY = badgeY + (int) (badgeH * 0.48) + fmKey.getAscent() / 2;
			g.setColor(new java.awt.Color(255, 215, 0)); // Golden yellow
			g.drawString(displayName, keyTextX, keyTextY);

			// Key Description Text (Bội số của 8)
			if (!keyDesc.isEmpty()) {
				float descFontSize = (targetW >= 480 && targetH >= 480) ? 16.0f : 8.0f;
				java.awt.Font descFont = baseFont.deriveFont(java.awt.Font.PLAIN, descFontSize);
				g.setFont(descFont);
				java.awt.FontMetrics fmDesc = g.getFontMetrics();

				int descX = (targetW - fmDesc.stringWidth(keyDesc)) / 2;
				int descY = badgeY + (int) (badgeH * 0.82) + fmDesc.getAscent() / 2;
				g.setColor(new java.awt.Color(165, 190, 225));
				g.drawString(keyDesc, descX, descY);
			}

			// 4. Progress Bar
			int pbW = (int) (cardW * 0.80);
			int pbH = Math.max(5, (int) (cardH * 0.04));
			int pbX = (targetW - pbW) / 2;
			int pbY = badgeY + badgeH + (int) (cardH * 0.08);
			int pbArc = pbH;

			// Progress bar background
			g.setColor(new java.awt.Color(14, 18, 28));
			g.fillRoundRect(pbX, pbY, pbW, pbH, pbArc, pbArc);
			g.setColor(new java.awt.Color(45, 60, 88));
			g.drawRoundRect(pbX, pbY, pbW, pbH, pbArc, pbArc);

			// Progress bar fill
			int currentStep = currentKeyIndex + 1;
			int totalSteps = keyNames.length;
			double ratio = Math.min(1.0, Math.max(0.0, (double) currentStep / totalSteps));
			int fillW = Math.max(pbH, (int) (pbW * ratio));

			java.awt.GradientPaint fillGrad = new java.awt.GradientPaint(
					pbX, pbY, new java.awt.Color(0, 180, 255),
					pbX + fillW, pbY, new java.awt.Color(0, 255, 180));
			g.setPaint(fillGrad);
			g.fillRoundRect(pbX, pbY, fillW, pbH, pbArc, pbArc);

			// Progress Text (Step & Percent) (Bội số của 8)
			float progFontSize = (targetW >= 480 && targetH >= 480) ? 16.0f : 8.0f;
			java.awt.Font progFont = baseFont.deriveFont(java.awt.Font.BOLD, progFontSize);
			g.setFont(progFont);
			java.awt.FontMetrics fmProg = g.getFontMetrics();

			int percent = (int) (ratio * 100);
			String progText = "Tiến độ: " + currentStep + " / " + totalSteps + " (" + percent + "%)";
			int progX = (targetW - fmProg.stringWidth(progText)) / 2;
			int progY = pbY + pbH + (int) (cardH * 0.08) + fmProg.getAscent() / 2;
			g.setColor(new java.awt.Color(190, 205, 230));
			g.drawString(progText, progX, progY);

			g.dispose();

			// Convert BufferedImage to int array and send through standard frame pipeline
			int[] data = new int[targetW * targetH];
			img.getRGB(0, 0, targetW, targetH, data, 0, targetW);
			processAndSendFrame(data);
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

	private synchronized void handleConfigKey(int code) {
		if (!configuringKeys || currentKeyIndex >= keyNames.length) {
			return;
		}

		// Kiểm tra trùng mã phím: một mã phím chỉ lưu cấu hình cho một phím điện thoại
		for (int i = 0; i < currentKeyIndex; i++) {
			if (configuredKeys[i] == code) {
				configDuplicateKeyName = getKeyDisplayName(keyNames[i]);
				configDuplicateWarningTime = System.currentTimeMillis();
				System.out.println("Mã phím " + code + " đã được gán cho " + keyNames[i] + ", bỏ qua không gán trùng.");
				return;
			}
		}

		configDuplicateKeyName = null;
		configDuplicateWarningTime = 0;
		configuredKeys[currentKeyIndex] = code;
		System.out.println("Key " + keyNames[currentKeyIndex] + " configured to: " + code);
		currentKeyIndex++;
		if (currentKeyIndex >= keyNames.length) {
			configuringKeys = false;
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
		dpadMode = Integer.parseInt(config.settings.getOrDefault("dpadMode", "0"));
		okKeyMode = Integer.parseInt(config.settings.getOrDefault("okKeyMode", "0"));
		swap0And2 = Boolean.parseBoolean(config.settings.getOrDefault("swap0And2", "false"));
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
		private Thread inputThread;

		private InputStream keys;
		public volatile OutputStream frame;
		public volatile boolean restarting = false;

		public void start() {
			try {
				keys = new java.io.FileInputStream(java.io.FileDescriptor.in);
				frame = new java.io.FileOutputStream(java.io.FileDescriptor.out);

				freeFrameBuffers.clear();
				pendingFrameBuffers.clear();
				for (int i = 0; i < 3; i++) {
					freeFrameBuffers.add(new int[lcdWidth * lcdHeight]);
				}

				inputThread = new Thread(new Runnable() {
					public void run() {
						readInputLoop();
					}
				}, "Anbu-InputThread");
				inputThread.setDaemon(true);
				inputThread.start();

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
				String errMsg = "Failed to initialize SDL streams: " + e.getMessage();
				System.err.println(errMsg);
				CrashLogger.log("Anbu SDL", errMsg, e);
				System.exit(0);
			}
		}

		public void stop() {
			if (inputThread != null) {
				inputThread.interrupt();
				inputThread = null;
			}
			if (renderThread != null) {
				renderThread.interrupt();
				try {
					renderThread.join(500);
				} catch (InterruptedException e) {
					Thread.currentThread().interrupt();
				}
				renderThread = null;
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

		private void readInputLoop() {
			int bin;
			byte[] din = new byte[6];
			int count = 0;
			int code = 0;
			int mobikey;
			int mobikeyN;
			boolean press = false;

			keyReadLoop: while (!Thread.currentThread().isInterrupted()) {
				try {
					bin = keys.read();
					if (bin == -1) {
						return;
					}
					din[count] = (byte) (bin & 0xFF);
					count++;
					if (count == 5) {
						count = 0;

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
									continue keyReadLoop;
								}
								if (configuringKeys) {
									if (justPressed && isPressed) {
										handleConfigKey(code);
									}
									continue keyReadLoop;
								}

								mobikey = getMobileKey(code, isPressed);
								break;
							case 2: // Chế độ Lệnh hệ thống (Command Mode)
							{
								int cmdId = din[1];
								int cmdVal = ((din[2] & 0xFF) << 16) | ((din[3] & 0xFF) << 8) | (din[4] & 0xFF);
								handleSdlCommand(cmdId, cmdVal);
							}
								continue keyReadLoop;
							case 3: // Bàn phím ảo - ký tự (Keyboard Char, 0x30)
							{
								char kbChar = (char) (din[1] & 0xFF);
								virtualKeyboard.insertChar(kbChar);
							}
								continue keyReadLoop;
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
								continue keyReadLoop;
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

								if (canvasX < 0)
									canvasX = 0;
								if (canvasY < 0)
									canvasY = 0;
								if (canvasX >= W && W > 0)
									canvasX = W - 1;
								if (canvasY >= H && H > 0)
									canvasY = H - 1;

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
								continue keyReadLoop;
							default:
								continue keyReadLoop;
						}

						if (mobikey == 0) { // Ignore events from keys not mapped to a phone keypad key
							continue keyReadLoop;
						}

						mobikeyN = (mobikey + 64) & 0x7F; // Normalized value for indexing the pressedKeys array

						MobilePlatform ap = Mobile.getActivePlatform();
						if (din[0] % 2 == 0) {
							// Key released
							if (ap != null)
								ap.keyReleased(mobikey);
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
				} catch (Throwable t) {
					System.err.println("[Anbu] Error in input loop: " + t.getMessage());
				}
			}
		}
	} // sdl

	public static Anbu instance;
	public static Boolean hotKeyPress = false;
	public static volatile boolean menuWasShown = false;
	public static float speedMultiplier = 1.2f;
	public static Boolean showKey = false;
	public static int dpadMode = 0; // 0: Directional keys, 1: Numpad 2 4 6 8
	public static int okKeyMode = 0; // 0: Middle Softkey, 1: Numpad 5
	public static boolean swap0And2 = false; // Swap Num0 and Up / Num2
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
		this.screenRotation = Integer.parseInt(SDLConfig.getGlobal("rotation_" + w + "x" + h, "0"));
		this.scaleQuality = Integer.parseInt(SDLConfig.getGlobal("scaleQuality_" + w + "x" + h,
				SDLConfig.getGlobal("scaleQuality", "1")));
	}

	private void applyIncCharWidth(int value) {
	}

	public void shutdownAndExit() {
		try {
			if (sdl != null) {
				sdl.stop();
			}
		} catch (Throwable ignored) {}
		org.recompile.mobile.SdlMixerManager.shutdown();
		System.exit(0);
	}

	public void onSessionSwitched() {
		guideShowing = false;
		java.util.Arrays.fill(pressedKeys, false);
		lastPressedCode = 0;
		org.recompile.mobile.MobilePlatform p = org.recompile.mobile.Mobile.getActivePlatform();
		if (p == null) {
			org.recompile.mobile.Mobile.saveStateFile();
			return;
		}
		p.clearKeyStates();
		lcdWidth = p.lcdWidth;
		lcdHeight = p.lcdHeight;
		if (p.config != null) {
			config = p.config;
		}
		speedMultiplier = (float) p.getSpeedMultiplier();
		dpadMode = Integer.parseInt(config != null ? config.settings.getOrDefault("dpadMode", "0") : "0");
		okKeyMode = Integer.parseInt(config != null ? config.settings.getOrDefault("okKeyMode", "0") : "0");
		swap0And2 = Boolean.parseBoolean(config != null ? config.settings.getOrDefault("swap0And2", "false") : "false");
		screenRotation = Integer.parseInt(SDLConfig.getGlobal("rotation_" + lcdWidth + "x" + lcdHeight, "0"));
		scaleQuality = Integer.parseInt(SDLConfig.getGlobal("scaleQuality_" + lcdWidth + "x" + lcdHeight,
				SDLConfig.getGlobal("scaleQuality", "1")));
		IncCharWidth = Integer.parseInt(config != null ? config.settings.getOrDefault("IncCharWidth", "0") : "0");
		GetConfigKey();
		configuringKeys = false;
		applyIncCharWidth(IncCharWidth);
		org.recompile.mobile.Mobile.saveStateFile();
		forceRepaint();
	}

	public static void forceRepaint() {
		org.recompile.mobile.MobilePlatform ap = org.recompile.mobile.Mobile.getActivePlatform();
		if (ap == null) {
			return;
		}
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
				SDLConfig.setGlobal("rotation_" + lcdWidth + "x" + lcdHeight, String.valueOf(screenRotation));
				guideShowing = false;
				GetConfigKey();
				forceRepaint();
				org.recompile.mobile.Mobile.saveStateFile();
				break;

			case 0x04: // CMD_SET_SPEED
				float sp = value / 10.0f;
				if (sp <= 0.0f) {
					sp = 1.0f;
				}
				speedMultiplier = sp;
				org.recompile.mobile.Mobile.setSpeedMultiplier(speedMultiplier);
				org.recompile.mobile.MobilePlatform apSpeed = org.recompile.mobile.Mobile.getActivePlatform();
				if (apSpeed != null && apSpeed.config != null) {
					apSpeed.config.settings.put("speedMultiplier", String.format(java.util.Locale.ROOT, "%.1f", speedMultiplier));
					apSpeed.config.saveGameConfigOnly();
				} else if (config != null) {
					config.settings.put("speedMultiplier", String.format(java.util.Locale.ROOT, "%.1f", speedMultiplier));
					config.saveGameConfigOnly();
				}
				guideShowing = false;
				forceRepaint();
				org.recompile.mobile.Mobile.saveStateFile();
				break;

			case 0x05: // CMD_SET_SHOW_KEY
				showKey = (value == 1);
				guideShowing = false;
				forceRepaint();
				break;

			case 0x06: // CMD_SET_SHOW_FPS_POSITION
				showFpsPosition = value;
				SDLConfig.setGlobal("showFpsPosition", String.valueOf(showFpsPosition));
				guideShowing = false;
				forceRepaint();
				org.recompile.mobile.Mobile.saveStateFile();
				break;

			case 0x07: // CMD_SET_RUN_IN_BACKGROUND (per-game: high byte = sessionIdx+1, bit0 = enabled)
			{
				boolean bgEnabled = (value & 1) == 1;
				int encodedSess = (value >> 8) & 0xFF;
				int targetSessIdx = (encodedSess > 0) ? (encodedSess - 1) : org.recompile.mobile.Mobile.activeSessionIndex;
				org.recompile.mobile.MobilePlatform targetPlat = null;
				if (targetSessIdx >= 0 && targetSessIdx < org.recompile.mobile.Mobile.sessions.size()) {
					targetPlat = org.recompile.mobile.Mobile.sessions.get(targetSessIdx).platform;
				} else {
					targetPlat = org.recompile.mobile.Mobile.getActivePlatform();
				}
				if (targetPlat != null) {
					boolean prevBg = targetPlat.runInBackground;
					targetPlat.runInBackground = bgEnabled;
					if (targetPlat == org.recompile.mobile.Mobile.getActivePlatform()) {
						org.recompile.mobile.Mobile.runInBackground = bgEnabled;
					} else if (prevBg != bgEnabled && targetPlat.loader != null && targetPlat.loader.mainInst != null) {
						if (bgEnabled) {
							targetPlat.loader.mainInst._invokeStartApp();
							targetPlat.pauseAudio();
						} else {
							targetPlat.loader.mainInst._invokePauseApp();
						}
					}
					if (targetPlat.config != null) {
						targetPlat.config.settings.put("runInBackground", String.valueOf(bgEnabled));
						targetPlat.config.saveGameConfigOnly();
					}
				}
				guideShowing = false;
				forceRepaint();
				org.recompile.mobile.Mobile.saveStateFile();
				break;
			}

			case 0x08: // CMD_SWITCH_SESSION
				if (value >= 0) {
					guideShowing = false;
					org.recompile.mobile.Mobile.switchToSession(value);
					forceRepaint();
				}
				break;

			case 0x09: // CMD_SET_SCALE_QUALITY
				scaleQuality = value;
				org.recompile.mobile.MobilePlatform curAp = org.recompile.mobile.Mobile.getActivePlatform();
				int curW = (curAp != null) ? curAp.lcdWidth : lcdWidth;
				int curH = (curAp != null) ? curAp.lcdHeight : lcdHeight;
				SDLConfig.setGlobal("scaleQuality_" + curW + "x" + curH, String.valueOf(scaleQuality));
				guideShowing = false;
				forceRepaint();
				org.recompile.mobile.Mobile.saveStateFile();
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
							ap.config.settings.put("customRes", "true");
							ap.config.saveConfig();
						}
						screenRotation = Integer.parseInt(SDLConfig.getGlobal("rotation_" + newW + "x" + newH, "0"));
						scaleQuality = Integer.parseInt(SDLConfig.getGlobal("scaleQuality_" + newW + "x" + newH,
								SDLConfig.getGlobal("scaleQuality", "1")));
						if (resChanged) {
							new Thread(new Runnable() {
								public void run() {
									OverlayText.show("Restarting...");
									org.recompile.mobile.Mobile
											.restartSession(org.recompile.mobile.Mobile.activeSessionIndex);
								}
							}).start();
						} else {
							forceRepaint();
							org.recompile.mobile.Mobile.saveStateFile();
						}
					}
				}
				break;

			case 0x11: // CMD_SET_DPAD_MODE
				dpadMode = value;
				MobilePlatform apDpad = Mobile.getActivePlatform();
				if (apDpad != null && apDpad.config != null) {
					apDpad.dpadMode = dpadMode;
					apDpad.config.settings.put("dpadMode", String.valueOf(dpadMode));
					apDpad.config.saveGameConfigOnly();
				}
				guideShowing = false;
				forceRepaint();
				Mobile.saveStateFile();
				break;

			case 0x12: // CMD_SET_OK_KEY_MODE
				okKeyMode = value;
				MobilePlatform apOk = Mobile.getActivePlatform();
				if (apOk != null && apOk.config != null) {
					apOk.okKeyMode = okKeyMode;
					apOk.config.settings.put("okKeyMode", String.valueOf(okKeyMode));
					apOk.config.saveGameConfigOnly();
				}
				guideShowing = false;
				forceRepaint();
				Mobile.saveStateFile();
				break;

			case 0x25: // CMD_SET_GPU_2D (Level 3B modular toggle)
				org.recompile.mobile.Gpu2dCommandBuffer.setEnabled(value == 1);
				guideShowing = false;
				forceRepaint();
				break;

			case 0x26: // CMD_SET_FRAME_THROTTLE (Per-game 30ms frame-pacing)
				MobilePlatform apThrottle = Mobile.getActivePlatform();
				if (apThrottle != null) {
					apThrottle.frameThrottle = (value == 1);
					if (apThrottle.config != null) {
						apThrottle.config.settings.put("frameThrottle", String.valueOf(apThrottle.frameThrottle));
						apThrottle.config.saveGameConfigOnly();
					}
				}
				Mobile.saveStateFile();
				break;

			case 0x27: // CMD_SET_SWAP_0_2 (Per-game swap Num0 and Up / Num2)
				swap0And2 = (value == 1);
				MobilePlatform apSwap = Mobile.getActivePlatform();
				if (apSwap != null) {
					apSwap.swap0And2 = swap0And2;
					if (apSwap.config != null) {
						apSwap.config.settings.put("swap0And2", String.valueOf(swap0And2));
						apSwap.config.saveGameConfigOnly();
					}
				}
				guideShowing = false;
				forceRepaint();
				Mobile.saveStateFile();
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
							String targetJar = null;
							File tfFile = new File("/tmp/freej2me_target_jar");
							if (tfFile.exists()) {
								try (java.io.BufferedReader br = new java.io.BufferedReader(
										new java.io.FileReader(tfFile))) {
									String line = br.readLine();
									if (line != null && !line.trim().isEmpty()) {
										targetJar = line.trim();
									}
								} catch (Exception e) {
								}
								tfFile.delete();
							}
							if (targetJar == null || !new File(targetJar).exists()) {
								String rPath = (Mobile.getPlatform() != null && Mobile.getPlatform().rootPath != null
										&& !Mobile.getPlatform().rootPath.isEmpty()) ? Mobile.getPlatform().rootPath
												: Mobile.globalRootPath;
								File dir = new File(rPath);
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
									targetJar = files[gameIdx].getAbsolutePath();
								}
							}
							if (targetJar != null && new File(targetJar).exists()) {
								System.out.println("[Anbu] Launching new game: " + targetJar);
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
							String rPath = (Mobile.getPlatform() != null && Mobile.getPlatform().rootPath != null
									&& !Mobile.getPlatform().rootPath.isEmpty()) ? Mobile.getPlatform().rootPath
											: Mobile.globalRootPath;
							File dir = new File(rPath);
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

			case 0x13: // CMD_RMS_BACKUP
				new Thread(new Runnable() {
					public void run() {
						try {
							String jarPath = null;
							int activeIdx = org.recompile.mobile.Mobile.activeSessionIndex;
							if (activeIdx >= 0 && activeIdx < org.recompile.mobile.Mobile.sessions.size()) {
								jarPath = org.recompile.mobile.Mobile.sessions.get(activeIdx).jarPath;
							}
							if (jarPath == null || jarPath.isEmpty()) {
								if (Mobile.getPlatform() != null && Mobile.getPlatform().originalJarUrl != null) {
									jarPath = Mobile.getPlatform().originalJarUrl;
								}
							}

							if (jarPath == null || jarPath.isEmpty()) {
								System.err.println("[RMS] Cannot backup: JAR path not found.");
								OverlayText.show("Lỗi: Không tìm thấy game");
								return;
							}

							File jarFile = new File(jarPath);
							File jarDir = jarFile.getParentFile();
							if (jarDir == null) {
								jarDir = new File(".");
							}
							String gameName = jarFile.getName();
							if (gameName.toLowerCase().endsWith(".jar")) {
								gameName = gameName.substring(0, gameName.length() - 4);
							}

							File backupDir = new File(jarDir, ".rms/" + gameName);
							if (!backupDir.exists()) {
								backupDir.mkdirs();
							}

							java.text.SimpleDateFormat sdf = new java.text.SimpleDateFormat("yyyy-MM-dd HH-mm");
							String baseName = sdf.format(new java.util.Date());
							File targetFile = new File(backupDir, baseName);
							int count = 1;
							while (targetFile.exists()) {
								targetFile = new File(backupDir, baseName + " (" + count + ")");
								count++;
							}

							boolean ok = javax.microedition.rms.impl.AndroidRecordStoreManager
									.backupCurrentSuiteToRmsFile(targetFile);
							if (ok) {
								System.out.println("[RMS] Backup created: " + targetFile.getAbsolutePath());
								OverlayText.show("Đã lưu dữ liệu");
							} else {
								System.err.println("[RMS] Backup failed!");
								OverlayText.show("Lỗi khi lưu dữ liệu");
							}
						} catch (Throwable t) {
							System.err.println("[RMS] Exception in backup: " + t.getMessage());
							t.printStackTrace();
							OverlayText.show("Lỗi lưu dữ liệu");
						}
					}
				}).start();
				break;

			case 0x14: // CMD_RMS_RESTORE
				guideShowing = false;
				org.recompile.mobile.Mobile.systemMenuOpen = false;
				if (virtualKeyboard != null) virtualKeyboard.setActive(false);
				new Thread(new Runnable() {
					public void run() {
						try {
							File tf = new File("/tmp/freej2me_rms_target");
							String backupPath = null;
							if (tf.exists()) {
								try (java.io.BufferedReader br = new java.io.BufferedReader(new java.io.FileReader(tf))) {
									String line = br.readLine();
									if (line != null && !line.trim().isEmpty()) {
										backupPath = line.trim();
									}
								} catch (Exception e) {
								}
								tf.delete();
							}

							if (backupPath != null && new File(backupPath).exists()) {
								File bFile = new File(backupPath);
								boolean ok = javax.microedition.rms.impl.AndroidRecordStoreManager
										.restoreCurrentSuiteFromRmsFile(bFile);
								if (ok) {
									System.out.println("[RMS] Restored successfully from: " + backupPath);
									OverlayText.show("Đã nạp bản lưu");
									org.recompile.mobile.Mobile
											.restartSession(org.recompile.mobile.Mobile.activeSessionIndex);
								} else {
									System.err.println("[RMS] Restore failed from: " + backupPath);
									OverlayText.show("Lỗi nạp dữ liệu");
								}
							} else {
								System.err.println("[RMS] Restore file not found: " + backupPath);
								OverlayText.show("File lưu không tồn tại");
							}
						} catch (Throwable t) {
							System.err.println("[RMS] Exception in restore: " + t.getMessage());
							t.printStackTrace();
							OverlayText.show("Lỗi nạp dữ liệu");
						}
					}
				}).start();
				break;

			case 0x15: // CMD_RMS_CLEAR
				guideShowing = false;
				org.recompile.mobile.Mobile.systemMenuOpen = false;
				if (virtualKeyboard != null) virtualKeyboard.setActive(false);
				new Thread(new Runnable() {
					public void run() {
						try {
							boolean ok = javax.microedition.rms.impl.AndroidRecordStoreManager
									.clearCurrentSuiteData();
							if (ok) {
								System.out.println("[RMS] Cleared RMS data for active game.");
								OverlayText.show("Đã xóa dữ liệu");
								org.recompile.mobile.Mobile
										.restartSession(org.recompile.mobile.Mobile.activeSessionIndex);
							} else {
								System.err.println("[RMS] Clear RMS failed!");
								OverlayText.show("Lỗi xóa dữ liệu");
							}
						} catch (Throwable t) {
							System.err.println("[RMS] Exception in clear: " + t.getMessage());
							t.printStackTrace();
							OverlayText.show("Lỗi xóa dữ liệu");
						}
					}
				}).start();
				break;

			case 0x16: // CMD_CHEAT_GET_FIELDS
				new Thread(new Runnable() {
					public void run() {
						try {
							String jarPath = "";
							ClassLoader loader = null;
							int activeIdx = org.recompile.mobile.Mobile.activeSessionIndex;
							if (activeIdx >= 0 && activeIdx < org.recompile.mobile.Mobile.sessions.size()) {
								Mobile.GameSession sess = org.recompile.mobile.Mobile.sessions.get(activeIdx);
								jarPath = sess.jarPath;
								loader = sess.loader;
							}
							if ((jarPath == null || jarPath.isEmpty()) && Mobile.getPlatform() != null) {
								jarPath = Mobile.getPlatform().originalJarUrl;
								loader = Mobile.getPlatform().loader;
							}

							File tmpOut = new File("/tmp/freej2me_cheat_fields.tmp");
							int count = 0;
							try (java.io.PrintWriter pw = new java.io.PrintWriter(new java.io.FileWriter(tmpOut))) {
								java.util.List<String> lines = new java.util.ArrayList<>();
								java.util.Set<Object> visited = java.util.Collections.newSetFromMap(new java.util.IdentityHashMap<>());
								java.util.Set<String> seenIds = new java.util.HashSet<>();

								// 1. Scan current screen instance & referenced live objects
								Display disp = Mobile.getActiveDisplay();
								Displayable cur = (disp != null) ? disp.getCurrent() : null;
								if (cur != null) {
									exploreObject("Screen", cur, 0, lines, visited, seenIds);
								}

								// 2. Scan active MIDlet instance & referenced live objects
								if (loader instanceof org.recompile.mobile.MIDletLoader) {
									Object mainInst = ((org.recompile.mobile.MIDletLoader) loader).mainInst;
									if (mainInst != null) {
										exploreObject("App", mainInst, 0, lines, visited, seenIds);
									}
								} else if (Mobile.getPlatform() != null && Mobile.getPlatform().loader != null) {
									Object mainInst = Mobile.getPlatform().loader.mainInst;
									if (mainInst != null) {
										exploreObject("App", mainInst, 0, lines, visited, seenIds);
									}
								}

								// 3. Scan static fields & static singleton live objects in JAR
								if (jarPath != null && !jarPath.isEmpty() && loader != null) {
									File jarFile = new File(jarPath);
									if (jarFile.exists()) {
										try (java.util.jar.JarFile jf = new java.util.jar.JarFile(jarFile)) {
											java.util.Enumeration<java.util.jar.JarEntry> entries = jf.entries();
											while (entries.hasMoreElements()) {
												java.util.jar.JarEntry entry = entries.nextElement();
												String name = entry.getName();
												if (name.endsWith(".class") &&
													!name.startsWith("javax/") &&
													!name.startsWith("java/") &&
													!name.startsWith("org/recompile/") &&
													!name.startsWith("org/microemu/") &&
													!name.startsWith("com/sun/")) {
													String className = name.substring(0, name.length() - 6).replace('/', '.');
													try {
														Class<?> cls = Class.forName(className, false, loader);
														for (Field f : cls.getDeclaredFields()) {
															int mods = f.getModifiers();
															if (Modifier.isStatic(mods) && !Modifier.isFinal(mods)) {
																Class<?> ft = f.getType();
																if (ft == int.class) {
																	f.setAccessible(true);
																	try {
																		String fId = className + "#" + f.getName();
																		if (seenIds.add(fId)) lines.add(fId + "|" + f.getInt(null) + "|i");
																	} catch (Throwable t) {}
																} else if (ft == long.class) {
																	f.setAccessible(true);
																	try {
																		String fId = className + "#" + f.getName();
																		if (seenIds.add(fId)) lines.add(fId + "|" + (int)f.getLong(null) + "|l");
																	} catch (Throwable t) {}
																} else if (ft == short.class) {
																	f.setAccessible(true);
																	try {
																		String fId = className + "#" + f.getName();
																		if (seenIds.add(fId)) lines.add(fId + "|" + f.getShort(null) + "|s");
																	} catch (Throwable t) {}
																} else if (ft == byte.class) {
																	f.setAccessible(true);
																	try {
																		String fId = className + "#" + f.getName();
																		if (seenIds.add(fId)) lines.add(fId + "|" + f.getByte(null) + "|b");
																	} catch (Throwable t) {}
																} else if (!ft.isPrimitive()) {
																	String ftName = ft.getName();
																	boolean isAllowed = "java.util.Vector".equals(ftName) || "java.util.Hashtable".equals(ftName) || (!ftName.startsWith("java.") && !ftName.startsWith("javax."));
																	if (isAllowed) {
																		f.setAccessible(true);
																		try {
																			Object staticObj = f.get(null);
																			if (staticObj != null) {
																				exploreObject(className + "." + f.getName(), staticObj, 0, lines, visited, seenIds);
																			}
																		} catch (Throwable t) {}
																	}
																}
															}
														}
													} catch (Throwable t) {}
												}
												if (lines.size() >= 15000) break;
											}
										}
									}
								}
								count = lines.size();
								pw.println(count);
								for (String l : lines) {
									pw.println(l);
								}
								pw.flush();
							}
							File finalOut = new File("/tmp/freej2me_cheat_fields");
							finalOut.delete();
							tmpOut.renameTo(finalOut);
							System.out.println("[Cheat] Dumped " + count + " unique non-final fields from: " + jarPath);
						} catch (Throwable t) {
							System.err.println("[Cheat] Error dumping fields: " + t.getMessage());
							t.printStackTrace();
						}
					}
				}).start();
				break;

			case 0x17: // CMD_CHEAT_SET_FIELD
				new Thread(new Runnable() {
					public void run() {
						try {
							File setFile = new File("/tmp/freej2me_cheat_set");
							if (!setFile.exists()) return;
							String fullTarget = null;
							int newVal = 0;
							try (java.io.BufferedReader br = new java.io.BufferedReader(new java.io.FileReader(setFile))) {
								String line = br.readLine();
								if (line != null && !line.trim().isEmpty()) {
									line = line.trim();
									String[] parts = line.split("\\|");
									if (parts.length >= 2) {
										fullTarget = parts[0];
										newVal = Integer.parseInt(parts[1]);
									}
								}
							}
							if (fullTarget != null) {
								ClassLoader loader = null;
								int activeIdx = org.recompile.mobile.Mobile.activeSessionIndex;
								if (activeIdx >= 0 && activeIdx < org.recompile.mobile.Mobile.sessions.size()) {
									loader = org.recompile.mobile.Mobile.sessions.get(activeIdx).loader;
								}
								if (loader == null && Mobile.getPlatform() != null) {
									loader = Mobile.getPlatform().loader;
								}
								if (loader == null) {
									Display disp = Mobile.getActiveDisplay();
									Displayable cur = (disp != null) ? disp.getCurrent() : null;
									if (cur != null) loader = cur.getClass().getClassLoader();
								}

								boolean applied = setCheatField(fullTarget, newVal, loader);
								if (applied) {
									System.out.println("[Cheat] Successfully applied: " + fullTarget + " = " + newVal);
								} else {
									System.err.println("[Cheat] Failed to apply: " + fullTarget);
								}
							}
						} catch (Throwable t) {
							System.err.println("[Cheat] Error in CMD_CHEAT_SET_FIELD: " + t.getMessage());
						}
					}
				}).start();
				break;

			case 0x18: // CMD_RMS_CHEAT_GET_FIELDS
				new Thread(new Runnable() {
					public void run() {
						try {
							javax.microedition.rms.impl.AndroidRecordStoreManager.dumpRmsCheatFields();
						} catch (Throwable t) {
							System.err.println("[Cheat RMS] Error dumping fields: " + t.getMessage());
							t.printStackTrace();
						}
					}
				}).start();
				break;

			case 0x19: // CMD_RMS_CHEAT_SET_FIELD
				new Thread(new Runnable() {
					public void run() {
						try {
							File setFile = new File("/tmp/freej2me_rms_set");
							if (!setFile.exists()) return;
							String fullTarget = null;
							int newVal = 0;
							String typeTag = "4be";
							try (java.io.BufferedReader br = new java.io.BufferedReader(new java.io.FileReader(setFile))) {
								String line = br.readLine();
								if (line != null && !line.trim().isEmpty()) {
									line = line.trim();
									String[] parts = line.split("\\|");
									if (parts.length >= 2) {
										fullTarget = parts[0];
										newVal = Integer.parseInt(parts[1]);
										if (parts.length >= 3) typeTag = parts[2];
									}
								}
							}
							if (fullTarget != null) {
								boolean applied = javax.microedition.rms.impl.AndroidRecordStoreManager.setRmsCheatField(fullTarget, newVal, typeTag);
								if (applied) {
									System.out.println("[Cheat RMS] Successfully applied: " + fullTarget + " = " + newVal);
								} else {
									System.err.println("[Cheat RMS] Failed to apply: " + fullTarget);
								}
							}
						} catch (Throwable t) {
							System.err.println("[Cheat RMS] Error in CMD_RMS_CHEAT_SET_FIELD: " + t.getMessage());
							t.printStackTrace();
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

		if (keycode == keyMap.get("Up") || keycode == 0x5001) {
			if (swap0And2) {
				return Mobile.KEY_NUM0;
			}
			return (dpadMode == 1) ? Mobile.KEY_NUM2 : Mobile.NOKIA_UP;
		}
		if (keycode == keyMap.get("Down") || keycode == 0x5002) {
			return (dpadMode == 1) ? Mobile.KEY_NUM8 : Mobile.NOKIA_DOWN;
		}
		if (keycode == keyMap.get("Left") || keycode == 0x5003) {
			return (dpadMode == 1) ? Mobile.KEY_NUM4 : Mobile.NOKIA_LEFT;
		}

		if (keycode == keyMap.get("Right") || keycode == 0x5004) {
			return (dpadMode == 1) ? Mobile.KEY_NUM6 : Mobile.NOKIA_RIGHT;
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
			return (okKeyMode == 1) ? Mobile.KEY_NUM5 : Mobile.NOKIA_SOFT3;
		else if (keycode == keyMap.get("Num0")) {
			if (swap0And2) {
				return (dpadMode == 1) ? Mobile.KEY_NUM2 : Mobile.NOKIA_UP;
			}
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
	 */

	private static void exploreObject(String path, Object obj, int depth, java.util.List<String> lines, java.util.Set<Object> visited, java.util.Set<String> seenIds) {
		if (obj == null || depth > 4 || lines.size() >= 15000) return;
		if (!visited.add(obj)) return;

		// 1. Handle Vector collections
		if (obj instanceof java.util.Vector) {
			java.util.Vector vec = (java.util.Vector) obj;
			int lim = Math.min(vec.size(), 32);
			for (int k = 0; k < lim; k++) {
				Object item = vec.elementAt(k);
				if (item != null) {
					exploreObject(path + "[" + k + "]", item, depth + 1, lines, visited, seenIds);
				}
				if (lines.size() >= 15000) return;
			}
			return;
		}

		// 2. Handle Hashtable collections
		if (obj instanceof java.util.Hashtable) {
			java.util.Hashtable ht = (java.util.Hashtable) obj;
			java.util.Enumeration keys = ht.keys();
			int count = 0;
			while (keys.hasMoreElements() && count < 32) {
				Object key = keys.nextElement();
				Object val = ht.get(key);
				if (val != null) {
					exploreObject(path + "[" + key + "]", val, depth + 1, lines, visited, seenIds);
				}
				count++;
				if (lines.size() >= 15000) return;
			}
			return;
		}

		// 3. Handle Arrays directly (primitive or object/multi-dimensional)
		if (obj.getClass().isArray()) {
			if (obj instanceof int[]) {
				int[] arr = (int[]) obj;
				int lim = Math.min(arr.length, 64);
				for (int k = 0; k < lim; k++) {
					String arrId = path + "#[" + k + "]";
					if (seenIds.add(arrId)) lines.add(arrId + "|" + arr[k] + "|i");
				}
				return;
			} else if (obj instanceof long[]) {
				long[] arr = (long[]) obj;
				int lim = Math.min(arr.length, 64);
				for (int k = 0; k < lim; k++) {
					String arrId = path + "#[" + k + "]";
					if (seenIds.add(arrId)) lines.add(arrId + "|" + (int)arr[k] + "|l");
				}
				return;
			} else if (obj instanceof short[]) {
				short[] arr = (short[]) obj;
				int lim = Math.min(arr.length, 64);
				for (int k = 0; k < lim; k++) {
					String arrId = path + "#[" + k + "]";
					if (seenIds.add(arrId)) lines.add(arrId + "|" + arr[k] + "|s");
				}
				return;
			} else if (obj instanceof byte[]) {
				byte[] arr = (byte[]) obj;
				int lim = Math.min(arr.length, 64);
				for (int k = 0; k < lim; k++) {
					String arrId = path + "#[" + k + "]";
					if (seenIds.add(arrId)) lines.add(arrId + "|" + arr[k] + "|b");
				}
				return;
			} else {
				// Object[] (including multi-dimensional arrays)
				Object[] arr = (Object[]) obj;
				int lim = Math.min(arr.length, 32);
				for (int k = 0; k < lim; k++) {
					if (arr[k] != null) {
						exploreObject(path + "[" + k + "]", arr[k], depth + 1, lines, visited, seenIds);
					}
					if (lines.size() >= 15000) return;
				}
				return;
			}
		}

		// 4. Traverse fields of regular objects
		Class<?> c = obj.getClass();
		while (c != null && !c.getName().startsWith("java.") && !c.getName().startsWith("javax.") && !c.getName().startsWith("org.recompile.")) {
			for (Field f : c.getDeclaredFields()) {
				int mods = f.getModifiers();
				if (Modifier.isStatic(mods) || Modifier.isFinal(mods)) continue;
				try {
					f.setAccessible(true);
					Class<?> ft = f.getType();
					String fieldName = (c == obj.getClass()) ? f.getName() : (c.getSimpleName() + "." + f.getName());
					String fieldId = path + "#" + fieldName;
					if (ft == int.class) {
						if (seenIds.add(fieldId)) lines.add(fieldId + "|" + f.getInt(obj) + "|i");
					} else if (ft == long.class) {
						if (seenIds.add(fieldId)) lines.add(fieldId + "|" + (int)f.getLong(obj) + "|l");
					} else if (ft == short.class) {
						if (seenIds.add(fieldId)) lines.add(fieldId + "|" + f.getShort(obj) + "|s");
					} else if (ft == byte.class) {
						if (seenIds.add(fieldId)) lines.add(fieldId + "|" + f.getByte(obj) + "|b");
					} else if (depth < 4) {
						if (ft.isArray()) {
							if (ft == int[].class) {
								int[] arr = (int[]) f.get(obj);
								if (arr != null) {
									int lim = Math.min(arr.length, 64);
									for (int k = 0; k < lim; k++) {
										String arrId = fieldId + "[" + k + "]";
										if (seenIds.add(arrId)) lines.add(arrId + "|" + arr[k] + "|i");
									}
								}
							} else if (ft == long[].class) {
								long[] arr = (long[]) f.get(obj);
								if (arr != null) {
									int lim = Math.min(arr.length, 64);
									for (int k = 0; k < lim; k++) {
										String arrId = fieldId + "[" + k + "]";
										if (seenIds.add(arrId)) lines.add(arrId + "|" + (int)arr[k] + "|l");
									}
								}
							} else if (ft == short[].class) {
								short[] arr = (short[]) f.get(obj);
								if (arr != null) {
									int lim = Math.min(arr.length, 64);
									for (int k = 0; k < lim; k++) {
										String arrId = fieldId + "[" + k + "]";
										if (seenIds.add(arrId)) lines.add(arrId + "|" + arr[k] + "|s");
									}
								}
							} else if (ft == byte[].class) {
								byte[] arr = (byte[]) f.get(obj);
								if (arr != null) {
									int lim = Math.min(arr.length, 64);
									for (int k = 0; k < lim; k++) {
										String arrId = fieldId + "[" + k + "]";
										if (seenIds.add(arrId)) lines.add(arrId + "|" + arr[k] + "|b");
									}
								}
							} else {
								Object child = f.get(obj);
								if (child != null) {
									exploreObject(path + "." + f.getName(), child, depth + 1, lines, visited, seenIds);
								}
							}
						} else {
							String typeName = ft.getName();
							boolean isAllowedCollection = "java.util.Vector".equals(typeName) || "java.util.Hashtable".equals(typeName);
							if (isAllowedCollection || (!typeName.startsWith("java.") && !typeName.startsWith("javax.") && !typeName.startsWith("org.recompile."))) {
								Object child = f.get(obj);
								if (child != null) {
									exploreObject(path + "." + f.getName(), child, depth + 1, lines, visited, seenIds);
								}
							}
						}
					}
				} catch (Throwable t) {}
				if (lines.size() >= 15000) return;
			}
			c = c.getSuperclass();
		}
	}

	private static Field findField(Class<?> c, String targetClassSimpleName, String name) {
		while (c != null && !c.getName().startsWith("java.") && !c.getName().startsWith("javax.")) {
			if (targetClassSimpleName == null || c.getSimpleName().equals(targetClassSimpleName)) {
				try {
					Field f = c.getDeclaredField(name);
					if (f != null) return f;
				} catch (NoSuchFieldException e) {
					if (targetClassSimpleName != null) break;
				}
			}
			c = c.getSuperclass();
		}
		return null;
	}

	private static Object getFieldVal(Object target, String name) {
		if (target == null) return null;
		Field f = findField(target.getClass(), null, name);
		if (f != null) {
			try {
				f.setAccessible(true);
				return f.get(target);
			} catch (Throwable t) {}
		}
		return null;
	}

	private static Object resolveObjectFromPath(Object root, String subPath) {
		if (root == null || subPath == null || subPath.isEmpty()) return root;
		String[] tokens = subPath.split("\\.");
		Object cur = root;
		for (String tok : tokens) {
			if (cur == null) return null;
			cur = resolveToken(cur, tok);
		}
		return cur;
	}

	private static Object resolveToken(Object parent, String tok) {
		if (parent == null || tok == null || tok.isEmpty()) return null;
		int bOpen = tok.indexOf('[');
		if (bOpen < 0) {
			return getFieldVal(parent, tok);
		}
		String baseName = tok.substring(0, bOpen);
		Object obj = baseName.isEmpty() ? parent : getFieldVal(parent, baseName);
		if (obj == null) return null;

		int idx = bOpen;
		while (idx >= 0 && idx < tok.length() && tok.charAt(idx) == '[') {
			int close = tok.indexOf(']', idx);
			if (close < 0) break;
			String sub = tok.substring(idx + 1, close);
			idx = close + 1;
			try {
				int arrayIndex = Integer.parseInt(sub);
				if (obj instanceof java.util.Vector) {
					java.util.Vector v = (java.util.Vector) obj;
					obj = (arrayIndex >= 0 && arrayIndex < v.size()) ? v.elementAt(arrayIndex) : null;
				} else if (obj.getClass().isArray()) {
					int len = java.lang.reflect.Array.getLength(obj);
					obj = (arrayIndex >= 0 && arrayIndex < len) ? java.lang.reflect.Array.get(obj, arrayIndex) : null;
				} else if (obj instanceof java.util.Hashtable) {
					obj = ((java.util.Hashtable) obj).get(sub);
				} else {
					return null;
				}
			} catch (NumberFormatException nfe) {
				if (obj instanceof java.util.Hashtable) {
					obj = ((java.util.Hashtable) obj).get(sub);
				} else {
					return null;
				}
			}
			if (obj == null) return null;
		}
		return obj;
	}

	private static boolean setCheatField(String fullTarget, int newVal, ClassLoader loader) {
		int hashIdx = fullTarget.indexOf('#');
		if (hashIdx < 0) return false;
		String path = fullTarget.substring(0, hashIdx);
		String fieldExpr = fullTarget.substring(hashIdx + 1);

		int arrayIdx = -1;
		String fName = fieldExpr;
		int brOpen = fieldExpr.indexOf('[');
		int brClose = fieldExpr.indexOf(']');
		if (brOpen >= 0 && brClose > brOpen) {
			try {
				arrayIdx = Integer.parseInt(fieldExpr.substring(brOpen + 1, brClose));
				fName = fieldExpr.substring(0, brOpen);
			} catch (Throwable t) {}
		}

		String targetClassSimpleName = null;
		int dotInField = fName.indexOf('.');
		if (dotInField >= 0) {
			targetClassSimpleName = fName.substring(0, dotInField);
			fName = fName.substring(dotInField + 1);
		}

		// 1. Check if path starts from Screen
		if ("Screen".equals(path) || path.startsWith("Screen.") || path.startsWith("Screen[")) {
			Display disp = Mobile.getActiveDisplay();
			Object obj = (disp != null) ? disp.getCurrent() : null;
			if (obj == null) return false;
			String sub = path.startsWith("Screen.") ? path.substring(7) : (path.startsWith("Screen[") ? path.substring(6) : "");
			if (!sub.isEmpty()) {
				obj = resolveObjectFromPath(obj, sub);
			}
			return applyValueToObjectField(obj, targetClassSimpleName, fName, arrayIdx, newVal);
		}

		// 2. Check if path starts from App
		if ("App".equals(path) || path.startsWith("App.") || path.startsWith("App[")) {
			Object obj = null;
			if (loader instanceof org.recompile.mobile.MIDletLoader) {
				obj = ((org.recompile.mobile.MIDletLoader) loader).mainInst;
			}
			if (obj == null && Mobile.getPlatform() != null && Mobile.getPlatform().loader != null) {
				obj = Mobile.getPlatform().loader.mainInst;
			}
			if (obj == null) return false;
			String sub = path.startsWith("App.") ? path.substring(4) : (path.startsWith("App[") ? path.substring(3) : "");
			if (!sub.isEmpty()) {
				obj = resolveObjectFromPath(obj, sub);
			}
			return applyValueToObjectField(obj, targetClassSimpleName, fName, arrayIdx, newVal);
		}

		// 3. Static class or static object reference in class
		if (loader != null) {
			String[] tokens = path.split("\\.");
			Class<?> cls = null;
			int classTokenCount = 0;
			for (int i = tokens.length; i >= 1; i--) {
				StringBuilder sb = new StringBuilder();
				for (int j = 0; j < i; j++) {
					String tok = tokens[j];
					int bOpen = tok.indexOf('[');
					if (bOpen >= 0) tok = tok.substring(0, bOpen);
					if (j > 0) sb.append(".");
					sb.append(tok);
				}
				try {
					cls = Class.forName(sb.toString(), false, loader);
					classTokenCount = i;
					break;
				} catch (Throwable t) {}
			}

			if (cls != null) {
				if (classTokenCount == tokens.length) {
					return applyValueToStaticField(cls, targetClassSimpleName, fName, arrayIdx, newVal);
				} else {
					String firstTok = tokens[classTokenCount];
					int bOpen = firstTok.indexOf('[');
					String sfName = (bOpen >= 0) ? firstTok.substring(0, bOpen) : firstTok;
					Object obj = null;
					Field sf = findField(cls, null, sfName);
					if (sf != null && Modifier.isStatic(sf.getModifiers())) {
						try {
							sf.setAccessible(true);
							obj = sf.get(null);
						} catch (Throwable t) {}
					}
					if (obj != null) {
						if (bOpen >= 0) {
							obj = resolveToken(obj, firstTok.substring(bOpen));
						}
						for (int k = classTokenCount + 1; k < tokens.length; k++) {
							if (obj == null) break;
							obj = resolveToken(obj, tokens[k]);
						}
						if (obj != null) {
							return applyValueToObjectField(obj, targetClassSimpleName, fName, arrayIdx, newVal);
						}
					}
				}
			}
		}

		return false;
	}

	private static boolean applyValueToObjectField(Object obj, String targetClassSimpleName, String fName, int arrayIdx, int newVal) {
		if (obj == null) return false;
		if (obj.getClass().isArray() && (fName == null || fName.isEmpty())) {
			if (arrayIdx >= 0) {
				if (obj instanceof int[]) { ((int[]) obj)[arrayIdx] = newVal; return true; }
				if (obj instanceof long[]) { ((long[]) obj)[arrayIdx] = (long) newVal; return true; }
				if (obj instanceof short[]) { ((short[]) obj)[arrayIdx] = (short) newVal; return true; }
				if (obj instanceof byte[]) { ((byte[]) obj)[arrayIdx] = (byte) newVal; return true; }
			}
			return false;
		}
		Field f = findField(obj.getClass(), targetClassSimpleName, fName);
		if (f == null || Modifier.isFinal(f.getModifiers())) return false;
		try {
			f.setAccessible(true);
			if (arrayIdx >= 0) {
				Object arr = f.get(obj);
				if (arr instanceof int[]) { ((int[]) arr)[arrayIdx] = newVal; return true; }
				if (arr instanceof long[]) { ((long[]) arr)[arrayIdx] = (long) newVal; return true; }
				if (arr instanceof short[]) { ((short[]) arr)[arrayIdx] = (short) newVal; return true; }
				if (arr instanceof byte[]) { ((byte[]) arr)[arrayIdx] = (byte) newVal; return true; }
			} else {
				if (f.getType() == byte.class) { f.setByte(obj, (byte) newVal); return true; }
				if (f.getType() == short.class) { f.setShort(obj, (short) newVal); return true; }
				if (f.getType() == int.class) { f.setInt(obj, newVal); return true; }
				if (f.getType() == long.class) { f.setLong(obj, (long) newVal); return true; }
			}
		} catch (Throwable t) {
			System.err.println("[Cheat] Error setting object field " + fName + ": " + t);
		}
		return false;
	}

	private static boolean applyValueToStaticField(Class<?> cls, String targetClassSimpleName, String fName, int arrayIdx, int newVal) {
		if (cls == null) return false;
		Field f = findField(cls, targetClassSimpleName, fName);
		if (f == null || !Modifier.isStatic(f.getModifiers()) || Modifier.isFinal(f.getModifiers())) return false;
		try {
			f.setAccessible(true);
			if (arrayIdx >= 0) {
				Object arr = f.get(null);
				if (arr instanceof int[]) { ((int[]) arr)[arrayIdx] = newVal; return true; }
				if (arr instanceof long[]) { ((long[]) arr)[arrayIdx] = (long) newVal; return true; }
				if (arr instanceof short[]) { ((short[]) arr)[arrayIdx] = (short) newVal; return true; }
				if (arr instanceof byte[]) { ((byte[]) arr)[arrayIdx] = (byte) newVal; return true; }
			} else {
				if (f.getType() == byte.class) { f.setByte(null, (byte) newVal); return true; }
				if (f.getType() == short.class) { f.setShort(null, (short) newVal); return true; }
				if (f.getType() == int.class) { f.setInt(null, newVal); return true; }
				if (f.getType() == long.class) { f.setLong(null, (long) newVal); return true; }
			}
		} catch (Throwable t) {
			System.err.println("[Cheat] Error setting static field " + fName + ": " + t);
		}
		return false;
	}
}
