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

import java.net.URL;
import java.util.Arrays;
import java.io.IOException;
import java.io.InputStream;
import java.io.ByteArrayInputStream;

import javax.microedition.lcdui.Image;
import javax.microedition.lcdui.Graphics;
import javax.microedition.lcdui.game.Sprite;
import javax.microedition.lcdui.game.GameCanvas;

import javax.imageio.ImageIO;
import java.io.ByteArrayOutputStream;
import java.awt.Graphics2D;
import java.awt.image.BufferedImage;
import java.awt.geom.AffineTransform;

public class PlatformImage extends javax.microedition.lcdui.Image {
	protected BufferedImage canvas;
	protected PlatformGraphics gc;

	public boolean isNull = false;
	public int gpuTexId = 0;
	public volatile boolean gpuTexDirty = true;

	public BufferedImage getCanvas() {
		return canvas;
	}

	public PlatformGraphics getGraphics() {
		gpuTexDirty = true;
		return gc;
	}

	protected void createGraphics() {
		gc = new PlatformGraphics(this);
		gc.setColor(0x000000);
	}

	public PlatformImage(int Width, int Height) {
		// Create blank Image
		width = Width;
		height = Height;

		canvas = new BufferedImage(Width, Height, BufferedImage.TYPE_INT_ARGB);
		createGraphics();

		gc.setColor(0xFFFFFF);
		gc.fillRect(0, 0, width, height);
		gc.setColor(0x000000);

		platformImage = this;
	}

