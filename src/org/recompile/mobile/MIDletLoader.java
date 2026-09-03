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
import java.io.File;
import java.io.BufferedReader;
import java.io.InputStreamReader;
import java.io.ByteArrayOutputStream;
import java.io.ByteArrayInputStream;
import java.io.IOException;

import java.net.URL;
import java.net.URLClassLoader;
import org.recompile.freej2me.CrashLogger;

import java.lang.ClassLoader;
import java.lang.reflect.Constructor;
import java.lang.reflect.InvocationTargetException;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.lang.reflect.Modifier;

import java.util.HashMap;
import java.util.Map;
import java.util.ArrayList;

import javax.microedition.lcdui.*;
import javax.microedition.midlet.*;
import javax.microedition.io.*;

import java.nio.file.Path;
import java.nio.file.Paths;
import java.nio.file.Files;
import java.nio.file.FileSystem;
import java.nio.file.FileSystems;
import java.nio.file.StandardOpenOption;
import java.nio.file.DirectoryStream;
import java.nio.file.StandardCopyOption;
import java.net.URI;

//import org.recompile.mobile.Pinyin;

public class MIDletLoader extends URLClassLoader {
	public String name;
	public String icon;
	private String className;

	// private String url;

	public String suitename;

	private Class<?> mainClass;
	public MIDlet mainInst;
	private Method destroy;

	private HashMap<String, String> properties = new HashMap<String, String>(32);

	FileSystem zipfs;

	private HashMap<String, byte[]> fallbackResources = new HashMap<String, byte[]>();

	public MIDletLoader(URL urls[]) {
		this(urls, urls != null && urls.length > 0 ? urls[0].toString() : "", "app");
	}

	public MIDletLoader(URL urls[], String jarname) {
		this(urls, urls != null && urls.length > 0 ? urls[0].toString() : "", jarname);
	}

