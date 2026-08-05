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



public class TextBox extends Screen
{

	private String title;
	private String text;
	private int max;
	private int constraints;
	private String mode;
	private Ticker ticker;


	public TextBox(String Title, String value, int maxSize, int Constraints)
	{
		title = Title;
		text = value != null ? value : "";
		max = maxSize;
		constraints = Constraints;
		platformImage = new org.recompile.mobile.PlatformImage(width, height);
	}

	public void append(char c)
	{
		if(text == null) {
			text = "";
		}
		if(text.length()>=max)
		{
			return;
		}
		text = text + c;
		render();
	}
	
	public void delete()
	{
		if(text == null) {
			text = "";
		}
		if (text.length() > 0) {
			text = text.substring(0, text.length() - 1);
		}
		render();
	}

	public void notifySetCurrent()
	{
		render();
	}

	public void repaint()
	{
		render();
	}

	public void keyPressed(int key)
	{
		if(listCommands==true)
		{
			keyPressedCommands(key);
			return;
		}
		switch(key)
		{
			case org.recompile.mobile.Mobile.NOKIA_SOFT1: doLeftCommand(); break;
			case org.recompile.mobile.Mobile.NOKIA_SOFT2: doRightCommand(); break;
		}
	}

	public void render() {
		if (platformImage == null) {
			platformImage = new org.recompile.mobile.PlatformImage(width, height);
		}
		org.recompile.mobile.PlatformGraphics gc = platformImage.getGraphics();
		
		int h = height / 2;

		// Background
		// Top half: white
		gc.setColor(0xFFFFFF);
		gc.fillRect(0, 0, width, h);
		// Bottom half: solid black to clear any background game graphics
		gc.setColor(0x000000);
		gc.fillRect(0, h, width, height - h);
		gc.setColor(0x000000);
		
		// Set font for title
		gc.setFont(Font.getFont(Font.FACE_SYSTEM, Font.STYLE_BOLD, Font.SIZE_SMALL));
		
		// Title
		gc.drawString(title != null ? title : "Input Text", width / 2, 2, Graphics.HCENTER);
		gc.drawLine(0, 18, width, 18);
		gc.drawLine(0, h - 18, width, h - 18);
		
		// Draw Text area
		gc.drawRect(5, 22, width - 10, h - 42);
		
		// Set font for content
		gc.setFont(Font.getFont(Font.FACE_SYSTEM, Font.STYLE_PLAIN, Font.SIZE_SMALL));
		
		// Draw text lines inside the box
		gc.setColor(0x000000);
		String textToShow = text != null ? text : "";
		
		java.util.ArrayList<String> lines = new java.util.ArrayList<>();
		int maxW = width - 20;
		Font curFont = gc.getFont();
		int start = 0;
		while (start < textToShow.length()) {
			int len = 1;
			while (start + len <= textToShow.length() && curFont.stringWidth(textToShow.substring(start, start + len)) <= maxW) {
				len++;
			}
			len--;
			if (len <= 0) len = 1;
			lines.add(textToShow.substring(start, start + len));
			start += len;
		}
		
		int y = 25;
		int lineHeight = curFont.getHeight();
		for (String line : lines) {
			if (y + lineHeight > h - 22) break;
			gc.drawString(line, 10, y, Graphics.LEFT);
			y += lineHeight;
		}
		
		// Draw block cursor
		int cursorY = lines.isEmpty() ? y : y - lineHeight;
		if (cursorY < h - 22) {
			int cursorX = 10;
			if (!lines.isEmpty()) {
				String lastLine = lines.get(lines.size() - 1);
				cursorX = 10 + curFont.stringWidth(lastLine);
			}
			gc.fillRect(cursorX, cursorY, 6, lineHeight);
		}
		
		// Set font for commands
		gc.setFont(Font.getFont(Font.FACE_SYSTEM, Font.STYLE_BOLD, Font.SIZE_SMALL));
		
		// Render commands at the bottom of the top half
		gc.setColor(0x000000);
		switch (commands.size()) {
			case 0:
				break;
			case 1:
				gc.drawString(commands.get(0).getLabel(), 3, h - 16, Graphics.LEFT);
				break;
			case 2:
				gc.drawString(commands.get(0).getLabel(), 3, h - 16, Graphics.LEFT);
				gc.drawString(commands.get(1).getLabel(), width - 3, h - 16, Graphics.RIGHT);
				break;
			default:
				gc.drawString("Options", 3, h - 16, Graphics.LEFT);
				break;
		}
		
		if (org.recompile.mobile.Mobile.getActiveDisplay() != null && org.recompile.mobile.Mobile.getActiveDisplay().getCurrent() == this) {
			org.recompile.mobile.Mobile.getPlatform().repaint(platformImage, 0, 0, width, h);
		}
	}

	public void delete(int offset, int length)
	{
		text = text.substring(0, offset) + text.substring(offset+length);
	}

	public int getCaretPosition() { return 0; }

	public int getChars(char[] data)
	{
		for(int i=0; i<text.length(); i++)
		{
			data[i] = text.charAt(i);
		}
		return text.length();
	}

	public int getConstraints() { return constraints; }

	public int getMaxSize() { return max; }

	public String getString() { return text; }

	public void insert(char[] data, int offset, int length, int position)
	{
		StringBuilder out = new StringBuilder();
		out.append(text, 0, position);
		out.append(data, offset, length);
		out.append(text.substring(position));
		text = out.toString();
	}

	public void insert(String src, int position)
	{
		StringBuilder out = new StringBuilder();
		out.append(text, 0, position);
		out.append(src);
		out.append(text.substring(position));
		text = out.toString();
	}

	public void setChars(char[] data, int offset, int length)
	{
		StringBuilder out = new StringBuilder();
		out.append(data, offset, length);
		text = out.toString();
	}

	public void setConstraints(int Constraints) { constraints = Constraints;  }

	public void setInitialInputMode(String characterSubset) { mode = characterSubset; }

	public int setMaxSize(int maxSize) { max = maxSize; return max; }

	public void setString(String value) { text = value; }

	public void setTicker(Ticker tick) { ticker = tick; }

	public void setTitle(String s) { title = s; }

	public int size() { return text.length(); }

 }
