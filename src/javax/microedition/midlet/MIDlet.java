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
package javax.microedition.midlet;

import java.util.HashMap;
import java.io.File;
import java.io.InputStream;
import java.io.FileOutputStream;
import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.net.URL;
import java.net.HttpURLConnection;
import java.net.URLConnection;
import java.net.URLDecoder;

import javax.microedition.io.*;
import javax.microedition.lcdui.*;
import javax.microedition.lcdui.game.*;
import javax.microedition.pki.*;
import javax.microedition.rms.*;

import org.recompile.mobile.SdlMixerManager;

public abstract class MIDlet {

	public static HashMap<String, String> properties;
	public static String gameFileDir = ".";

	private Display display = new Display();
	private boolean destroying = false;

	protected MIDlet() {
	}

	public final int checkPermission(String permission) {
		// 0 - denied; 1 - allowed; -1 unknown
		return -1;
	}

	protected abstract void destroyApp(boolean unconditional) throws MIDletStateChangeException;

	public String getAppProperty(String key) {
		if (properties == null) {
			return null;
		}
		String val = properties.get(key);
		if (val == null && key != null) {
			String lowerKey = key.toLowerCase();
			if (lowerKey.contains("certificate") || lowerKey.contains("signature") || lowerKey.contains("rsa")
					|| lowerKey.contains("sha1")) {
				System.out.println("[MIDlet] Auto-spoofing signature/certificate check for key: " + key);
				return "MIIB0zCCAXAGByqGSM44BAMwggFLAoGBAIIB0zCCAXAGByqGSM44BAM=";
			}
		}
		return val;
	}

	public static void initAppProperties(HashMap<String, String> initProperties) {
		properties = initProperties;
	}

	public final void notifyDestroyed() {
		if (destroying) {
			return;
		}
		destroying = true;

		// Find which session this MIDlet belongs to
		int currentIdx = -1;
		for (int i = 0; i < org.recompile.mobile.Mobile.sessions.size(); i++) {
			org.recompile.mobile.Mobile.GameSession s = org.recompile.mobile.Mobile.sessions.get(i);
			if (s.loader != null && s.loader.mainInst == this) {
				currentIdx = i;
				break;
			}
		}

		System.out.println("[notifyDestroyed] Game requested destroy. Caller index: " + currentIdx
				+ ", Active index: " + org.recompile.mobile.Mobile.activeSessionIndex
				+ ", Sessions count: " + org.recompile.mobile.Mobile.sessions.size());

		if (org.recompile.mobile.Mobile.isRestartingSession) {
			System.out.println("[notifyDestroyed] Session is restarting, skipping session removal.");
			try {
				destroyApp(true);
			} catch (Exception e) {
				System.out.println("[notifyDestroyed] Exception during destroyApp: " + e.getMessage());
			}
			destroying = false;
			return;
		}

		// If this MIDlet is not registered in the active sessions list (e.g., it was already
		// closed by closeSession() or is an isolated instance), do not remove any other session.
		if (currentIdx == -1) {
			System.out.println("[notifyDestroyed] Caller MIDlet not in active sessions list, skipping session removal.");
			try {
				destroyApp(true);
			} catch (Exception e) {
				System.out.println("[notifyDestroyed] Exception during destroyApp: " + e.getMessage());
			}
			destroying = false;
			return;
		}

		// If this MIDlet is not the active session (i.e., it is in the background),
		// we ignore the destroy request to keep it alive in the session history so the
		// user can return to it.
		if (currentIdx != org.recompile.mobile.Mobile.activeSessionIndex) {
			System.out.println("[notifyDestroyed] Ignored destroy request from background session: " + currentIdx);
			destroying = false;
			return;
		}

		try {
			destroyApp(true);
		} catch (Exception e) {
			System.out.println("[notifyDestroyed] Exception during destroyApp: " + e.getMessage());
			e.printStackTrace();
		}

		int idxToRemove = currentIdx;
		if (idxToRemove >= 0 && idxToRemove < org.recompile.mobile.Mobile.sessions.size()) {
			org.recompile.mobile.Mobile.GameSession session = org.recompile.mobile.Mobile.sessions.get(idxToRemove);
			System.out.println("[notifyDestroyed] Removing session at index: " + idxToRemove + " (" + session.appName + ")");
			org.recompile.freej2me.SessionLogger.log("GAME_DESTROY", "Self", "Game called notifyDestroyed(): " + session.appName + " (Session " + idxToRemove + ")");
			if (session.loader != null) {
				session.loader.closeFileSystem();
			}
			org.recompile.mobile.Mobile.sessions.remove(idxToRemove);
		}

		System.out.println(
				"[notifyDestroyed] Sessions count after removal: " + org.recompile.mobile.Mobile.sessions.size());

		if (!org.recompile.mobile.Mobile.sessions.isEmpty()) {
			int targetIdx = idxToRemove - 1;
			if (targetIdx < 0) {
				targetIdx = 0;
			}
			if (targetIdx >= org.recompile.mobile.Mobile.sessions.size()) {
				targetIdx = org.recompile.mobile.Mobile.sessions.size() - 1;
			}

			System.out.println("[notifyDestroyed] Switching to remaining session index: " + targetIdx);
			org.recompile.mobile.Mobile.activeSessionIndex = -1;
			org.recompile.mobile.Mobile.switchToSession(targetIdx);

			if (org.recompile.freej2me.Anbu.instance != null) {
				org.recompile.freej2me.Anbu.instance.onSessionSwitched();
			}
		} else {
			System.out.println("[notifyDestroyed] No remaining sessions. Standing by for new game from launcher.");
			org.recompile.mobile.Mobile.activeSessionIndex = -1;
			org.recompile.mobile.Mobile.setPlatform(null);
			org.recompile.mobile.Mobile.setDisplay(null);
			org.recompile.mobile.Mobile.saveStateFile();
			if (org.recompile.freej2me.Anbu.instance != null) {
				org.recompile.freej2me.Anbu.instance.onSessionSwitched();
			} else {
				org.recompile.mobile.SdlMixerManager.shutdown();
				System.exit(0);
			}
		}
	}