	public MIDletLoader(URL urls[], String u, String jarname) {
		super(urls);

		suitename = jarname;
		for (int i = 0; i < urls.length; i++) {
			System.out.println("URL " + i + ": " + urls[i].toString());
		}
		
		String[] encodings = new String[] { "IBM437", "UTF-8", "ISO-8859-1", "GBK", "windows-1252" };
		try {
			URI uri = URI.create("jar:" + urls[0].toURI().toString());
			for (String enc : encodings) {
				try {
					HashMap<String, Object> env = new HashMap<String, Object>();
					env.put("create", "false");
					env.put("encoding", enc);
					try {
						zipfs = FileSystems.newFileSystem(uri, env);
					} catch (java.nio.file.FileSystemAlreadyExistsException e) {
						zipfs = FileSystems.getFileSystem(uri);
					}
					if (zipfs != null) {
						break;
					}
				} catch (Throwable t) {
					// try next encoding
				}
			}
		} catch (Throwable e) {
			System.out.println("创建zip文件系统出错: " + e.getMessage());
		}

		if (zipfs == null) {
			System.out.println("[MIDletLoader] Activating fallback ZipFile / ZipInputStream reader...");
			try {
				if (urls.length > 0 && urls[0].getProtocol().equals("file")) {
					File jarFile = new File(urls[0].toURI());
					try (java.util.zip.ZipFile zf = new java.util.zip.ZipFile(jarFile, java.nio.charset.StandardCharsets.ISO_8859_1)) {
						java.util.Enumeration<? extends java.util.zip.ZipEntry> entries = zf.entries();
						while (entries.hasMoreElements()) {
							java.util.zip.ZipEntry entry = entries.nextElement();
							if (!entry.isDirectory()) {
								String entryName = entry.getName();
								if (!entryName.startsWith("/")) {
									entryName = "/" + entryName;
								}
								try (InputStream is = zf.getInputStream(entry)) {
									ByteArrayOutputStream baos = new ByteArrayOutputStream();
									byte[] buf = new byte[4096];
									int read;
									while ((read = is.read(buf)) != -1) {
										baos.write(buf, 0, read);
									}
									fallbackResources.put(entryName, baos.toByteArray());
								}
							}
						}
					}
				}
			} catch (Throwable t) {
				System.err.println("[MIDletLoader] Fallback ZipFile failed, trying ZipInputStream: " + t.getMessage());
				try {
					InputStream rawIs = urls[0].openStream();
					java.util.zip.ZipInputStream zis = new java.util.zip.ZipInputStream(rawIs, java.nio.charset.StandardCharsets.ISO_8859_1);
					java.util.zip.ZipEntry entry;
					while ((entry = zis.getNextEntry()) != null) {
						if (!entry.isDirectory()) {
							String entryName = entry.getName();
							if (!entryName.startsWith("/")) {
								entryName = "/" + entryName;
							}
							ByteArrayOutputStream baos = new ByteArrayOutputStream();
							byte[] buf = new byte[4096];
							int read;
							while ((read = zis.read(buf)) != -1) {
								baos.write(buf, 0, read);
							}
							fallbackResources.put(entryName, baos.toByteArray());
						}
					}
					zis.close();
				} catch (Throwable t2) {
					System.err.println("[MIDletLoader] ZipInputStream also failed: " + t2.getMessage());
				}
			}

			if (fallbackResources.isEmpty()) {
				System.out.println("[MIDletLoader] Trying ZipCrypto Native PKWARE Decryptor...");
				try {
					Map<String, byte[]> decrypted = ZipCrypto.extractAll(urls[0].openStream(), "");
					if (decrypted != null && !decrypted.isEmpty()) {
						fallbackResources.putAll(decrypted);
						System.out.println("[MIDletLoader] Successfully decrypted " + decrypted.size() + " entries with ZipCrypto!");
					}
				} catch (Throwable t3) {
					System.err.println("[MIDletLoader] ZipCrypto extraction failed: " + t3.getMessage());
				}
			}
		}

		String userLocale = System.getProperty("microedition.locale");
		if (userLocale == null || userLocale.isEmpty()) {
			userLocale = "vi-VN";
		}

		try {
			System.setProperty("microedition.platform", "Nokia7650");// 这个很重要
			System.setProperty("microedition.profiles", "MIDP-2.0");
			System.setProperty("microedition.configuration", "CLDC-1.0");
			System.setProperty("microedition.locale", userLocale);
			System.setProperty("microedition.encoding", "UTF-8");
			System.setProperty("com.nokia.mid.imei", "353456789012345");
			System.setProperty("com.nokia.mid.imsi", "460001234567890");
			System.setProperty("com.nokia.mid.networkavailability", "available");
			System.setProperty("com.nokia.mid.networksignal", "5");
			System.setProperty("com.sonyericsson.imei", "353456789012345");
			System.setProperty("wireless.messaging.sms.smsc", "+84900000000");
			System.setProperty("microedition.commports", "COM0");
			// System.setProperty("os.name", "Nokia7650");
			System.setProperty("supports.mixing", "false");
		} catch (Exception e) {
			System.out.println("Can't add CLDC System Properties");
		}

		try {
			loadManifest();

			properties.put("microedition.platform", "Nokia7650");
			properties.put("microedition.profiles", "MIDP-2.0");
			properties.put("microedition.configuration", "CLDC-1.0");
			properties.put("microedition.locale", userLocale);
			properties.put("microedition.encoding", "UTF-8");
			properties.put("com.nokia.mid.imei", "353456789012345");
			properties.put("com.nokia.mid.imsi", "460001234567890");
			properties.put("com.nokia.mid.networkavailability", "available");
			properties.put("com.nokia.mid.networksignal", "5");
			properties.put("com.sonyericsson.imei", "353456789012345");
			properties.put("wireless.messaging.sms.smsc", "+84900000000");
			properties.put("microedition.commports", "COM0");
			// properties.put("os.name", "Nokia7650");
			properties.put("supports.mixing", "false");
			loadJadAndAutoPopulate(urls);
		} catch (Exception e) {
			System.out.println("Can't Read Manifest! f3");
			e.printStackTrace();
			return;
		}

	}

