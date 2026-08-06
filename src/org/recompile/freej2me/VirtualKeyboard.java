package org.recompile.freej2me;

import java.util.Hashtable;
import org.recompile.mobile.Mobile;

public class VirtualKeyboard {
	private boolean active = false;
	private int selectRow = 0;
	private int selectCol = 0;
	private boolean isShift = false;
	private boolean isSym = false;

	private final String[][] keysLower = {
			{ "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "<-" },
			{ "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "Shift" },
			{ "a", "s", "d", "f", "g", "h", "j", "k", "l", "-", "?" },
			{ "z", "x", "c", "v", "b", "n", "m", ",", ".", "Space", "Sym", "OK" }
	};

	private final String[][] keysUpper = {
			{ "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "<-" },
			{ "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "Shift" },
			{ "A", "S", "D", "F", "G", "H", "J", "K", "L", "_", "!" },
			{ "Z", "X", "C", "V", "B", "N", "M", ";", ":", "Space", "Sym", "OK" }
	};

	private final String[][] keysSym = {
			{ "~", "`", "@", "#", "$", "%", "^", "&", "*", "(", ")" },
			{ "{", "}", "[", "]", "<", ">", "/", "\\", "|", "+", "=" },
			{ "\"", "'", ":", ";", ",", ".", "?", "!", "-", "_", "<-" },
			{ "Space", "Sym", "OK" }
	};

	public boolean isActive() {
		return active;
	}

	public void setActive(boolean active) {
		this.active = active;
	}

	public void toggleActive() {
		this.active = !this.active;
	}

	private String[][] getCurrentKeys() {
		if (isSym)
			return keysSym;
		return isShift ? keysUpper : keysLower;
	}

	public void draw(java.awt.Graphics2D gg, int w, int h) {
		int kbHeight = h / 2;
		int kbY = h - kbHeight;

		// Draw keyboard background
		gg.setColor(new java.awt.Color(20, 20, 20, 230));
		gg.fillRect(0, kbY, w, kbHeight);

		// Draw top border separating keyboard from game screen
		gg.setColor(new java.awt.Color(100, 100, 100, 150));
		gg.drawLine(0, kbY, w, kbY);

		String[][] keys = getCurrentKeys();
		int rowCount = keys.length;
		int rowHeight = kbHeight / rowCount;

		java.awt.Font originalFont = Anbu.getFont().deriveFont(java.awt.Font.BOLD);
		gg.setFont(originalFont);
		java.awt.FontMetrics fm = gg.getFontMetrics(originalFont);

		for (int row = 0; row < rowCount; row++) {
			int colCount = keys[row].length;
			int keyWidth = w / colCount;
			int y = kbY + row * rowHeight;

			for (int col = 0; col < colCount; col++) {
				String keyText = keys[row][col];
				int x = col * keyWidth;
				int kw = keyWidth;

				if (col == colCount - 1) {
					kw = w - x;
				}

				boolean isSelected = (row == selectRow && col == selectCol);

				if (isSelected) {
					gg.setColor(new java.awt.Color(0, 120, 255, 230));
				} else {
					if (keyText.equals("Shift") || keyText.equals("Sym") || keyText.equals("Space")
							|| keyText.equals("OK") || keyText.equals("<-")) {
						gg.setColor(new java.awt.Color(65, 65, 65, 220));
					} else {
						gg.setColor(new java.awt.Color(45, 45, 45, 220));
					}
				}

				gg.fillRoundRect(x + 2, y + 2, kw - 4, rowHeight - 4, 6, 6);

				if (isSelected) {
					gg.setColor(new java.awt.Color(200, 220, 255, 255));
				} else {
					gg.setColor(new java.awt.Color(80, 80, 80, 150));
				}
				gg.drawRoundRect(x + 2, y + 2, kw - 4, rowHeight - 4, 6, 6);

				if (isSelected) {
					gg.setColor(java.awt.Color.WHITE);
				} else {
					gg.setColor(new java.awt.Color(230, 230, 230));
				}

				int textWidth = fm.stringWidth(keyText);
				int textX = x + (kw - textWidth) / 2;
				int textY = y + (rowHeight - fm.getHeight()) / 2 + fm.getAscent();
				gg.drawString(keyText, textX, textY);
			}
		}

		gg.setFont(originalFont);
	}

	public void handleInput(int code, Hashtable<String, Integer> keyMap) {
		int upKey = keyMap.getOrDefault("Up", 0x40000052);
		int downKey = keyMap.getOrDefault("Down", 0x40000051);
		int leftKey = keyMap.getOrDefault("Left", 0x40000050);
		int rightKey = keyMap.getOrDefault("Right", 0x4000004F);
		int okKey = keyMap.getOrDefault("OK", 13);
		int backKey = 48; // SDLK_0

		if (code == upKey) {
			selectRow = (selectRow - 1 + 4) % 4;
			int maxCol = getCurrentKeys()[selectRow].length;
			if (selectCol >= maxCol)
				selectCol = maxCol - 1;
		} else if (code == downKey) {
			selectRow = (selectRow + 1) % 4;
			int maxCol = getCurrentKeys()[selectRow].length;
			if (selectCol >= maxCol)
				selectCol = maxCol - 1;
		} else if (code == leftKey) {
			int maxCol = getCurrentKeys()[selectRow].length;
			selectCol = (selectCol - 1 + maxCol) % maxCol;
		} else if (code == rightKey) {
			int maxCol = getCurrentKeys()[selectRow].length;
			selectCol = (selectCol + 1) % maxCol;
		} else if (code == okKey) {
			triggerSelectedKey();
		} else if (code == backKey || code == keyMap.getOrDefault("Num0", 49)) {
			deleteChar();
		}
		Anbu.forceRepaint();
	}

	private void triggerSelectedKey() {
		String keyText = getCurrentKeys()[selectRow][selectCol];
		if (keyText.equals("<-")) {
			deleteChar();
		} else if (keyText.equals("Shift")) {
			isShift = !isShift;
		} else if (keyText.equals("Sym")) {
			isSym = !isSym;
		} else if (keyText.equals("Space")) {
			insertChar(' ');
		} else if (keyText.equals("OK")) {
			active = false;
			final javax.microedition.lcdui.Display disp = Mobile.getActiveDisplay();
			if (disp != null) {
				disp.callSerially(new Runnable() {
					public void run() {
						javax.microedition.lcdui.Displayable current = disp.getCurrent();
						if (current instanceof javax.microedition.lcdui.TextBox) {
							javax.microedition.lcdui.TextBox box = (javax.microedition.lcdui.TextBox) current;
							box.keyPressed(org.recompile.mobile.Mobile.NOKIA_SOFT1);
						} else if (current instanceof javax.microedition.lcdui.Form) {
							// Re-render Form now that keyboard is closed (full screen)
							current.notifySetCurrent();
						}
					}
				});
			}
		} else {
			if (keyText.length() == 1) {
				insertChar(keyText.charAt(0));
			}
		}
	}

	private void insertChar(final char c) {
		final javax.microedition.lcdui.Display disp = Mobile.getActiveDisplay();
		if (disp != null) {
			disp.callSerially(new Runnable() {
				public void run() {
					javax.microedition.lcdui.TextField tf = Mobile.getTextField();
					if (tf != null) {
						tf.append(c);
						javax.microedition.lcdui.Displayable current = disp.getCurrent();
						if (current instanceof javax.microedition.lcdui.Form) {
							javax.microedition.lcdui.Form form = (javax.microedition.lcdui.Form) current;
							if (form.listener != null) {
								form.listener.itemStateChanged(tf);
							}
							form.notifySetCurrent(); // re-render Form to show updated text
						}
					} else {
						javax.microedition.lcdui.Displayable current = disp.getCurrent();
						if (current instanceof javax.microedition.lcdui.TextBox) {
							((javax.microedition.lcdui.TextBox) current).append(c);
						} else if (current != null) {
							current.keyPressed(c);
							current.keyReleased(c);
						}
					}
				}
			});
		}
	}

	private void deleteChar() {
		final javax.microedition.lcdui.Display disp = Mobile.getActiveDisplay();
		if (disp != null) {
			disp.callSerially(new Runnable() {
				public void run() {
					javax.microedition.lcdui.TextField tf = Mobile.getTextField();
					if (tf != null) {
						tf.delete();
						javax.microedition.lcdui.Displayable current = disp.getCurrent();
						if (current instanceof javax.microedition.lcdui.Form) {
							javax.microedition.lcdui.Form form = (javax.microedition.lcdui.Form) current;
							if (form.listener != null) {
								form.listener.itemStateChanged(tf);
							}
							form.notifySetCurrent(); // re-render Form to show updated text
						}
					} else {
						javax.microedition.lcdui.Displayable current = disp.getCurrent();
						if (current instanceof javax.microedition.lcdui.TextBox) {
							((javax.microedition.lcdui.TextBox) current).delete();
						} else if (current != null) {
							current.keyPressed(8);
							current.keyReleased(8);
						}
					}
				}
			});
		}
	}
}