	public final void notifyPaused() {
	}

	protected abstract void pauseApp();

	public static String downloadJarIfRedirected(String urlString, String saveDir) {
		HttpURLConnection conn = null;
		try {
			String currentUrl = urlString;
			int redirectCount = 0;
			boolean redirected = false;

			while (redirectCount < 10) {
				URL url = new URL(currentUrl);
				URLConnection rawConn = url.openConnection();
				if (!(rawConn instanceof HttpURLConnection)) {
					break;
				}
				conn = (HttpURLConnection) rawConn;
				conn.setInstanceFollowRedirects(false);
				conn.setConnectTimeout(10000);
				conn.setReadTimeout(10000);
				conn.setRequestProperty("User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64)");

				int status = conn.getResponseCode();
				if (status == HttpURLConnection.HTTP_MOVED_TEMP
						|| status == HttpURLConnection.HTTP_MOVED_PERM
						|| status == 307
						|| status == 308
						|| status == 303) {

					String newUrl = conn.getHeaderField("Location");
					if (newUrl == null) {
						break;
					}
					URL base = new URL(currentUrl);
					URL next = new URL(base, newUrl);
					currentUrl = next.toExternalForm();
					redirectCount++;
					conn.disconnect();
					redirected = true;
				} else {
					break;
				}
			}

			if (redirected) {
				System.out.println("[platformRequest] Redirected to URL: " + currentUrl);
			}

			// Open final connection if not already open or disconnected
			URL finalUrl = new URL(currentUrl);
			URLConnection rawConn = finalUrl.openConnection();
			if (rawConn instanceof HttpURLConnection) {
				conn = (HttpURLConnection) rawConn;
				conn.setConnectTimeout(10000);
				conn.setReadTimeout(10000);
				conn.setRequestProperty("User-Agent", "Mozilla/5.0 (Windows NT 10.0; Win64; x64)");
			}

			// Extract file name
			String fileName = null;
			String disposition = conn.getHeaderField("Content-Disposition");
			if (disposition != null) {
				int index = disposition.indexOf("filename=");
				if (index >= 0) {
					fileName = disposition.substring(index + 9);
					if (fileName.startsWith("\"")) {
						int closingQuote = fileName.indexOf("\"", 1);
						if (closingQuote > 0) {
							fileName = fileName.substring(1, closingQuote);
						}
					}
					// clean up filename
					int lastSlash = fileName.lastIndexOf('/');
					if (lastSlash >= 0) {
						fileName = fileName.substring(lastSlash + 1);
					}
					int lastBackslash = fileName.lastIndexOf('\\');
					if (lastBackslash >= 0) {
						fileName = fileName.substring(lastBackslash + 1);
					}
				}
			}

			if (fileName == null || fileName.trim().isEmpty()) {
				String path = finalUrl.getPath();
				int lastSlash = path.lastIndexOf('/');
				if (lastSlash >= 0) {
					fileName = path.substring(lastSlash + 1);
				} else {
					fileName = path;
				}

				// If filename is generic/empty or doesn't end with .jar, check query parameters
				if (fileName == null || fileName.trim().isEmpty() || !fileName.toLowerCase().endsWith(".jar")) {
					String query = finalUrl.getQuery();
					if (query != null) {
						String[] params = query.split("&");
						for (String param : params) {
							String[] kv = param.split("=");
							if (kv.length == 2 && kv[1].toLowerCase().endsWith(".jar")) {
								fileName = kv[1];
								break;
							}
						}
					}
				}
			}

			if (fileName != null) {
				try {
					fileName = URLDecoder.decode(fileName, "UTF-8");
				} catch (Exception e) {
					// Fallback
				}
			}

			// Check if it is a .jar file
			boolean isJar = false;
			String urlPath = finalUrl.getPath();
			if ((urlPath != null && urlPath.toLowerCase().endsWith(".jar"))
					|| (fileName != null && fileName.toLowerCase().endsWith(".jar"))) {
				isJar = true;
			} else {
				String contentType = conn.getContentType();
				if (contentType != null) {
					String ct = contentType.toLowerCase();
					if (ct.contains("application/java-archive")
							|| ct.contains("application/x-java-archive")
							|| ct.contains("application/x-jar")) {
						isJar = true;
						if (fileName == null || !fileName.toLowerCase().endsWith(".jar")) {
							fileName = "downloaded_game.jar";
						}
					}
				}
			}

			if (isJar) {
				File saveFolder = new File(saveDir);
				if (!saveFolder.exists()) {
					saveFolder.mkdirs();
				}
				File outputFile = new File(saveFolder, fileName);
				System.out.println("[platformRequest] Downloading JAR to: " + outputFile.getAbsolutePath());

				org.recompile.freej2me.Anbu.OverlayText.show("Downloading: " + fileName);

				int contentLength = conn.getContentLength();
				int downloadedBytes = 0;
				int lastPercent = -1;
				long lastUpdate = 0;

				try (InputStream in = conn.getInputStream();
						FileOutputStream out = new FileOutputStream(outputFile)) {
					byte[] buffer = new byte[4096];
					int bytesRead;
					while ((bytesRead = in.read(buffer)) != -1) {
						out.write(buffer, 0, bytesRead);
						downloadedBytes += bytesRead;

						long now = System.currentTimeMillis();
						if (now - lastUpdate >= 100) {
							lastUpdate = now;
							if (contentLength > 0) {
								int percent = (int) ((downloadedBytes * 100L) / contentLength);
								if (percent != lastPercent) {
									lastPercent = percent;
									org.recompile.freej2me.Anbu.OverlayText.show("Downloading: " + percent + "%");
								}
							} else {
								org.recompile.freej2me.Anbu.OverlayText
										.show("Downloading: " + (downloadedBytes / 1024) + " KB");
							}
						}
					}
					out.flush();
				}

				// Check if file name was missing or generic ("file chưa có tên")
				if (isUnnamedFileName(fileName)) {
					String midletName = extractMidletNameFromJar(outputFile);
					if (midletName != null && !midletName.trim().isEmpty()) {
						String cleanName = sanitizeFilename(midletName);
						if (cleanName != null && !cleanName.trim().isEmpty()) {
							String newFileName = cleanName + ".jar";
							File targetFile = new File(saveFolder, newFileName);

							if (!targetFile.getAbsolutePath().equalsIgnoreCase(outputFile.getAbsolutePath())) {
								try {
									java.nio.file.Files.move(outputFile.toPath(), targetFile.toPath(),
											java.nio.file.StandardCopyOption.REPLACE_EXISTING);
									System.out.println("[platformRequest] Renamed/overwrote JAR to MIDlet name: "
											+ targetFile.getName());
									outputFile = targetFile;
								} catch (Exception e) {
									System.out.println("[platformRequest] Failed to rename/overwrite file to "
											+ targetFile.getName() + ": " + e.getMessage());
								}
							}
						}
					}
				}

				org.recompile.freej2me.Anbu.OverlayText.show("Download completed!");
				return outputFile.getName();
			}

		} catch (Exception e) {
			System.out.println("[platformRequest] Error: " + e.getMessage());
			e.printStackTrace();
			org.recompile.freej2me.Anbu.OverlayText.show("Download Failed!");
		} finally {
			if (conn != null) {
				try {
					conn.disconnect();
				} catch (Exception e) {
				}
			}
		}
		return null;
	}