	private void loadJadAndAutoPopulate(URL[] urls) {
		if (urls == null || urls.length == 0) {
			return;
		}

		// 1. Try to load adjacent JAD file
		try {
			String jarUrlStr = urls[0].toString();
			if (jarUrlStr.endsWith(".jar")) {
				String jadUrlStr = jarUrlStr.substring(0, jarUrlStr.length() - 4) + ".jad";
				URL jadUrl = new URL(jadUrlStr);
				InputStream is = jadUrl.openStream();
				if (is != null) {
					System.out.println("Found and loading JAD file: " + jadUrlStr);
					BufferedReader br = new BufferedReader(new InputStreamReader(is, "UTF-8"));
					String line;
					ArrayList<String> lines = new ArrayList<String>();
					while ((line = br.readLine()) != null) {
						if (line.startsWith(" ")) {
							if (!lines.isEmpty()) {
								line = lines.get(lines.size() - 1) + line.trim();
								lines.remove(lines.size() - 1);
							}
						}
						lines.add(line);
					}
					br.close();
					is.close();

					for (String l : lines) {
						int split = l.indexOf(":");
						if (split > 0) {
							String key = l.substring(0, split).trim();
							String value = l.substring(split + 1).trim();
							properties.put(key, value);
							System.out.println("[MIDletLoader] JAD Property: " + key + " = " + value);
						}
					}
				}
			}
		} catch (Exception e) {
			// JAD doesn't exist or failed to load, ignore
		}

		// 2. Auto-populate MIDlet-Jar-Size if not present
		if (!properties.containsKey("MIDlet-Jar-Size")) {
			try {
				if (urls[0].getProtocol().equals("file")) {
					Path jarPath = Paths.get(urls[0].toURI());
					long size = Files.size(jarPath);
					properties.put("MIDlet-Jar-Size", String.valueOf(size));
					System.out.println("[MIDletLoader] Auto-populated MIDlet-Jar-Size: " + size);
				}
			} catch (Exception ex) {
				// Ignore
			}
		}

		// 3. Auto-populate MIDlet-Jar-URL if not present
		if (!properties.containsKey("MIDlet-Jar-URL")) {
			try {
				String path = urls[0].getPath();
				String filename = path.substring(path.lastIndexOf('/') + 1);
				properties.put("MIDlet-Jar-URL", filename);
				System.out.println("[MIDletLoader] Auto-populated MIDlet-Jar-URL: " + filename);
			} catch (Exception ex) {
				// Ignore
			}
		}
	}

	/*
	 * public static void copyDirectory(Path sourceDir, Path targetDir) throws
	 * IOException {
	 * if (!Files.exists(targetDir)) {
	 * Files.createDirectories(targetDir);
	 * }
	 * 
	 * try (DirectoryStream<Path> stream = Files.newDirectoryStream(sourceDir)) {
	 * //System.out.println("jar targetDir:"+targetDir.toString());
	 * for (Path file : stream) {
	 * 
	 * 
	 * Path target = Paths.get(targetDir.toString()+"/"+file.getFileName());
	 * 
	 * if (Files.isDirectory(file)) {
	 * copyDirectory(file, target);
	 * } else {
	 * if(!Files.exists(target)){
	 * Files.copy(file, target, StandardCopyOption.REPLACE_EXISTING);
	 * }
	 * }
	 * }
	 * }
	 * }
	 * 
	 * public static String encodeHexString(byte[] data) {
	 * StringBuilder sb = new StringBuilder();
	 * for (byte b : data) {
	 * sb.append(String.format("%02x", b));
	 * }
	 * return sb.toString();
	 * }
	 */

