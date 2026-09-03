package org.recompile.freej2me;

import org.recompile.mobile.Mobile;
import java.io.FileWriter;

/**
 * VirtualKeyboard - Java side state manager.
 * 
 * The actual keyboard rendering and input handling is done in C++ (SDL2).
 * This class only manages the active state and writes a signal file
 * (/tmp/freej2me_kb) that the C++ side polls each frame.
 *
 * Character injection back from C++ happens via [kb] messages on stdout
 * which Anbu.java parses and routes to insertChar() / deleteChar() / handleOK().
 */
public class VirtualKeyboard {
	private boolean active = false;

	/** Path of the state signal file read by C++ each frame */
	private static final String STATE_FILE = "/tmp/freej2me_kb";

	public VirtualKeyboard() {
		this.active = false;
		writeStateFile(0);
	}

	public boolean isActive() {
		return active;
	}

	public void setActive(boolean active) {
		setActive(active, null);
	}

	public void setActive(boolean active, javax.microedition.lcdui.Displayable target) {
		this.active = active;
		if (!active) {
			writeStateFile(0);
			return;
		}
		if (target == null) {
			javax.microedition.lcdui.Display disp = Mobile.getActiveDisplay();
			target = (disp != null) ? disp.getCurrent() : null;
		}
		boolean isFormOrTextBox = (target instanceof javax.microedition.lcdui.Form || target instanceof javax.microedition.lcdui.TextBox);
		writeStateFile(isFormOrTextBox ? 2 : 1);
	}

	public void toggleActive() {
		setActive(!this.active);
		final javax.microedition.lcdui.Display disp = Mobile.getActiveDisplay();
		if (disp != null) {
			disp.callSerially(new Runnable() {
				public void run() {
					javax.microedition.lcdui.Displayable current = disp.getCurrent();
					if (current != null) {
						current.notifySetCurrent();
					}
				}
			});
		}
	}

	/** Write active state to signal file for C++ to poll */
	private void writeStateFile(int value) {
		try (FileWriter fw = new FileWriter(STATE_FILE)) {
			fw.write(String.valueOf(value));
		} catch (Exception e) {
			// Silently ignore if /tmp is unavailable (desktop testing)
		}
	}

	// -------------------------------------------------------------------------
	// Character injection (called by Anbu.java when [kb] messages arrive)
	// -------------------------------------------------------------------------

	public void insertChar(final char c) {
		final javax.microedition.lcdui.Display disp = Mobile.getActiveDisplay();
		if (disp != null) {
			disp.callSerially(new Runnable() {
				public void run() {
					javax.microedition.lcdui.Displayable current = disp.getCurrent();
					if (current == null) return;

					if (current instanceof javax.microedition.lcdui.Form) {
						javax.microedition.lcdui.Form form = (javax.microedition.lcdui.Form) current;
						javax.microedition.lcdui.TextField tf = form.getFocusedTextField();
						if (tf != null) {
							tf.append(c);
							if (form.listener != null) {
								form.listener.itemStateChanged(tf);
							}
							form.notifySetCurrent();
						}
					} else if (current instanceof javax.microedition.lcdui.TextBox) {
						((javax.microedition.lcdui.TextBox) current).append(c);
						current.notifySetCurrent();
					} else {
						current.keyPressed(c);
						current.keyReleased(c);
						current.notifySetCurrent();
					}
				}
			});
		}
	}

	public void deleteChar() {
		final javax.microedition.lcdui.Display disp = Mobile.getActiveDisplay();
		if (disp != null) {
			disp.callSerially(new Runnable() {
				public void run() {
					javax.microedition.lcdui.Displayable current = disp.getCurrent();
					if (current == null) return;

					if (current instanceof javax.microedition.lcdui.Form) {
						javax.microedition.lcdui.Form form = (javax.microedition.lcdui.Form) current;
						javax.microedition.lcdui.TextField tf = form.getFocusedTextField();
						if (tf != null) {
							tf.delete();
							if (form.listener != null) {
								form.listener.itemStateChanged(tf);
							}
							form.notifySetCurrent();
						}
					} else if (current instanceof javax.microedition.lcdui.TextBox) {
						((javax.microedition.lcdui.TextBox) current).delete();
						current.notifySetCurrent();
					} else {
						current.keyPressed(8);
						current.keyReleased(8);
						current.notifySetCurrent();
					}
				}
			});
		}
	}

	public void handleOK() {
		active = false;
		writeStateFile(0);
		final javax.microedition.lcdui.Display disp = Mobile.getActiveDisplay();
		if (disp != null) {
			disp.callSerially(new Runnable() {
				public void run() {
					javax.microedition.lcdui.Displayable current = disp.getCurrent();
					if (current instanceof javax.microedition.lcdui.TextBox) {
						((javax.microedition.lcdui.TextBox) current).keyPressed(
							org.recompile.mobile.Mobile.NOKIA_SOFT1);
					} else if (current != null) {
						current.notifySetCurrent();
					}
				}
			});
		}
	}
}