	private static boolean isUnnamedFileName(String name) {
		if (name == null || name.trim().isEmpty()) {
			return true;
		}
		String lower = name.trim().toLowerCase();
		if (!lower.endsWith(".jar")) {
			return true;
		}
		String baseName = lower.substring(0, lower.length() - 4).trim();
		if (baseName.isEmpty()) {
			return true;
		}
		String[] genericNames = {
				"downloaded_game", "downloaded", "download", "game", "file",
				"temp", "tmp", "untitled", "index", "app", "default",
				"noname", "unnamed", "unknown", "midlet", "jarfile"
		};
		for (String g : genericNames) {
			if (baseName.equals(g) || baseName.startsWith(g + "_") || baseName.startsWith(g + "-")) {
				return true;
			}
		}
		if (baseName.matches("^\\d+$")) {
			return true;
		}
		return false;
	}

	private static String sanitizeFilename(String name) {
		if (name == null)
			return null;
		name = name.trim();
		if (name.startsWith("\"") && name.endsWith("\"") && name.length() > 1) {
			name = name.substring(1, name.length() - 1).trim();
		}
		name = name.replaceAll("[\\\\/:*?\"<>|\\x00-\\x1F]", "_").trim();
		name = name.replaceAll("[\\s.]+$", "");
		return name;
	}