	public void start() throws MIDletStateChangeException {
		org.recompile.mobile.Mobile.threadPlatform.set(org.recompile.mobile.Mobile.getPlatform());
		Method start;

		if (className == null) {
			String err = "Problem Constructing " + name + " class: null (Reason: MIDlet-1 not found or manifest could not be read)";
			System.out.println(err);
			CrashLogger.log("MIDletLoader start", err);
			throw new RuntimeException(err);
		}

		try {
			mainClass = loadClass(className);

			Constructor constructor;
			constructor = mainClass.getConstructor();
			constructor.setAccessible(true);

			System.out.println("[MIDletLoader] properties being initialized in MIDlet: " + properties);
			MIDlet.initAppProperties(properties);
			mainInst = (MIDlet) constructor.newInstance();
		} catch (Throwable e) {
			System.out.println("Problem Constructing " + name + " class: " + className);
			System.out.println("Reason: " + e.getMessage());
			e.printStackTrace();
			CrashLogger.log("MIDletLoader constructor", "Problem Constructing " + name + " class: " + className, e);
			throw new RuntimeException("Problem Constructing " + name + " class: " + className, e);
		}

		try {
			start = mainClass.getDeclaredMethod("startApp");
			start.setAccessible(true);

			destroy = mainClass.getDeclaredMethod("destroyApp", boolean.class);
			destroy.setAccessible(true);

		} catch (Exception e) {
			try {
				mainClass = loadClass(mainClass.getSuperclass().getName(), true);
				start = mainClass.getDeclaredMethod("startApp");
				start.setAccessible(true);

				destroy = mainClass.getDeclaredMethod("destroyApp", boolean.class);
				destroy.setAccessible(true);

			} catch (Exception f) {
				System.out.println("Can't Find startApp Method");
				f.printStackTrace();
				CrashLogger.log("MIDletLoader startApp Method", "Can't Find startApp Method for " + name, f);
				throw new RuntimeException("Can't Find startApp Method", f);
			}
		}

		try {
			System.out.println("MIDlet start");
			start.invoke(mainInst);
		} catch (Exception e) {
			e.printStackTrace();
			CrashLogger.log("MIDletLoader startApp", "Error invoking startApp on " + name, e);
			throw new RuntimeException("Error starting MIDlet", e);
		}
	}

	public void destroy() {
		try {
			if (destroy != null && mainInst != null) {
				destroy.invoke(mainInst, true);
			}
		} catch (Exception e) {
			e.printStackTrace();
		}
	}

	public void pause() {
		if (mainInst == null || mainClass == null) {
			return;
		}
		try {
			Method pause = mainClass.getDeclaredMethod("pauseApp");
			pause.setAccessible(true);
			pause.invoke(mainInst);
			System.out.println("MIDlet paused");
		} catch (Exception e) {
			try {
				Class<?> superClass = mainClass.getSuperclass();
				if (superClass != null) {
					Method pause = superClass.getDeclaredMethod("pauseApp");
					pause.setAccessible(true);
					pause.invoke(mainInst);
					System.out.println("MIDlet paused via superclass");
				}
			} catch (Exception ex) {
				System.out.println("Can't find/invoke pauseApp Method");
				ex.printStackTrace();
			}
		}
	}

	public void resume() {
		if (mainInst == null || mainClass == null) {
			return;
		}
		try {
			Method start = mainClass.getDeclaredMethod("startApp");
			start.setAccessible(true);
			start.invoke(mainInst);
			System.out.println("MIDlet resumed");
		} catch (Exception e) {
			try {
				Class<?> superClass = mainClass.getSuperclass();
				if (superClass != null) {
					Method start = superClass.getDeclaredMethod("startApp");
					start.setAccessible(true);
					start.invoke(mainInst);
					System.out.println("MIDlet resumed via superclass");
				}
			} catch (Exception ex) {
				System.out.println("Can't find/invoke startApp Method (resume)");
				ex.printStackTrace();
			}
		}
	}

