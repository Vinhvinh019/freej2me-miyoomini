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

		Anbu app = new Anbu(args);

	}

	private final SDL sdl;
	// public Audio au;

	private int lcdWidth;
	private int lcdHeight;

	private final boolean[] pressedKeys = new boolean[128];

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
	private int menuSelectedIndex = 0;
	private int tempScreenRotation = 0;
	private float tempSpeedMultiplier = 1.0f;
	private int tempScaleQuality = 0;
	private boolean tempShowKey = false;
	private boolean tempRunInBackground = false;
	private int tempSessionIndex = 0;
	private long hotkeyPressTime = 0;
	private volatile boolean configuringKeys = false;
	private volatile boolean configCancelled = false;
	private int currentKeyIndex = 0;
	private final String[] keyNames = {
			"Up", "Down", "Left", "Right",
			"Num1", "Num3", "Num7", "Num9", "Num0",
			"KeyFire", "KeyL", "KeyR", "KeyPound", "KeyStar" };
	private final int[] configuredKeys = new int[keyNames.length];
	private int lastPressedCode = 0;
	private int scaleQuality = 0;

	private final SDLConfig config;
	private int fps = 16;
	private int showfps = 0;
	private int showFpsPosition = 0;
	private int tempShowFpsPosition = 0;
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
			globalFont = tmpFont.deriveFont(java.awt.Font.PLAIN, 10f); // 10f biểu thị kích thước 10
		} catch (Exception e) {
			System.err.println("Tải file phông chữ thất bại, sử dụng phông mặc định: " + e.getMessage());
			globalFont = new java.awt.Font("MiSans Normal", java.awt.Font.PLAIN, 10);
		}
		return globalFont;
	}

	public static int CurrentFontSize = 10;

	public static void ChangeFontSize(int size) {
		OverlayText.show("Font: " + size);
		java.awt.Font currentFont = getFont();
		globalFont = currentFont.deriveFont(java.awt.Font.PLAIN, (float) size);
		CurrentFontSize = size;
	}

	public Hashtable<String, Integer> keyMap = new Hashtable<>();

	public Anbu(String args[]) {
		instance = this;
		sdl = new SDL();
		// au=new Audio();

		if (args.length < 3) {
			System.out.println("Số lượng tham số không đúng");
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
		Mobile.getPlatform().rootPath = "/storage/roms/j2me/";

		soundLevel = Integer.parseInt(args[3]);
		// Audio.setVol(soundLevel);

		config = new SDLConfig();
		config.init(appname + lcdWidth + lcdHeight);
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
					if (mult > 1.0) {
						if (now - lastFrameSentRealTime < 16) {
							return;
						}
					}
					lastFrameSentRealTime = now;
					long last = fps - (System.currentTimeMillis() - pretime);
					if (last > 0) {
						Thread.sleep(last);
					}

					pretime = System.currentTimeMillis();
					// System.out.println("cur time2：" + pretime);

					/*
					 * String output;
					 * //System.out.println(">>>sdl interface err");
					 * while (sdl.processErrorOutput.ready() && (output =
					 * sdl.processErrorOutput.readLine()) != null) {
					 * System.out.println(output);
					 * }
					 * //System.out.println("sdl interface err<<<");
					 */

					/*
					 * while (au.processErrorOutput.ready() && (output =
					 * au.processErrorOutput.readLine()) != null) {
					 * System.out.println(output);
					 * }
					 */

					// Send Frame to SDL interface

					int[] data = new int[lcdWidth * lcdHeight];
					byte[] frame = new byte[lcdWidth * lcdHeight * 2];

					// Calculate FPS
					long nowFpsTime = System.currentTimeMillis();
					fpsCount++;
					if (nowFpsTime - lastFpsMeasureTime >= 1000) {
						currentFps = fpsCount;
						fpsCount = 0;
						lastFpsMeasureTime = nowFpsTime;
					}

					// Nếu có overlayText, vẽ lên LCD trước khi lấy RGB
					try {
						if (OverlayText.overlayText != null) {
							java.awt.image.BufferedImage img = Mobile.getPlatform().getLCD();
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

							// Draw background box
							gg.setColor(new java.awt.Color(20, 20, 20, 190));
							gg.fillRoundRect(x, y, textWidth + paddingX * 2, textHeight + paddingY * 2, 6, 6);

							// Draw border
							gg.setColor(new java.awt.Color(200, 200, 200, 200));
							gg.drawRoundRect(x, y, textWidth + paddingX * 2, textHeight + paddingY * 2, 6, 6);

							// Draw text shadow
							gg.setColor(java.awt.Color.BLACK);
							gg.drawString(text, x + paddingX + 1, y + paddingY + ascent + 1);

							// Draw white text
							gg.setColor(java.awt.Color.WHITE);
							gg.drawString(text, x + paddingX, y + paddingY + ascent);

							gg.dispose();
						}
					} catch (Exception ex) {
					}

					Mobile.getPlatform().getLCD().getRGB(0, 0, lcdWidth, lcdHeight, data, 0, lcdWidth);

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

					// gc.drawImage(Mobile.getPlatform().getLCD(), 0, 0, lcdWidth, lcdHeight, null);
					// int[] data=canvas.getRGB(0, 0, lcdWidth, lcdHeight, null, 0, lcdWidth);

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

					try {
						if (sdl.frame != null) {
							sdl.frame.write(frame);
							sdl.frame.flush();
						} else if (!sdl.restarting) {
							throw new java.io.IOException("SDL frame stream is null");
						}
					} catch (Exception e) {
						if (!sdl.restarting) {
							throw e;
						}
						System.out.println("Ignoring write failure during SDL restart: " + e.getMessage());
					}

				} catch (Exception e) {
					System.out.println("Failed to write sdl_interface");
					System.out.println(e.getMessage());

					new Thread(new Runnable() {
						@Override
						public void run() {
							// Mã thực thi bởi luồng
							try {
								Thread.sleep(1000); // Dừng 1 giây
							} catch (InterruptedException e) {
								e.printStackTrace();
							}

							System.exit(0);
						}
					}).start();

					Mobile.destroy();
					sdl.stop();
					SdlMixerManager.shutdown();
					System.exit(0);

				}
			}
		};

		Mobile.getPlatform().setPainter(painter);
		System.out.println("Tệp jar:" + args[0]);

		if (Mobile.getPlatform().loadJar(args[0])) {

			// Start SDL

			sdl.start();

			if (configuringKeys) {
				runKeyConfigWizard();
			}

			// render();

			// Run jar
			Mobile.getPlatform().runJar();
		} else {
			System.out.println("Couldn't load jar...");
			System.exit(0);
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
			configuringKeys = true;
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
		keyMap.put("KeyL", 9);
		keyMap.put("KeyR", 55);
		keyMap.put("KeyPound", 101);
		keyMap.put("KeyStar", 51);
		keyMap.put("KeyFire", 13);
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

	private void showHotkeyGuide() {
		if (configuringKeys || popupShowing) {
			return;
		}
		tempScreenRotation = screenRotation;
		tempSpeedMultiplier = speedMultiplier;
		tempScaleQuality = scaleQuality;
		tempShowKey = showKey;
		tempShowFpsPosition = showFpsPosition;
		tempRunInBackground = org.recompile.mobile.Mobile.runInBackground;
		tempSessionIndex = org.recompile.mobile.Mobile.activeSessionIndex;

		guideShowing = true;
		menuWasShown = true;
		org.recompile.mobile.Mobile.systemMenuOpen = true;
		System.out.println("guideShowing " + guideShowing);
		if (Mobile.getPlatform() != null && Mobile.getPlatform().loader != null) {
			if (!org.recompile.mobile.Mobile.runInBackground) {
				Mobile.getPlatform().loader.pause();
			} else {
				Mobile.getPlatform().pauseAudio();
				Mobile.getPlatform().clearKeyStates();
			}
		}
		try {
			while (guideShowing) {
				if (configuringKeys || popupShowing) {
					guideShowing = false;
					break;
				}
				drawHotkeyGuideScreen();
				try {
					Thread.sleep(100);
				} catch (InterruptedException e) {
				}
			}
		} finally {
			guideShowing = false;
			org.recompile.mobile.Mobile.systemMenuOpen = false;
			System.out.println("guideShowing " + guideShowing);
			if (Mobile.getPlatform() != null && Mobile.getPlatform().loader != null) {
				if (!org.recompile.mobile.Mobile.runInBackground) {
					Mobile.getPlatform().loader.resume();
				} else {
					Mobile.getPlatform().resumeAudio();
				}
			}
		}
	}

	private void drawHotkeyGuideScreen() {
		try {
			BufferedImage img = new BufferedImage(lcdWidth, lcdHeight, BufferedImage.TYPE_INT_RGB);
			java.awt.Graphics2D g = img.createGraphics();

			// Premium dark theme background
			g.setColor(new java.awt.Color(20, 24, 35));
			g.fillRect(0, 0, lcdWidth, lcdHeight);

			// Draw a nice rounded box/border for the table
			int padding = (int) (lcdWidth * 0.05);
			g.setColor(new java.awt.Color(35, 45, 65));
			g.fillRoundRect(padding, padding, lcdWidth - 2 * padding, lcdHeight - 2 * padding, 15, 15);
			g.setColor(new java.awt.Color(60, 80, 110));
			g.setStroke(new java.awt.BasicStroke(2));
			g.drawRoundRect(padding, padding, lcdWidth - 2 * padding, lcdHeight - 2 * padding, 15, 15);

			// Title
			g.setColor(new java.awt.Color(255, 215, 0)); // Gold
			java.awt.Font titleFont = getFont().deriveFont(java.awt.Font.BOLD, 12);
			g.setFont(titleFont);
			String title = "CẤU HÌNH HỆ THỐNG";
			java.awt.FontMetrics fm = g.getFontMetrics();
			int titleX = (lcdWidth - fm.stringWidth(title)) / 2;
			int titleY = padding + (int) (lcdHeight * 0.08);
			g.drawString(title, titleX, titleY);

			// Subtitle
			g.setColor(java.awt.Color.LIGHT_GRAY);
			java.awt.Font subtitleFont = getFont().deriveFont(java.awt.Font.PLAIN, 8);
			g.setFont(subtitleFont);
			String subtitle = "Up/Down: Chọn | Left/Right: Thay đổi";
			fm = g.getFontMetrics();
			int subX = (lcdWidth - fm.stringWidth(subtitle)) / 2;
			int subY = titleY + (int) (lcdHeight * 0.055);
			g.drawString(subtitle, subX, subY);

			// Instructions / Keys guide
			g.setColor(java.awt.Color.WHITE);
			java.awt.Font textFont = getFont().deriveFont(java.awt.Font.PLAIN, 10);
			g.setFont(textFont);
			fm = g.getFontMetrics();

			// Define hotkey items
			String rotationVal = (tempScreenRotation * 90) + "°";
			String speedVal = "x" + tempSpeedMultiplier;
			String qualityVal = tempScaleQuality == 1 ? "Bật" : "Tắt";
			String showKeyVal = tempShowKey ? "Bật" : "Tắt";
			String showFpsVal = "Tắt";
			if (tempShowFpsPosition >= 1)
				showFpsVal = "Vị trí " + String.valueOf(tempShowFpsPosition);
			String runInBgVal = tempRunInBackground ? "Bật" : "Tắt";

			String activeGameVal = "Không có game khác";
			if (org.recompile.mobile.Mobile.sessions.size() > 1) {
				if (tempSessionIndex >= 0 && tempSessionIndex < org.recompile.mobile.Mobile.sessions.size()) {
					activeGameVal = org.recompile.mobile.Mobile.sessions.get(tempSessionIndex).appName;
				}
			}

			String[][] items = {
					{ "Xoay màn hình", rotationVal },
					{ "Tốc độ game", speedVal },
					{ "Mượt hình ảnh", qualityVal },
					{ "Hiển thị mã phím", showKeyVal },
					{ "Hiển thị FPS", showFpsVal },
					{ "Chạy dưới nền", runInBgVal },
					{ "Chuyển game", activeGameVal },
					{ "Cấu hình lại phím", "[Nhấn Start]" }
			};

			int startY = subY + (int) (lcdHeight * 0.04);
			int rowHeight = (int) (lcdHeight * 0.068);
			int col1X = padding + (int) (lcdWidth * 0.08);
			int col2X = padding + (int) (lcdWidth * 0.52);

			for (int i = 0; i < items.length; i++) {
				int y = startY + i * rowHeight;

				// Draw selection background bar for the selected item
				if (i == menuSelectedIndex) {
					g.setColor(new java.awt.Color(55, 80, 120));
					g.fillRoundRect(padding + 5, y, lcdWidth - 2 * padding - 10, rowHeight, 8, 8);
					g.setColor(new java.awt.Color(0, 220, 255)); // Cyan border for selection
					g.setStroke(new java.awt.BasicStroke(1));
					g.drawRoundRect(padding + 5, y, lcdWidth - 2 * padding - 10, rowHeight, 8, 8);
				} else if (i % 2 == 0) {
					// Draw row background for alternating rows
					g.setColor(new java.awt.Color(40, 50, 72));
					g.fillRect(padding + 5, y, lcdWidth - 2 * padding - 10, rowHeight);
				}

				// Text color: Selected item gets yellow/gold, others white/light gray
				if (i == menuSelectedIndex) {
					g.setColor(new java.awt.Color(255, 215, 0)); // Gold
					g.setFont(getFont().deriveFont(java.awt.Font.BOLD, 10));
				} else {
					g.setColor(java.awt.Color.WHITE);
					g.setFont(textFont);
				}

				// Draw Key name
				g.drawString(items[i][0], col1X, y + (rowHeight / 2) + (fm.getAscent() / 2) - 2);

				// Draw Value
				String valText = items[i][1];
				if (i == menuSelectedIndex && i < 7) {
					valText = "< " + valText + " >";
				}

				if (i == menuSelectedIndex) {
					g.setColor(new java.awt.Color(0, 220, 255)); // Cyan for selected value
				} else {
					g.setColor(java.awt.Color.LIGHT_GRAY);
				}
				g.drawString(valText, col2X, y + (rowHeight / 2) + (fm.getAscent() / 2) - 2);
			}

			// Footer instruction
			g.setColor(java.awt.Color.LIGHT_GRAY);
			java.awt.Font footerFont = getFont().deriveFont(java.awt.Font.PLAIN, 8);
			g.setFont(footerFont);
			fm = g.getFontMetrics();
			String footer = "Select: Thoát | Start: Xác nhận";
			int footerX = (lcdWidth - fm.stringWidth(footer)) / 2;
			int footerY = lcdHeight - padding - (int) (lcdHeight * 0.04);
			g.drawString(footer, footerX, footerY);

			g.dispose();

			// Convert BufferedImage to RGB565 byte array and send to SDL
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

			if (sdl.frame != null) {
				sdl.frame.write(frame);
				sdl.frame.flush();
			}
		} catch (Throwable t) {
			System.err.println("Exception in drawHotkeyGuideScreen: " + t.getMessage());
			t.printStackTrace();
		}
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
		org.recompile.mobile.Mobile.runInBackground = Boolean
				.parseBoolean(config.settings.getOrDefault("runInBackground", "true"));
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
						sessionsNames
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

			} catch (Exception e) {
				System.out.println("Failed to start sdl_interface");
				System.out.println(e.getMessage());
				System.exit(0);
			}
		}

		public void stop() {
			keytimer.cancel();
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
		}

		public void setQuality(int quality) {
			config.settings.put("scaleQuality", String.valueOf(quality));
			config.saveConfig();
			scaleQuality = quality;
			restart();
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
									if (code == 9) {
										hotKeyPress = isPressed;
										System.out.println("Hotkey: " + hotKeyPress);
										if (!isPressed) {
											if (!menuWasShown) {
												final int mobikey = getMobileKey(code, true);
												if (mobikey != 0) {
													Mobile.getPlatform().keyPressed(mobikey);
													scheduler.schedule(new Runnable() {
														public void run() {
															Mobile.getPlatform().keyReleased(mobikey);
														}
													}, 300, java.util.concurrent.TimeUnit.MILLISECONDS);
												}
											}
										} else {
											menuWasShown = false;
											final long pressTime = System.currentTimeMillis();
											hotkeyPressTime = pressTime;
											if (configuringKeys) {
												scheduler.schedule(new Runnable() {
													public void run() {
														if (hotKeyPress && hotkeyPressTime == pressTime
																&& configuringKeys) {
															System.out.println(
																	"Hotkey held for 2 seconds during configuration. Cancelling...");
															configCancelled = true;
															configuringKeys = false;
															menuWasShown = true;
														}
													}
												}, 2000, java.util.concurrent.TimeUnit.MILLISECONDS);
											}
										}
										continue keyReadLoop;
									}

									if (code == 0x1B || code == -1 || code == 0x4000004a) {
										Mobile.destroy();
										sdl.stop();
										SdlMixerManager.shutdown();
										System.exit(0);
										return;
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
										if (justPressed) {
											int up = 0x40000052, down = 0x40000051, left = 0x40000050,
													right = 0x4000004F;

											int visualUp = up;
											int visualDown = down;
											int visualLeft = left;
											int visualRight = right;

											if (screenRotation == 1) {
												visualUp = right;
												visualDown = left;
												visualLeft = up;
												visualRight = down;
											} else if (screenRotation == 2) {
												visualUp = down;
												visualDown = up;
												visualLeft = right;
												visualRight = left;
											} else if (screenRotation == 3) {
												visualUp = left;
												visualDown = right;
												visualLeft = down;
												visualRight = up;

											}

											if (code == visualUp) {
												menuSelectedIndex = (menuSelectedIndex - 1 + 8) % 8;
											} else if (code == visualDown) {
												menuSelectedIndex = (menuSelectedIndex + 1) % 8;
											} else if (code == visualLeft) {
												handleMenuChange(false);
											} else if (code == visualRight) {
												handleMenuChange(true);
											} else if (code == 55) { // Start key
												handleMenuConfirm();
											} else if (code == 9) { // Select key
												guideShowing = false;
											}
										}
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
								case 1:// Chế độ cảm ứng (chạm)

									x = ((din[1] << 8) & 0xFF00) | (din[2] & 0x00FF);
									y = ((din[3] << 8) & 0xFF00) | (din[4] & 0x00FF);

									if (din[0] % 2 == 0)// Nhả
									{

										// System.out.println("Chuột thả x:"+x+" y:"+y);
										Mobile.getPlatform().pointerReleased(x, y);

										press = false;
									} else {
										if (press)
											return;
										// System.out.println("Chuột nhấn x:"+x+" y:"+y);
										Mobile.getPlatform().pointerPressed(x, y);

										press = true;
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

							if (din[0] % 2 == 0) {
								// Key released
								// System.out.println("keyReleased: " + Integer.toString(mobikey));
								Mobile.getPlatform().keyReleased(mobikey);
								pressedKeys[mobikeyN] = false;

								// System.out.println("Phím nhả");
							} else {
								// Key pressed or repeated
								if (pressedKeys[mobikeyN] == false) {
									// System.out.println("keyPressed: " + Integer.toString(mobikey));
									Mobile.getPlatform().keyPressed(mobikey);

									// System.out.println("Phím nhấn");
								} else {
									// System.out.println("keyRepeated: " + Integer.toString(mobikey));
									Mobile.getPlatform().keyRepeated(mobikey);
									// System.out.println("Phím lặp");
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
	public static float speedMultiplier = 1.0f;
	public static Boolean showKey = false;
	public static int screenRotation = 0;

	private static final float[] SPEED_STEPS = {
			0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f, 0.9f, 1.0f, 1.2f, 1.5f, 2.0f, 3.0f, 5.0f, 7.0f, 10.0f,
			15.0f, 20.0f
	};

	public void onSessionSwitched() {
		guideShowing = false;
		lcdWidth = org.recompile.mobile.Mobile.getPlatform().lcdWidth;
		lcdHeight = org.recompile.mobile.Mobile.getPlatform().lcdHeight;
		screenRotation = Integer
				.parseInt(config.settings.getOrDefault("rotation_" + lcdWidth + "x" + lcdHeight, "0"));
		speedMultiplier = Float.parseFloat(config.settings.getOrDefault("speedMultiplier", "1.2"));
		org.recompile.mobile.Mobile.setSpeedMultiplier(speedMultiplier);
		// sdl.restart();
		GetConfigKey();
		configuringKeys = false;
	}

	private void handleSdlCommand(int cmdId, int value) {
		System.out.println("handleSdlCommand: cmdId=" + cmdId + ", value=" + value);
		switch (cmdId) {
			case 0x01: // CMD_OPEN_MENU
				guideShowing = true; // Block painter rendering loop
				org.recompile.mobile.SdlMixerManager.systemMute = true;
				org.recompile.mobile.SdlMixerManager tempMute = new org.recompile.mobile.SdlMixerManager();
				tempMute.sdlMixerSetVolume(0);
				tempMute.sdlMixerSetVolumeWav(0);
				Mobile.getPlatform().clearKeyStates();
				break;

			case 0x02: // CMD_CLOSE_MENU
				guideShowing = false; // Resume painter rendering loop
				org.recompile.mobile.SdlMixerManager.systemMute = false;
				org.recompile.mobile.SdlMixerManager tempRestore = new org.recompile.mobile.SdlMixerManager();
				tempRestore.sdlMixerSetVolume(soundLevel);
				tempRestore.sdlMixerSetVolumeWav(soundLevel);
				break;

			case 0x03: // CMD_SET_ROTATION
				screenRotation = value;
				config.settings.put("rotation_" + lcdWidth + "x" + lcdHeight, String.valueOf(screenRotation));
				config.saveConfig();
				guideShowing = false;
				sdl.restart();
				GetConfigKey();
				break;

			case 0x04: // CMD_SET_SPEED
				float speed = value / 10.0f; // Decode speed factor
				org.recompile.mobile.Mobile.setSpeedMultiplier(speed);
				break;

			case 0x05: // CMD_SET_SHOW_KEY
				showKey = (value == 1);
				break;

			case 0x06: // CMD_SET_SHOW_FPS
				showFpsPosition = value;
				break;

			case 0x07: // CMD_SET_RUN_IN_BG
				org.recompile.mobile.Mobile.runInBackground = (value == 1);
				break;

			case 0x08: // CMD_SWITCH_GAME
				if (value >= 0 && value < org.recompile.mobile.Mobile.sessions.size()
						&& value != org.recompile.mobile.Mobile.activeSessionIndex) {
					guideShowing = false;
					org.recompile.mobile.Mobile.switchToSession(value);

					// Update local screen resolution to match the new session
					// lcdWidth = org.recompile.mobile.Mobile.getPlatform().lcdWidth;
					// lcdHeight = org.recompile.mobile.Mobile.getPlatform().lcdHeight;

					// Re-load configurations for the target game session
					// screenRotation = Integer
					// .parseInt(config.settings.getOrDefault("rotation_" + lcdWidth + "x" +
					// lcdHeight, "0"));
					speedMultiplier = Float.parseFloat(config.settings.getOrDefault("speedMultiplier", "1.2"));
					org.recompile.mobile.Mobile.setSpeedMultiplier(speedMultiplier);

					// sdl.restart();
					// GetConfigKey();
					// configuringKeys = false;
				}
				break;

			case 0x09: // CMD_SET_SCALE_QUALITY
				scaleQuality = value;
				config.settings.put("scaleQuality", String.valueOf(scaleQuality));
				config.saveConfig();
				guideShowing = false;
				sdl.restart();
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
					}
				}).start();
				break;
		}
	}

	private void handleMenuChange(boolean right) {
		switch (menuSelectedIndex) {
			case 0: // Xoay màn hình
				if (right) {
					tempScreenRotation = (tempScreenRotation + 1) % 4;
				} else {
					tempScreenRotation = (tempScreenRotation + 3) % 4;
				}
				break;

			case 1: // Tốc độ game
				int index = 9; // Default to x1.0
				float minDiff = Float.MAX_VALUE;
				for (int i = 0; i < SPEED_STEPS.length; i++) {
					float diff = Math.abs(SPEED_STEPS[i] - tempSpeedMultiplier);
					if (diff < minDiff) {
						minDiff = diff;
						index = i;
					}
				}
				if (right) {
					if (index < SPEED_STEPS.length - 1) {
						index++;
					}
				} else {
					if (index > 0) {
						index--;
					}
				}
				tempSpeedMultiplier = SPEED_STEPS[index];
				break;

			case 2: // Mượt hình ảnh (scaleQuality)
				tempScaleQuality = tempScaleQuality == 1 ? 0 : 1;
				break;

			case 3: // Hiển thị mã phím (showKey)
				tempShowKey = !tempShowKey;
				break;

			case 4: // Hiển thị FPS
				if (right) {
					tempShowFpsPosition = (tempShowFpsPosition + 1) % 5;
				} else {
					tempShowFpsPosition = (tempShowFpsPosition + 4) % 5;
				}
				break;

			case 5: // Chạy dưới nền
				tempRunInBackground = !tempRunInBackground;
				break;

			case 6: // Chuyển game
				int sessionCount = org.recompile.mobile.Mobile.sessions.size();
				if (sessionCount > 1) {
					if (right) {
						tempSessionIndex = (tempSessionIndex + 1) % sessionCount;
					} else {
						tempSessionIndex = (tempSessionIndex - 1 + sessionCount) % sessionCount;
					}
				}
				break;

			case 7: // Cấu hình lại phím (Key config wizard)
				// Left/Right does nothing
				break;
		}
	}

	private void handleMenuConfirm() {
		if (menuSelectedIndex == 7) { // Cấu hình lại phím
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
				}
			}).start();
		} else if (menuSelectedIndex == 6) { // Chuyển game
			if (org.recompile.mobile.Mobile.sessions.size() > 1
					&& tempSessionIndex != org.recompile.mobile.Mobile.activeSessionIndex) {
				guideShowing = false;
				org.recompile.mobile.Mobile.switchToSession(tempSessionIndex);
			}
		} else {
			boolean needsSdlRestart = false;

			if (tempScreenRotation != screenRotation) {
				screenRotation = tempScreenRotation;
				config.settings.put("rotation_" + lcdWidth + "x" + lcdHeight, String.valueOf(screenRotation));
				needsSdlRestart = true;
			}

			if (tempScaleQuality != scaleQuality) {
				scaleQuality = tempScaleQuality;
				config.settings.put("scaleQuality", String.valueOf(scaleQuality));
				needsSdlRestart = true;
			}

			if (tempSpeedMultiplier != speedMultiplier) {
				speedMultiplier = tempSpeedMultiplier;
				org.recompile.mobile.Mobile.setSpeedMultiplier(speedMultiplier);
				config.settings.put("speedMultiplier", String.valueOf(speedMultiplier));
			}

			if (tempShowKey != showKey) {
				showKey = tempShowKey;
				config.settings.put("showKey", String.valueOf(showKey));
			}

			if (tempShowFpsPosition != showFpsPosition) {
				showFpsPosition = tempShowFpsPosition;
				config.settings.put("showFpsPosition", String.valueOf(showFpsPosition));
			}

			if (tempRunInBackground != org.recompile.mobile.Mobile.runInBackground) {
				org.recompile.mobile.Mobile.runInBackground = tempRunInBackground;
				config.settings.put("runInBackground", String.valueOf(org.recompile.mobile.Mobile.runInBackground));
			}

			config.saveConfig();

			if (needsSdlRestart) {
				sdl.restart();
				GetConfigKey();
			}

			guideShowing = false;
		}
	}

	private int getMobileKey(int keycode, boolean isPressed) {
		if (isPressed) {
			if (showKey)
				OverlayText.show("Mã phím:" + keycode);
			System.out.println("Mã phím:" + keycode);
		}

		if (useFlag == 1) {
			switch (keycode) {
				case 0x40000052:
					return Mobile.NOKIA_UP;
				case 0x40000051:
					return Mobile.NOKIA_DOWN;
				case 0x40000050:
					return Mobile.NOKIA_LEFT;
				case 0x4000004F:
					return Mobile.NOKIA_RIGHT;
				case 0x0D:
					return Mobile.NOKIA_SOFT3;
				case 0x6F:
					return Mobile.NOKIA_SOFT3;// Dành riêng cho phím OK của joystick phải (L3)

			}
		}

		else if (useFlag == 2) {
			switch (keycode) {
				case 0x40000052:
					return Mobile.NOKIA_UP;
				case 0x40000051:
					return Mobile.NOKIA_DOWN;
				case 0x40000050:
					return Mobile.NOKIA_LEFT;
				case 0x4000004F:
					return Mobile.NOKIA_RIGHT;
				case 0x0D:
					return Mobile.NOKIA_SOFT3;
				case 0x6F:
					return Mobile.NOKIA_SOFT3;

				case 0x30:
					return 109;// m=0
				case 0x31:
					return 114;// r=1
				case 0x33:
					return 121;// y=3
				case 0x37:
					return 118;// v=7
				case 0x39:
					return 110;// n=9
				case 0x65:
					return 117;// * u
				case 0x72:
					return 106;// # j
			}
		}

		else if (useFlag == 3) {
			switch (keycode) {
				case 0x40000052:
					return Mobile.SIEMENS_UP;
				case 0x40000051:
					return Mobile.SIEMENS_DOWN;
				case 0x40000050:
					return Mobile.SIEMENS_LEFT;
				case 0x4000004F:
					return Mobile.SIEMENS_RIGHT;
				case 0x71:
					return Mobile.SIEMENS_SOFT1;
				case 0x77:
					return Mobile.SIEMENS_SOFT2;
				case 0x0D:
					return Mobile.SIEMENS_FIRE;
				case 0x6F:
					return Mobile.SIEMENS_FIRE;
			}
		}

		else if (useFlag == 4) {
			switch (keycode) {
				case 0x40000052:
					return Mobile.MOTOROLA_UP;
				case 0x40000051:
					return Mobile.MOTOROLA_DOWN;
				case 0x40000050:
					return Mobile.MOTOROLA_LEFT;
				case 0x4000004F:
					return Mobile.MOTOROLA_RIGHT;
				case 0x71:
					return Mobile.MOTOROLA_SOFT1;
				case 0x77:
					return Mobile.MOTOROLA_SOFT2;
				case 0x0D:
					return Mobile.MOTOROLA_FIRE;
				case 0x6F:
					return Mobile.MOTOROLA_FIRE;
			}
		}
		if (keycode == keyMap.get("Up")) {
			return Mobile.KEY_NUM2;
		}
		if (keycode == keyMap.get("Down")) {
			return Mobile.KEY_NUM8;
		}
		if (keycode == keyMap.get("Left")) {
			return Mobile.KEY_NUM4;
		}

		if (keycode == keyMap.get("Right")) {
			return Mobile.KEY_NUM6;
		}

		else if (keycode == keyMap.get("Num1")) {
			return Mobile.KEY_NUM1;
		} else if (keycode == keyMap.get("Num3")) {
			return Mobile.KEY_NUM3;
		} else if (keycode == keyMap.get("Num7")) {
			return Mobile.KEY_NUM7;
		} else if (keycode == keyMap.get("Num9")) {
			return Mobile.KEY_NUM9;
		} else if (keycode == keyMap.get("KeyL")) {
			return Mobile.NOKIA_SOFT1;
		} else if (keycode == keyMap.get("KeyR"))
			return Mobile.NOKIA_SOFT2;
		else if (keycode == keyMap.get("KeyPound"))
			return Mobile.KEY_POUND;
		else if (keycode == keyMap.get("KeyStar")) {
			return Mobile.KEY_STAR;
		} else if (keycode == keyMap.get("KeyFire"))
			return Mobile.NOKIA_SOFT3;
		else if (keycode == keyMap.get("Num0")) {
			return Mobile.KEY_NUM0;
		}

		// keycode là mã bàn phím tương ứng của SDL
		switch (keycode) {
			case 0x30:
				return Mobile.KEY_NUM0;
			case 0x31:
				return Mobile.KEY_NUM1;
			case 0x32:
				return Mobile.KEY_NUM2;
			case 0x33:
				return Mobile.KEY_NUM3;
			case 0x34:
				return Mobile.KEY_NUM4;
			case 0x35:
				return Mobile.KEY_NUM5;
			case 0x36:
				return Mobile.KEY_NUM6;
			case 0x37:
				return Mobile.KEY_NUM7;
			case 0x38:
				return Mobile.KEY_NUM8;
			case 0x39:
				return 0;
			case 0x2A:
				return Mobile.KEY_STAR;// *
			case 0x23:
				return Mobile.KEY_POUND;// #

			case 0x40000052:
				return Mobile.KEY_NUM2;
			case 0x40000051:
				return Mobile.KEY_NUM8;
			case 0x40000050:
				return Mobile.KEY_NUM4;
			case 0x4000004F:
				return Mobile.KEY_NUM6;

			case 0x0D:
				return Mobile.KEY_NUM5;
			case 0x6F:
				return Mobile.KEY_NUM5;

			case 0x71:
				return Mobile.NOKIA_SOFT1; // SDLK_q
			case 0x77:
				return Mobile.NOKIA_SOFT2; // SDLK_w
			case 0x65:
				return Mobile.KEY_STAR; // SDLK_e
			case 0x72:
				return Mobile.KEY_POUND; //// SDLK_r

			case 0x64:
				if (isPressed) {
					if (soundLevel > 20)
						soundLevel -= 20;
					else
						soundLevel = 0;
					// System.out.println("Âm lượng:"+soundLevel);
					// Audio.setVol(soundLevel);
					config.settings.put("sound", String.valueOf(soundLevel));
					config.saveConfig();
				}
				break;
			case 0x75:
				if (isPressed) {
					if (soundLevel < 80)
						soundLevel += 20;
					else
						soundLevel = 100;
					// Audio.setVol(soundLevel);
					config.settings.put("sound", String.valueOf(soundLevel));
					config.saveConfig();
					// System.out.println("Âm lượng:"+soundLevel);
				}
				break;

			// Inverted Num Pad — Bàn phím số nhỏ
			case 0x40000059:
				return Mobile.KEY_NUM7; // SDLK_KP_1
			case 0x4000005A:
				return Mobile.KEY_NUM8; // SDLK_KP_2
			case 0x4000005B:
				return Mobile.KEY_NUM9; // SDLK_KP_3
			case 0x4000005C:
				return Mobile.KEY_NUM4; // SDLK_KP_4
			case 0x4000005D:
				return Mobile.KEY_NUM5; // SDLK_KP_5
			case 0x4000005E:
				return Mobile.KEY_NUM6; // SDLK_KP_6
			case 0x4000005F:
				return Mobile.KEY_NUM1; // SDLK_KP_7
			case 0x40000060:
				return Mobile.KEY_NUM2; // SDLK_KP_8
			case 0x40000061:
				return Mobile.KEY_NUM3; // SDLK_KP_9
			case 0x40000062:
				return Mobile.KEY_NUM0; // SDLK_KP_0

			case 0x63:// c
				// Chuyển chế độ phím
				if (isPressed) {
					useFlag = (useFlag + 1) % 5;
					if (useFlag == 0) {
						config.settings.put("phone", "p");
					} else if (useFlag == 1) {
						config.settings.put("phone", "n");
					} else if (useFlag == 2) {
						config.settings.put("phone", "e");
					} else if (useFlag == 3) {
						config.settings.put("phone", "s");
					} else if (useFlag == 4) {
						config.settings.put("phone", "m");
					}
					showfps = 0;
					config.saveConfig();
				}
				break;

			// F4 - Quit
			case -1:
				// au.stop();
				Mobile.destroy();
				sdl.stop();
				SdlMixerManager.shutdown();

				System.exit(0);
				break;

			// ESC - Quit
			case 0x1B:
				// au.stop();
				Mobile.destroy();
				sdl.stop();
				SdlMixerManager.shutdown();

				System.exit(0);
				break;

			// HOME - Quit
			case 0x4000004a:
				// au.stop();
				Mobile.destroy();
				sdl.stop();
				SdlMixerManager.shutdown();

				System.exit(0);
				break;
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
