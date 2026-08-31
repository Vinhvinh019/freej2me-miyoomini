package org.recompile.freej2me;

public class CrashLogger {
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
		SessionLogger.log("CRASH_ERROR", source != null ? source : "Java", message, t);
	}
}