	private void loadManifest() {
		String[] manifestPaths = {
			"META-INF/MANIFEST.MF",
			"Meta-inf/Manifest.mf",
			"meta-inf/manifest.mf",
			"META-INF/Manifest.mf",
			"Meta-inf/MANIFEST.MF",
			"meta-inf/MANIFEST.MF",
			"META-INF/manifest.mf",
			"META-INF/manifest.fm",
			"meta-inf/manifest.fm",
			"Meta-inf/Manifest.fm"
		};

		InputStream is = null;
		for (String path : manifestPaths) {
			is = getResourceAsStream(path);
			if (is != null) {
				break;
			}
		}

		if (is == null && zipfs != null) {
			try {
				for (Path root : zipfs.getRootDirectories()) {
					try (DirectoryStream<Path> stream = Files.newDirectoryStream(root)) {
						for (Path dir : stream) {
							if (dir.getFileName() != null && dir.getFileName().toString().equalsIgnoreCase("meta-inf")) {
								try (DirectoryStream<Path> metaStream = Files.newDirectoryStream(dir)) {
									for (Path file : metaStream) {
										if (file.getFileName() != null && file.getFileName().toString().toLowerCase().contains("manifest")) {
											is = Files.newInputStream(file, StandardOpenOption.READ);
											break;
										}
									}
								}
							}
							if (is != null) break;
						}
					}
					if (is != null) break;
				}
			} catch (Throwable t) {
				// ignore
			}
		}

		if (is == null && fallbackResources != null) {
			for (String resName : fallbackResources.keySet()) {
				String lower = resName.toLowerCase();
				if (lower.contains("meta-inf") && lower.contains("manifest")) {
					is = new ByteArrayInputStream(fallbackResources.get(resName));
					break;
				}
			}
		}

		if (is == null) {
			System.out.println("Can't Read Jar Manifest!");
			return;
		}

		String line;
		String[] parts;
		int split;
		String key;
		String value;
		try {
			BufferedReader br = new BufferedReader(new InputStreamReader(is, "UTF-8"));

			ArrayList<String> lines = new ArrayList<String>();
			while ((line = br.readLine()) != null) {
				if (line.startsWith(" ")) {
					if (!lines.isEmpty()) {
						line = lines.get(lines.size() - 1) + line.trim();
						lines.remove(lines.size() - 1);
					}
				}
				lines.add(line);
			}
			br.close();
			is.close();

			for (int i = 0; i < lines.size(); i++) {
				line = lines.get(i).trim();
				if (line.toLowerCase().startsWith("midlet-1:")) {
					System.out.println("[MIDletLoader] Found MIDlet-1 line: " + line);
					String midletVal = line.substring(line.indexOf(":") + 1).trim();
					parts = midletVal.split(",");
					if (parts.length >= 3) {
						name = parts[0].trim();
						icon = parts[1].trim();
						className = parts[parts.length - 1].trim();
					} else if (parts.length == 1) {
						className = parts[0].trim();
						name = className;
					}
				}

				split = line.indexOf(":");
				if (split > 0) {
					key = line.substring(0, split).trim();
					value = line.substring(split + 1).trim();
					properties.put(key, value);
				}
			}

			if (className == null) {
				String[] candidateClassNames = { "start", "Main", "App", "Game", "MIDlet", "MainMIDlet", "a", "b", "c" };
				for (String cand : candidateClassNames) {
					if (getResourceAsStream(cand + ".class") != null || getResourceAsStream("/" + cand + ".class") != null) {
						className = cand;
						if (name == null || name.isEmpty()) {
							name = suitename;
						}
						System.out.println("[MIDletLoader] Auto-detected candidate class: " + cand);
						break;
					}
				}
			}
			// for RecordStore, remove illegal chars from name
			suitename = suitename.replace(":", "");
		} catch (Exception e) {
			System.out.println("Can't Read Jar Manifest!");
			e.printStackTrace();
		}
	}

	public String getProperty(String key) {
		return properties.get(key);
	}

