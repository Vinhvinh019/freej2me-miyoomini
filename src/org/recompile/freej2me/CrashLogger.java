package org.recompile.freej2me;

import java.io.File;
import java.io.FileWriter;
import java.io.PrintWriter;
import java.io.StringWriter;
import java.text.SimpleDateFormat;
import java.util.Date;
import org.recompile.mobile.Mobile;

public class CrashLogger {
	private static final String LOG_FILENAME = "crash.log";
	private static final SimpleDateFormat DATE_FORMAT = new SimpleDateFormat("yyyy-MM-dd HH:mm:ss");

	public static synchronized void log(String source, Throwable t) {
		log(source, t != null ? t.getMessage() : "Unknown error", t);
	}

	public static synchronized void log(String source, String message) {
		log(source, message, null);
	}

	public static synchronized void log(String source, String message, Throwable t) {
		if (t instanceof ThreadDeath) {
			return;
		}
		try {
			String timestamp = DATE_FORMAT.format(new Date());
			StringBuilder sb = new StringBuilder();
			sb.append("================================================================================\n");
			sb.append("[CRASH / FATAL ERROR] ").append(timestamp).append("\n");
			sb.append("Component: JAVA / GAME JAR\n");
			sb.append("Source: ").append(source != null ? source : "N/A").append("\n");

			// Thông tin game hiện tại nếu có
			try {
				if (Mobile.sessions != null && Mobile.activeSessionIndex >= 0 && Mobile.activeSessionIndex < Mobile.sessions.size()) {
					sb.append("Active Game: ").append(Mobile.sessions.get(Mobile.activeSessionIndex).appName).append("\n");
					sb.append("Session: ").append(Mobile.activeSessionIndex + 1).append(" / ").append(Mobile.sessions.size()).append("\n");
				} else if (Mobile.getPlatform() != null && Mobile.getPlatform().originalJarUrl != null) {
					sb.append("JAR Path: ").append(Mobile.getPlatform().originalJarUrl).append("\n");
				}
			} catch (Throwable ignored) {
			}

			if (message != null && !message.isEmpty()) {
				sb.append("Message: ").append(message).append("\n");
			}

			if (t != null) {
				sb.append("Exception: ").append(t.getClass().getName()).append(": ").append(t.getMessage()).append("\n");
				sb.append("Stack Trace:\n");
				StringWriter sw = new StringWriter();
				PrintWriter pw = new PrintWriter(sw);
				t.printStackTrace(pw);
				sb.append(sw.toString());
			}

			// Thông tin bộ nhớ và runtime
			try {
				Runtime rt = Runtime.getRuntime();
				long freeMB = rt.freeMemory() / (1024 * 1024);
				long totalMB = rt.totalMemory() / (1024 * 1024);
				long maxMB = rt.maxMemory() / (1024 * 1024);
				sb.append("Memory: Free ").append(freeMB).append("MB / Total ").append(totalMB).append("MB / Max ").append(maxMB).append("MB\n");
				sb.append("Java Version: ").append(System.getProperty("java.version", "Unknown")).append(" (").append(System.getProperty("java.vendor", "Unknown")).append(")\n");
				sb.append("OS: ").append(System.getProperty("os.name", "Unknown")).append(" ").append(System.getProperty("os.arch", "")).append("\n");
			} catch (Throwable ignored) {
			}

			sb.append("================================================================================\n\n");

			String logContent = sb.toString();
			
			// In ra console stderr
			System.err.print(logContent);
			System.err.flush();

			// Ghi file crash.log
			File logFile = new File(LOG_FILENAME);
			try (FileWriter fw = new FileWriter(logFile, true)) {
				fw.write(logContent);
				fw.flush();
			}
		} catch (Throwable e) {
			System.err.println("Fatal: CrashLogger failed to write crash log: " + e.getMessage());
			e.printStackTrace();
		}
	}
}
