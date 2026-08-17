package javax.microedition.shell;

public class MidletRuntime {
	private static final String TAG = MidletRuntime.class.getName();

	private static final MidletRuntime MIDLET_RUNTIME = new MidletRuntime();

	private Runtime mRuntime;

	private MidletRuntime() {
		mRuntime = Runtime.getRuntime();
	}

	public static MidletRuntime getRuntime() {
		return MIDLET_RUNTIME;
	}

	public void exit(int status) {
		throw new SecurityException("MIDP lifecycle does not support system exit.");
	}

	public long totalMemory() {
		return 20971520;
	}

	public long freeMemory() {
		return 20971520;
	}

	public long maxMemory() {

		return 20971520;

	}

	public void gc() {
		org.recompile.mobile.Mobile.gc();
	}

}