	public Path findJarResource(String resource) {
		if (zipfs == null) {
			return null;
		}
		if (!resource.startsWith("/")) {
			resource = "/" + resource;
		}

		try {
			Path pathInZipfile = zipfs.getPath(resource);
			if (Files.exists(pathInZipfile)) {
				return pathInZipfile;
			}
			int lastSlash = resource.lastIndexOf('/');
			if (lastSlash > 0) {
				String baseRes = resource.substring(lastSlash);
				Path baseP = zipfs.getPath(baseRes);
				if (Files.exists(baseP)) {
					return baseP;
				}
			}
			return null;
		} catch (Exception e) {
			return null;
		}
	}

	public InputStream getResourceAsStream(String resource) {
		if (resource == null) return null;
		String resPath = resource.startsWith("/") ? resource : ("/" + resource);

		if (fallbackResources != null) {
			if (fallbackResources.containsKey(resPath)) {
				return new ByteArrayInputStream(fallbackResources.get(resPath));
			}
			int lastSlash = resPath.lastIndexOf('/');
			if (lastSlash > 0) {
				String baseRes = resPath.substring(lastSlash);
				if (fallbackResources.containsKey(baseRes)) {
					return new ByteArrayInputStream(fallbackResources.get(baseRes));
				}
			}
		}

		try {
			Path url = findJarResource(resource);
			if (url == null) {
				return super.getResourceAsStream(resource);
			}
			// Read all bytes, return ByteArrayInputStream //
			InputStream stream = Files.newInputStream(url, StandardOpenOption.READ);

			ByteArrayOutputStream buffer = new ByteArrayOutputStream();
			int count = 0;
			byte[] data = new byte[4096];
			while (count != -1) {
				count = stream.read(data);
				if (count != -1) {
					buffer.write(data, 0, count);
				}
			}
			stream.close();
			return new ByteArrayInputStream(buffer.toByteArray());
		} catch (Exception e) {
			return super.getResourceAsStream(resource);
		}
	}

	@Override
	public Class<?> findClass(String name) throws ClassNotFoundException {
		try {
			return super.findClass(name);
		} catch (ClassNotFoundException e) {
			String classRes = "/" + name.replace('.', '/') + ".class";
			if (fallbackResources != null && fallbackResources.containsKey(classRes)) {
				byte[] rawClass = fallbackResources.get(classRes);
				return defineClass(name, rawClass, 0, rawClass.length);
			}
			throw e;
		}
	}

	// (java17可用)
	/*
	 * public URL getResource(String resource)
	 * {
	 * //System.out.println("Loading getResource:" + resource);
	 * if(resource.startsWith("/"))
	 * {
	 * resource = resource.substring(1);
	 * }
	 * try
	 * {
	 * URL url = findResource(resource);
	 * //System.out.println("Loading getResource URL: " + url);
	 * return url;
	 * }
	 * catch (Exception e)
	 * {
	 * System.out.println(resource + " Not Found");
	 * return super.getResource(resource);
	 * }
	 * }
	 */

	/*
	 ******** loadClass Modifies Methods with ObjectWeb ASM ********
	 * Replaces java.lang.Class.getResourceAsStream calls with calls
	 * to Mobile.getResourceAsStream which calls
	 * MIDletLoader.getResourceAsStream(class, string)
	 */

	public InputStream getMIDletResourceAsStream(String resource) {
		return getResourceAsStream(resource);
	}

	public byte[] getMIDletResourceAsByteArray(String resource) {
		if (resource == null) return new byte[0];
		String norm = resource.startsWith("/") ? resource : ("/" + resource);
		if (fallbackResources != null && fallbackResources.containsKey(norm)) {
			return fallbackResources.get(norm);
		}

		try {
			InputStream stream = getResourceAsStream(resource);
			if (stream == null) {
				return new byte[0];
			}

			ByteArrayOutputStream buffer = new ByteArrayOutputStream();
			int count = 0;
			byte[] data = new byte[4096];
			while ((count = stream.read(data)) != -1) {
				buffer.write(data, 0, count);
			}
			stream.close();
			return buffer.toByteArray();
		} catch (Exception e) {
			System.out.println(resource + " Not Found");
			return new byte[0];
		}
	}