	public PlatformImage(String name) {
		// Create Image from resource name
		// System.out.println("Image From Resource Name");
		BufferedImage temp;

		InputStream stream = Mobile.getPlatform().loader.getMIDletResourceAsStream(name);

		if (stream == null) {
			System.out.println("Couldn't Load Image Stream (can't find " + name + ")");
			isNull = true;
		} else {
			try {
				temp = ImageIO.read(stream);
				width = (int) temp.getWidth();
				height = (int) temp.getHeight();

				canvas = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB);
				createGraphics();

				gc.drawImage2(temp, 0, 0);
			} catch (Exception e) {
				System.out.println("Couldn't Load Image Stream " + name);
				e.printStackTrace();
				isNull = true;
			}
		}
		platformImage = this;
	}

	public PlatformImage(InputStream stream) {
		// Create Image from InputStream
		// System.out.println("Image From Stream");
		BufferedImage temp;
		try {
			temp = ImageIO.read(stream);
			width = (int) temp.getWidth();
			height = (int) temp.getHeight();

			canvas = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB);
			createGraphics();

			gc.drawImage2(temp, 0, 0);
		} catch (Exception e) {
			System.out.println("Couldn't Load Image Stream");
			isNull = true;
		}

		platformImage = this;
	}

	public PlatformImage(Image source) {
		// Create Image from Image
		width = source.platformImage.width;
		height = source.platformImage.height;

		canvas = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB);
		createGraphics();

		gc.drawImage2(source.platformImage.getCanvas(), 0, 0);

		platformImage = this;
	}

	private static byte[] sanitizePng(byte[] data, int offset, int length) {
		if (data == null || length < 8 || offset < 0 || offset + length > data.length) {
			return null;
		}
		// Check PNG signature: 89 50 4E 47 0D 0A 1A 0A
		if ((data[offset] & 0xFF) != 0x89 ||
				(data[offset + 1] & 0xFF) != 0x50 ||
				(data[offset + 2] & 0xFF) != 0x4E ||
				(data[offset + 3] & 0xFF) != 0x47 ||
				(data[offset + 4] & 0xFF) != 0x0D ||
				(data[offset + 5] & 0xFF) != 0x0A ||
				(data[offset + 6] & 0xFF) != 0x1A ||
				(data[offset + 7] & 0xFF) != 0x0A) {
			return null;
		}

		// Fast-path inspection: check if sanitization is actually needed (0 memory allocation)
		int pos = offset + 8;
		int limit = offset + length;
		int colorType = -1;
		boolean needsSanitizing = false;

		while (pos + 8 <= limit) {
			int len = ((data[pos] & 0xFF) << 24) |
					((data[pos + 1] & 0xFF) << 16) |
					((data[pos + 2] & 0xFF) << 8) |
					(data[pos + 3] & 0xFF);
			int typeInt = ((data[pos + 4] & 0xFF) << 24) |
					((data[pos + 5] & 0xFF) << 16) |
					((data[pos + 6] & 0xFF) << 8) |
					(data[pos + 7] & 0xFF);

			if (len < 0 || pos + 12 + len > limit) {
				needsSanitizing = true;
				break;
			}

			if (typeInt == 0x49484452) { // "IHDR"
				if (len >= 13) {
					colorType = data[pos + 8 + 9] & 0xFF;
				}
			} else if (typeInt == 0x74524E53) { // "tRNS"
				if (colorType == 6 || colorType == 4 || (colorType == 2 && len != 6)) {
					needsSanitizing = true;
					break;
				}
			} else if (typeInt == 0x504C5445) { // "PLTE"
				if (colorType == 0 || colorType == 4) {
					needsSanitizing = true;
					break;
				}
			} else if (typeInt == 0x49454E44) { // "IEND"
				pos += 12 + len;
				if (pos < limit) {
					needsSanitizing = true; // Trailing garbage/chunks present
				}
				break;
			}

			pos += 12 + len;
		}

		if (!needsSanitizing) {
			return null; // Stream is already compliant, no allocation needed!
		}

		try {
			ByteArrayOutputStream out = new ByteArrayOutputStream(length);
			out.write(data, offset, 8); // PNG signature

			pos = offset + 8;
			colorType = -1;

			while (pos + 8 <= limit) {
				int len = ((data[pos] & 0xFF) << 24) |
						((data[pos + 1] & 0xFF) << 16) |
						((data[pos + 2] & 0xFF) << 8) |
						(data[pos + 3] & 0xFF);
				int typeInt = ((data[pos + 4] & 0xFF) << 24) |
						((data[pos + 5] & 0xFF) << 16) |
						((data[pos + 6] & 0xFF) << 8) |
						(data[pos + 7] & 0xFF);

				if (len < 0 || pos + 12 + len > limit) {
					break;
				}

				if (typeInt == 0x49484452) { // "IHDR"
					if (len >= 13) {
						colorType = data[pos + 8 + 9] & 0xFF;
					}
					out.write(data, pos, 12 + len);
				} else if (typeInt == 0x74524E53) { // "tRNS"
					// If colorType is RGBA (6) or Gray+Alpha (4), or RGB (2) with non-6 len, skip invalid tRNS
					if (colorType != 6 && colorType != 4 && !(colorType == 2 && len != 6)) {
						out.write(data, pos, 12 + len);
					}
				} else if (typeInt == 0x504C5445) { // "PLTE"
					// In grayscale (0) or Gray+Alpha (4), PLTE is prohibited
					if (colorType != 0 && colorType != 4) {
						out.write(data, pos, 12 + len);
					}
				} else {
					out.write(data, pos, 12 + len);
				}

				pos += 12 + len;
				if (typeInt == 0x49454E44) { // "IEND"
					break;
				}
			}

			return out.toByteArray();
		} catch (Exception e) {
			return null;
		}
	}

	public PlatformImage(byte[] imageData, int imageOffset, int imageLength) {
		// Create Image from Byte Array Range (Data is PNG, JPG, etc.)
		try {
			byte[] sanitized = sanitizePng(imageData, imageOffset, imageLength);
			InputStream stream = (sanitized != null)
					? new ByteArrayInputStream(sanitized)
					: new ByteArrayInputStream(imageData, imageOffset, imageLength);

			BufferedImage temp;

			temp = ImageIO.read(stream);
			width = (int) temp.getWidth();
			height = (int) temp.getHeight();

			canvas = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB);
			createGraphics();

			gc.drawImage2(temp, 0, 0);
		} catch (Exception e) {
			System.out.println("Couldn't Load Image Data From Byte Array");
			canvas = new BufferedImage(Mobile.getPlatform().lcdWidth, Mobile.getPlatform().lcdHeight,
					BufferedImage.TYPE_INT_ARGB);
			createGraphics();
			// System.out.println(e.getMessage());
			e.printStackTrace();
			isNull = true;
		}

		platformImage = this;
	}

	public PlatformImage(int[] rgb, int Width, int Height, boolean processAlpha) {
		// createRGBImage (Data is ARGB pixel data)
		width = Width;
		height = Height;

		if (width < 1) {
			width = 1;
		}
		if (height < 1) {
			height = 1;
		}

		canvas = new BufferedImage(width, height, BufferedImage.TYPE_INT_ARGB);
		if (rgb != null) {
			if (!processAlpha) {
				int total = Math.min(rgb.length, width * height);
				int[] processed = new int[total];
				for (int i = 0; i < total; i++) {
					processed[i] = rgb[i] | 0xFF000000;
				}
				canvas.setRGB(0, 0, width, height, processed, 0, width);
			} else {
				canvas.setRGB(0, 0, width, height, rgb, 0, width);
			}
		}
		createGraphics();

		platformImage = this;
	}

	public PlatformImage(Image image, int x, int y, int Width, int Height, int transform) {
		// Create Image From Sub-Image, Transformed //
		BufferedImage sub = image.platformImage.canvas.getSubimage(x, y, Width, Height);

		canvas = transformImage(sub, transform);
		createGraphics();

		width = (int) canvas.getWidth();
		height = (int) canvas.getHeight();

		platformImage = this;
	}

	public void getRGB(int[] rgbData, int offset, int scanlength, int x, int y, int width, int height) {
		canvas.getRGB(x, y, width, height, rgbData, offset, scanlength);
	}

	public int getARGB(int x, int y) {
		return canvas.getRGB(x, y);
	}

	public int getPixel(int x, int y) {
		int[] rgbData = { 0 };
		canvas.getRGB(x, y, 1, 1, rgbData, 0, 1);
		return rgbData[0];
	}

	public void setPixel(int x, int y, int color) {
		int[] rgbData = { color };
		gc.drawRGB(rgbData, 0, 1, x, y, 1, 1, false);
	}

	public static BufferedImage transformImage(BufferedImage image, int transform) {
		int width = (int) image.getWidth();
		int height = (int) image.getHeight();
		int out_width = width;
		int out_height = height;

		AffineTransform af = new AffineTransform();

		switch (transform) {
			case Sprite.TRANS_NONE:
				break;

			case Sprite.TRANS_ROT90:
				af.translate(height, 0);
				af.rotate(Math.PI / 2);
				out_width = height;
				out_height = width;
				break;

			case Sprite.TRANS_ROT180:
				af.translate(width, height);
				af.rotate(Math.PI);
				break;

			case Sprite.TRANS_ROT270:
				af.translate(0, width);
				af.rotate(Math.PI * 3 / 2);
				out_width = height;
				out_height = width;
				break;

			case Sprite.TRANS_MIRROR:
				af.translate(width, 0);
				af.scale(-1, 1);
				break;

			case Sprite.TRANS_MIRROR_ROT90:
				af.translate(height, 0);
				af.rotate(Math.PI / 2);
				af.translate(width, 0);
				af.scale(-1, 1);
				out_width = height;
				out_height = width;
				break;

			case Sprite.TRANS_MIRROR_ROT180:
				af.translate(width, 0);
				af.scale(-1, 1);
				af.translate(width, height);
				af.rotate(Math.PI);
				break;

			case Sprite.TRANS_MIRROR_ROT270:
				af.translate(0, width);
				af.rotate(Math.PI * 3 / 2);
				af.translate(width, 0);
				af.scale(-1, 1);
				out_width = height;
				out_height = width;
				break;
		}

		BufferedImage transimage = new BufferedImage(out_width, out_height, BufferedImage.TYPE_INT_ARGB);
		Graphics2D gc = transimage.createGraphics();
		gc.drawImage(image, af, null);

		return transimage;
	}
}
