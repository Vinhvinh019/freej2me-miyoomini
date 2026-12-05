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
package javax.microedition.lcdui;

import org.recompile.mobile.Mobile;
import java.awt.FontMetrics;

import java.awt.Graphics2D;
import java.awt.image.BufferedImage;

import java.io.File;
import java.awt.GraphicsEnvironment;

import org.recompile.freej2me.Anbu;

public final class Font {
	public static final int FACE_MONOSPACE = 32;
	public static final int FACE_PROPORTIONAL = 64;
	public static final int FACE_SYSTEM = 0;

	public static final int FONT_INPUT_TEXT = 1;
	public static final int FONT_STATIC_TEXT = 0;

	public static final int SIZE_LARGE = 16;
	public static final int SIZE_MEDIUM = 12;
	public static final int SIZE_SMALL = 8;

	public static final int STYLE_BOLD = 1;
	public static final int STYLE_ITALIC = 2;
	public static final int STYLE_PLAIN = 0;
	public static final int STYLE_UNDERLINED = 4;

	private int face;
	private int style;
	private int size;

	private static Font defaultFont = new Font(Font.FACE_SYSTEM, Font.STYLE_PLAIN, Font.SIZE_MEDIUM);

	// public PlatformFont platformFont;
	public FontMetrics fm;
	public java.awt.Font awtFont;

	private static volatile java.awt.Font cjkBaseFont = null;
	private static volatile boolean cjkInitDone = false;
	private java.awt.Font cjkAwtFont = null;
	private FontMetrics cjkFm = null;

	private static java.awt.Font getCjkBaseFont() {
		if (!cjkInitDone) {
			synchronized (Font.class) {
				if (!cjkInitDone) {
					String[] candidates = {
						"/opt/zulu/lib/fonts/zpix.ttf",
						"/opt/zulu/lib/fonts/MiSans-Normal.ttf",
						"/usr/share/fonts/truetype/noto/NotoSansSC-VF.ttf"
					};
					for (String path : candidates) {
						try {
							File f = new File(path);
							if (f.exists()) {
								cjkBaseFont = java.awt.Font.createFont(java.awt.Font.TRUETYPE_FONT, f);
								System.err.println("[Font] Loaded CJK fallback font: " + path);
								break;
							}
						} catch (Throwable ignored) {}
					}
					if (cjkBaseFont == null) {
						cjkBaseFont = new java.awt.Font(java.awt.Font.SANS_SERIF, java.awt.Font.PLAIN, 12);
					}
					cjkInitDone = true;
				}
			}
		}
		return cjkBaseFont;
	}

	private void ensureCjkDerived() {
		if (cjkAwtFont == null) {
			cjkAwtFont = getCjkBaseFont().deriveFont(style, convertSize(size));
			BufferedImage bi = new BufferedImage(1, 1, BufferedImage.TYPE_BYTE_BINARY);
			Graphics2D g = bi.createGraphics();
			cjkFm = g.getFontMetrics(cjkAwtFont);
			g.dispose();
		}
	}

	public java.awt.Font resolveFontFor(String str) {
		if (str == null || str.isEmpty() || awtFont == null) {
			return awtFont;
		}
		if (awtFont.canDisplayUpTo(str) == -1) {
			return awtFont;
		}
		ensureCjkDerived();
		return (cjkAwtFont != null) ? cjkAwtFont : awtFont;
	}

	// private static final int[] sizes = {22, 18, 26};

	private Font(int fontFace, int fontStyle, int fontSize) {
		face = fontFace;
		style = fontStyle;
		size = fontSize;
		// platformFont = new PlatformFont(this);
		// String fontFace = java.awt.Font.SANS_SERIF;

		awtFont = Anbu.getFont().deriveFont(style, convertSize(size));
		;
		BufferedImage bi = new BufferedImage(1, 1, BufferedImage.TYPE_BYTE_BINARY);
		Graphics2D g = bi.createGraphics();
		fm = g.getFontMetrics(awtFont);

		/* fm=platformFont.gc.getFontMetrics(); */
	}

	public int charsWidth(char[] ch, int offset, int length) {
		int len = 0;
		for (int i = offset; i < offset + length; i++) {
			if (i < ch.length) {
				len += charWidth(ch[i]);
			}
		}
		return len;
	}