	private static String extractMidletNameFromJar(File jarFile) {
		if (jarFile == null || !jarFile.exists() || !jarFile.isFile()) {
			return null;
		}
		try (java.util.zip.ZipFile zip = new java.util.zip.ZipFile(jarFile)) {
			java.util.zip.ZipEntry entry = null;
			java.util.Enumeration<? extends java.util.zip.ZipEntry> entries = zip.entries();
			while (entries.hasMoreElements()) {
				java.util.zip.ZipEntry e = entries.nextElement();
				if (e.getName().equalsIgnoreCase("META-INF/MANIFEST.MF")) {
					entry = e;
					break;
				}
			}
			if (entry != null) {
				try (InputStream is = zip.getInputStream(entry);
						BufferedReader br = new BufferedReader(new InputStreamReader(is, "UTF-8"))) {
					java.util.ArrayList<String> lines = new java.util.ArrayList<String>();
					String line;
					while ((line = br.readLine()) != null) {
						if (line.startsWith(" ")) {
							if (!lines.isEmpty()) {
								lines.set(lines.size() - 1, lines.get(lines.size() - 1) + line.trim());
							}
						} else {
							lines.add(line);
						}
					}

					String midletName = null;
					String midlet1Name = null;

					for (String l : lines) {
						int split = l.indexOf(":");
						if (split > 0) {
							String key = l.substring(0, split).trim();
							String val = l.substring(split + 1).trim();
							if (key.equalsIgnoreCase("MIDlet-Name")) {
								midletName = val;
							} else if (key.equalsIgnoreCase("MIDlet-1")) {
								String[] parts = val.split(",");
								if (parts.length > 0 && !parts[0].trim().isEmpty()) {
									midlet1Name = parts[0].trim();
								}
							}
						}
					}

					if (midletName != null && !midletName.trim().isEmpty()) {
						return midletName.trim();
					}
					if (midlet1Name != null && !midlet1Name.trim().isEmpty()) {
						return midlet1Name.trim();
					}
				}
			}
		} catch (Exception e) {
			System.out.println("[extractMidletNameFromJar] Error reading manifest: " + e.getMessage());
		}
		return null;
	}

	public final boolean platformRequest(String URL) {
		final String finalSaveDir = gameFileDir;
		final String finalURL = URL;
		new Thread(new Runnable() {
			public void run() {
				org.recompile.freej2me.Anbu.OverlayText.show("Downloading...");
				System.out.println("[platformRequest] Initiating request check for: " + finalURL);
				String savedFile = downloadJarIfRedirected(finalURL, finalSaveDir);
				if (savedFile != null) {
					System.out.println("[platformRequest] Saved jar file: " + savedFile);
					String fullPath = new java.io.File(finalSaveDir, savedFile).getAbsolutePath();
					org.recompile.mobile.Mobile.loadAndSwitchToJar(fullPath);
				} else {
					org.recompile.freej2me.Anbu.OverlayText.show("Download failed! Wrong URL?");
					System.out.println("[platformRequest] Request did not result in a jar download.");
				}
			}
		}).start();

		return false;
	}

	public final void _invokePauseApp() {
		try {
			pauseApp();
		} catch (Exception e) {
			e.printStackTrace();
		}
	}

	public final void _invokeStartApp() {
		try {
			startApp();
		} catch (Exception e) {
			e.printStackTrace();
		}
	}

	public final void resumeRequest() {
	}

	protected abstract void startApp() throws MIDletStateChangeException;

	public Display getDisplay() {
		if (display == null) {
			if (Display.display != null) {
				display = Display.display;
			} else if (org.recompile.mobile.Mobile.getDisplay() != null) {
				display = org.recompile.mobile.Mobile.getDisplay();
			} else {
				display = new Display();
			}
		}
		return display;
	}

}