	public Class loadClass(String name) throws ClassNotFoundException {

		byte[] stream;
		String resource;
		byte[] code;

		if (name.startsWith("java.applet.Applet")) {
			return null;
		}

		// System.out.println("Load Class "+name);

		if (name.startsWith("java.") || name.startsWith("javax.") || name.startsWith("com.nokia.mid.m3d") ||
				name.startsWith("com.nokia.mid.sound") || name.startsWith("com.nokia.mid.ui") ||
				name.startsWith("com.mascotcapsule") || name.startsWith("com.samsung") || name.startsWith("sun.") ||
				name.startsWith("com.siemens") || name.startsWith("org.recompile") || name.startsWith("jdk.")) {
			return loadClass(name, false);
		}

		try {
			// System.out.println("Instrumenting Class "+name);
			resource = name.replace(".", "/") + ".class";
			// System.out.println("Instrumenting Class: "+resource);
			stream = getMIDletResourceAsByteArray(resource);
			if (stream == null || stream.length == 0) {
				return super.loadClass(name);
			}
			code = MyProducer.instrument(stream);
			return defineClass(name, code, 0, code.length);
		} catch (ClassNotFoundException e) {
			throw e;
		} catch (Exception e) {
			System.out.println("Error Adapting Class " + name);
			e.printStackTrace();
			return null;
		}

	}

	/*
	 * public Class findClass(String name) throws ClassNotFoundException {
	 * 
	 * if(
	 * name.startsWith("java.") || name.startsWith("javax.") ||
	 * name.startsWith("com.nokia") ||
	 * name.startsWith("com.mascotcapsule") || name.startsWith("com.samsung") ||
	 * name.startsWith("sun.") ||
	 * name.startsWith("com.siemens") || name.startsWith("org.recompile")
	 * )
	 * {
	 * return super.findClass(name);
	 * }
	 * 
	 * InputStream stream;
	 * String resource;
	 * byte[] code;
	 * try{
	 * resource = name.replace(".", "/") + ".class";
	 * //System.out.println("Load  resource find class："+resource);
	 * stream = getResourceAsStream(resource);
	 * code = instrument(stream);
	 * return super.defineClass(name, code, 0, code.length);
	 * }
	 * catch (Exception e)
	 * {
	 * System.out.println("自定义加载类出错 "+name);
	 * return null;
	 * }
	 * 
	 * }
	 */

	/*
	 * **************************************************************
	 * Special Siemens Stuff
	 * **************************************************************
	 */

	public InputStream getMIDletResourceAsSiemensStream(String resource) {
		Path url = findJarResource(resource);
		if (url == null) {
			return null;
		}

		try {
			InputStream stream = Files.newInputStream(url, StandardOpenOption.READ);

			ByteArrayOutputStream buffer = new ByteArrayOutputStream();
			int count = 0;
			byte[] data = new byte[4096];
			while (count != -1) {
				count = stream.read(data);
				if (count != -1) {
					buffer.write(data, 0, count);
				}
			}
			return new SiemensInputStream(buffer.toByteArray());
		} catch (Exception e) {
			return super.getResourceAsStream(resource);
		}
	}

	public void closeFileSystem() {
		try {
			if (zipfs != null) {
				zipfs.close();
				zipfs = null;
			}
		} catch (Exception e) {
			System.out.println("Error closing zip file system: " + e.getMessage());
		}
	}

	@Override
	public void close() throws IOException {
		closeFileSystem();
		super.close();
	}

	private class SiemensInputStream extends InputStream {
		private ByteArrayInputStream iostream;

		public SiemensInputStream(byte[] data) {
			iostream = new ByteArrayInputStream(data);
		}

		public int read() {
			int t = iostream.read();
			if (t == -1) {
				return 0;
			}
			return t;
		}

		public int read(byte[] b, int off, int len) {
			int t = iostream.read(b, off, len);
			if (t == -1) {
				return 0;
			}
			return t;
		}
	}

}