	/*
	 * public int charWidth(char ch) { return stringWidth(String.valueOf(ch)); }
	 * 
	 * public int getBaselinePosition() { return convertSize(size); }
	 * 
	 * public static Font getDefaultFont() { return defaultFont; }
	 * 
	 * public int getFace() { return face; }
	 * 
	 * public static Font getFont(int fontSpecifier) { return defaultFont; }
	 * 
	 * public static Font getFont(int face, int style, int size) { return new
	 * Font(face, style, size); }
	 * 
	 * public int getHeight() { return convertSize(size); }
	 * 
	 * public int getSize() { return size; }
	 * 
	 * public int getPointSize() { return convertSize(size); }
	 * 
	 * public int getStyle() { return style; }
	 * 
	 * public boolean isBold() { return (style & STYLE_BOLD) == STYLE_BOLD; }
	 * 
	 * public boolean isItalic() { return (style & STYLE_ITALIC) == STYLE_ITALIC; }
	 * 
	 * public boolean isPlain() { return style == STYLE_PLAIN; }
	 * 
	 * public boolean isUnderlined() { return (style & STYLE_UNDERLINED) ==
	 * STYLE_UNDERLINED; }
	 * 
	 * public int stringWidth(String str)
	 * {
	 * return platformFont.stringWidth(str);
	 * }
	 * 
	 * public int substringWidth(String str, int offset, int len)
	 * {
	 * return stringWidth(str.substring(offset, offset+len));
	 * }
	 */

	public int charWidth(char ch) {

		// System.out.println("char:"+ch);
		/*
		 * if(ch==(char)0)
		 * {
		 * return 0;
		 * }
		 */
		/*
		 * if(String.valueOf(ch).length()==0)
		 * {
		 * return 0;
		 * }
		 */
		if (awtFont != null && !awtFont.canDisplay(ch)) {
			ensureCjkDerived();
			if (cjkFm != null) {
				return cjkFm.charWidth(ch);
			}
		}
		if ((ch >= 0x4E00 && ch <= 0x9FFF) || (ch >= 0x3400 && ch <= 0x4DBF)) {
			return 8;
		}
		return fm.charWidth(ch);
		// return fm.getHeight();

	}

	public int getBaselinePosition() {
		return convertSize(size);
	}

	public static Font getDefaultFont() {
		return defaultFont;
	}

	public int getFace() {
		return face;
	}

	public static Font getFont(int fontSpecifier) {
		return defaultFont;
	}

	public static Font getFont(int face, int style, int size) {
		return new Font(face, style, size);
	}

	public int getHeight() {

		/*
		 * if(size<SIZE_MEDIUM)
		 * {
		 * return sizes[1];
		 * }
		 * else if(size<SIZE_LARGE)
		 * {
		 * return sizes[0];
		 * }
		 * else
		 * {
		 * return sizes[2];
		 * }
		 */
		return fm.getHeight();

		// return convertSize(size);
	}

	public int getSize() {
		return size;
	}

	public int getPointSize() {
		return convertSize(size);
	}

	public int getStyle() {
		return style;
	}

	public boolean isBold() {
		return (style & STYLE_BOLD) == STYLE_BOLD;
	}

	public boolean isItalic() {
		return (style & STYLE_ITALIC) == STYLE_ITALIC;
	}

	public boolean isPlain() {
		return style == STYLE_PLAIN;
	}

	public boolean isUnderlined() {
		return (style & STYLE_UNDERLINED) == STYLE_UNDERLINED;
	}

	public int stringWidth(String str) {
		// System.out.println("对话:"+str+" size:"+size);
		// return fm.stringWidth(str);
		if (str == null) {
			return 0;
		}

		int len = 0;
		int strLen = str.length();
		for (int i = 0; i < strLen; i++) {
			len += charWidth(str.charAt(i));
		}
		return len;
	}

	public int substringWidth(String str, int offset, int len) {
		return stringWidth(str.substring(offset, offset + len));
	}

	private int convertSize(int size) {
		switch (size) {
			case SIZE_LARGE:
				return 16;
			case SIZE_MEDIUM:
				return 12;
			case SIZE_SMALL:
				return 8;
			default:
				return 8;
		}

	}
}
