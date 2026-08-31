package org.recompile.freej2me;

import java.io.File;
import java.io.FileWriter;
import java.io.PrintWriter;
import java.io.StringWriter;
import java.text.SimpleDateFormat;
import java.util.Date;
import org.recompile.mobile.Mobile;

public class SessionLogger {
	private static final SimpleDateFormat DATE_FORMAT = new SimpleDateFormat("yyyy-MM-dd HH:mm:ss.SSS");
	private static File sessionLogFile = null;
	private static boolean initialized = false;

	public static synchronized void init() {
		if (initialized) return;
		initialized = true;

		String logPath = System.getenv("FREEJ2ME_SESSION_LOG");
		if (logPath != null && !logPath.trim().isEmpty()) {
			sessionLogFile = new File(logPath.trim());
		} else {
			File logDir = new File("logs");
			if (!logDir.exists()) {
				logDir.mkdirs();
			}
			SimpleDateFormat fileDateFormat = new SimpleDateFormat("yyyyMMdd_HHmmss");
			String timestamp = fileDateFormat.format(new Date());
			sessionLogFile = new File(logDir, "session_" + timestamp + ".log");
		}
	}

	public static synchronized void log(String tag, String actor, String message) {
		log(tag, actor, message, null);
	}

	public static synchronized void log(String tag, String actor, String message, Throwable t) {
		if (t instanceof ThreadDeath) {
			return;
		}
		if (!initialized) {
			init();
		}

		String timestamp = DATE_FORMAT.format(new Date());
		StringBuilder sb = new StringBuilder();
		sb.append("[").append(timestamp).append("] ");
		sb.append("[").append(tag != null ? tag : "EVENT").append("] ");
		sb.append("[").append(actor != null ? actor : "System").append("] ");
		sb.append(message != null ? message : "");

		// Append active game and session info if available
		try {
			if (Mobile.sessions != null && Mobile.activeSessionIndex >= 0 && Mobile.activeSessionIndex < Mobile.sessions.size()) {
				sb.append(" (Active: ").append(Mobile.sessions.get(Mobile.activeSessionIndex).appName)
				  .append(" [").append(Mobile.activeSessionIndex + 1).append("/").append(Mobile.sessions.size()).append("])");
			}
		} catch (Throwable ignored) {
		}

		sb.append("\n");

		if (t != null) {
			sb.append("    Exception: ").append(t.getClass().getName()).append(": ").append(t.getMessage()).append("\n");
			sb.append("    Stack Trace:\n");
			StringWriter sw = new StringWriter();
			PrintWriter pw = new PrintWriter(sw);
			t.printStackTrace(pw);
			String[] lines = sw.toString().split("\n");
			for (String line : lines) {
				sb.append("        ").append(line).append("\n");
			}
		}

		String logLine = sb.toString();

		// Print to stderr (connected to parent pipe/console)
		System.err.print(logLine);
		System.err.flush();

		// Append to session log file
		if (sessionLogFile != null) {
			try (FileWriter fw = new FileWriter(sessionLogFile, true)) {
				fw.write(logLine);
				fw.flush();
			} catch (Throwable e) {
				System.err.println("[SessionLogger] Failed to write log: " + e.getMessage());
			}
		}
	}
}
