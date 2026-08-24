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

import javax.microedition.lcdui.Alert;
import javax.microedition.lcdui.Displayable;
import javax.microedition.midlet.MIDlet;

import javax.microedition.lcdui.Image;

import java.util.Vector;
import java.util.Timer;
import java.util.TimerTask;

import org.recompile.mobile.Mobile;

public class Display
{
	public static final int LIST_ELEMENT = 1;
	public static final int CHOICE_GROUP_ELEMENT = 2;
	public static final int ALERT = 3;
	public static final int COLOR_BACKGROUND = 0;
	public static final int COLOR_FOREGROUND = 1;
	public static final int COLOR_HIGHLIGHTED_BACKGROUND = 2;
	public static final int COLOR_HIGHLIGHTED_FOREGROUND = 3;
	public static final int COLOR_BORDER = 4;
	public static final int COLOR_HIGHLIGHTED_BORDER = 5;


	private Displayable current;

	public static Display display;

	public Vector<Runnable> serialCalls;

	private volatile boolean isRunning = true;
	private Thread edtThread;

	public static volatile Thread eventThread = null;

	public Display()
	{
		display = this;

		Mobile.setDisplay(this);
		Mobile.saveCurrentSession(Mobile.getPlatform().originalJarUrl);

		serialCalls = new Vector<Runnable>(16);
		isRunning = true;
		edtThread = new Thread(new Runnable()
		{
			public void run()
			{
				Display.eventThread = Thread.currentThread();
				while (isRunning)
				{
					Runnable r = null;
					synchronized (serialCalls)
					{
						while (serialCalls.isEmpty() && isRunning)
						{
							try
							{
								serialCalls.wait();
							}
							catch (InterruptedException e)
							{
								if (!isRunning) return;
							}
						}
						if (!serialCalls.isEmpty())
						{
							r = serialCalls.remove(0);
						}
					}
					if (r != null)
					{
						try
						{
							r.run();
						}
						catch (Throwable e)
						{
							System.err.println("[Display] Exception in serial call: " + e);
							e.printStackTrace();
						}
					}
				}
			}
		}, "Display-EDT");
		edtThread.setDaemon(true);
		edtThread.start();
	}

	public void callSerially(Runnable r)
	{
		if (r == null) return;
		synchronized (serialCalls)
		{
			if (r instanceof Canvas.RepaintRunnable)
			{
				int idx = serialCalls.indexOf(r);
				if (idx != -1)
				{
					Canvas.RepaintRunnable existing = (Canvas.RepaintRunnable) serialCalls.get(idx);
					existing.merge((Canvas.RepaintRunnable) r);
					return;
				}
			}
			else if (serialCalls.contains(r))
			{
				return;
			}
			serialCalls.add(r);
			serialCalls.notifyAll();
		}
	}

	public boolean flashBacklight(int duration) { return true; }

	public int getBestImageHeight(int imageType)
	{
		switch(imageType)
		{
			case LIST_ELEMENT: return Mobile.getPlatform().lcdHeight / 8;
			case CHOICE_GROUP_ELEMENT: return Mobile.getPlatform().lcdHeight / 8;
			case ALERT: return Mobile.getPlatform().lcdHeight;
		}
		return Mobile.getPlatform().lcdHeight;
	}

	public int getBestImageWidth(int imageType)
	{
		return Mobile.getPlatform().lcdWidth;
	}

	public int getBorderStyle(boolean highlighted) { return 0; }

	public int getColor(int colorSpecifier)
	{
		switch(colorSpecifier)
		{
			case COLOR_BACKGROUND: return 0;
			case COLOR_FOREGROUND: return 0xFFFFFF;
			case COLOR_HIGHLIGHTED_BACKGROUND: return 0xFFFFFF;
			case COLOR_HIGHLIGHTED_FOREGROUND: return 0;
			case COLOR_BORDER: return 0x808080;
			case COLOR_HIGHLIGHTED_BORDER: return 0xFFFFFF;
		}
		return 0;
	}

	public Displayable getCurrent() { return current; }

	public static Display getDisplay(MIDlet m) {
		if (m != null) {
			Display d = m.getDisplay();
			if (d != null) {
				return d;
			}
		}
		if (display != null) {
			return display;
		}
		if (Mobile.getDisplay() != null) {
			return Mobile.getDisplay();
		}
		return new Display();
	}

	public boolean isColor() { return true; }

	public int numAlphaLevels() { return 256; }

	public int numColors() { return 16777216; }

	private Displayable previous = null;

	public Displayable getPrevious() { return previous; }

	public void setCurrent(Displayable next)
	{
		if (next == null) return;
		System.out.println("[Display] setCurrent: " + next.getClass().getName() + " (" + next.width + "x" + next.height + ")");
		try
		{
			if (next instanceof Alert)
			{
				Alert alert = (Alert) next;
				if (alert.getNextScreen() == null && current != alert && current != null)
				{
					alert.setNextScreen(current);
				}
				alert.startTimer();
			}
			else
			{
				if (current != null && !(current instanceof Alert))
				{
					previous = current;
				}
			}

			if (this == Mobile.getActiveDisplay()) {
				boolean shouldShowKeyboard = (next instanceof TextBox);
				if (org.recompile.freej2me.Anbu.instance != null && org.recompile.freej2me.Anbu.instance.virtualKeyboard != null) {
					org.recompile.freej2me.Anbu.instance.virtualKeyboard.setActive(shouldShowKeyboard);
				}
			}
			next.showNotify();
			current = next;
			current.notifySetCurrent();
			if (this == Mobile.getActiveDisplay()) {
				Mobile.getPlatform().flushGraphics(current.platformImage, 0,0, current.width, current.height);
			}
			//System.out.println("Set Current "+current.width+", "+current.height);
		}
		catch (Exception e)
		{
			System.out.println("Problem with setCurrent(next)");
			e.printStackTrace();
		}
	}

	public void setCurrent(Alert alert, Displayable next)
	{
		try
		{
			if (alert != null)
			{
				alert.setNextScreen(next != null ? next : current);
				setCurrent((Displayable) alert);
			}
		}
		catch (Exception e)
		{
			System.out.println("Problem with setCurrent(alert, next)");
			e.printStackTrace();
		}
	}

	public void setCurrentItem(Item item) { System.out.println("Display.setCurrentItem"); }

	public boolean vibrate(int duration)
	{
		//System.out.println("Vibrate");
		return true;
	}

}
