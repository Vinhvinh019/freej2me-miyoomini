package org.recompile.freej2me;

public class PixelFontRenderer {
	private static final long GLYPH_0 = 0b01110_10001_10001_10001_10001_10001_01110L;
	private static final long GLYPH_1 = 0b00100_01100_00100_00100_00100_00100_01110L;
	private static final long GLYPH_2 = 0b01110_10001_00001_00010_00100_01000_11111L;
	private static final long GLYPH_3 = 0b11111_00010_00100_00010_00001_10001_01110L;
	private static final long GLYPH_4 = 0b00010_00110_01010_10010_11111_00010_00010L;
	private static final long GLYPH_5 = 0b11111_10000_11110_00001_00001_10001_01110L;
	private static final long GLYPH_6 = 0b01110_10000_11110_10001_10001_10001_01110L;
	private static final long GLYPH_7 = 0b11111_00001_00010_00100_01000_01000_01000L;
	private static final long GLYPH_8 = 0b01110_10001_10001_01110_10001_10001_01110L;
	private static final long GLYPH_9 = 0b01110_10001_10001_01111_00001_00001_01110L;
	private static final long GLYPH_F = 0b11111_10000_11110_10000_10000_10000_10000L;
	private static final long GLYPH_P = 0b11110_10001_10001_11110_10000_10000_10000L;
	private static final long GLYPH_S = 0b01111_10000_01110_00001_00001_10001_01110L;
	private static final long GLYPH_COLON = 0b00000_01100_01100_00000_01100_01100_00000L;
	private static final long GLYPH_SPACE = 0b00000_00000_00000_00000_00000_00000_00000L;

	private static long getGlyph(char ch) {
		switch (ch) {
			case '0': return GLYPH_0;
			case '1': return GLYPH_1;
			case '2': return GLYPH_2;
			case '3': return GLYPH_3;
			case '4': return GLYPH_4;
			case '5': return GLYPH_5;
			case '6': return GLYPH_6;
			case '7': return GLYPH_7;
			case '8': return GLYPH_8;
			case '9': return GLYPH_9;
			case 'F': return GLYPH_F;
			case 'P': return GLYPH_P;
			case 'S': return GLYPH_S;
			case ':': return GLYPH_COLON;
			case ' ': return GLYPH_SPACE;
			default: return 0L;
		}
	}

	public static void drawChar(int[] data, int lcdWidth, int lcdHeight, char ch, int startX, int startY, int color) {
		long bits = getGlyph(ch);
		if (bits == 0L) return;

		for (int r = 0; r < 7; r++) {
			for (int c = 0; c < 5; c++) {
				int bitIdx = 34 - (r * 5 + c);
				if (((bits >> bitIdx) & 1L) == 1L) {
					int px = startX + c;
					int py = startY + r;
					if (px >= 0 && px < lcdWidth && py >= 0 && py < lcdHeight) {
						data[py * lcdWidth + px] = color;
					}
				}
			}
		}
	}

	public static void drawFpsString(int[] data, int lcdWidth, int lcdHeight, String str, int startX, int startY) {
		int len = str.length();
		// Draw solid drop shadow (Right, Bottom, Bottom-Right)
		int[] dx = {1, 0, 1};
		int[] dy = {0, 1, 1};
		for (int d = 0; d < 3; d++) {
			for (int i = 0; i < len; i++) {
				drawChar(data, lcdWidth, lcdHeight, str.charAt(i), startX + i * 6 + dx[d], startY + dy[d], 0xFF000000);
			}
		}
		// Draw green text
		for (int i = 0; i < len; i++) {
			drawChar(data, lcdWidth, lcdHeight, str.charAt(i), startX + i * 6, startY, 0xFF00FF00);
		}
	}
}
