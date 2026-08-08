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

import java.util.ArrayList;
import java.util.Timer;
import java.util.TimerTask;

import org.recompile.mobile.Mobile;
import org.recompile.mobile.PlatformImage;
import org.recompile.mobile.PlatformGraphics;


public class Alert extends Screen
{

	public static final Command DISMISS_COMMAND = new Command("OK", Command.OK, 0);

	public static final int FOREVER = -2;


	private String message;

	private Image image;

	private AlertType type;

	private int timeout = FOREVER;

	private Gauge indicator;

	private Displayable nextScreen = null;

	private Timer timer = null;


	public Alert(String title)
	{
		this(title, null, null, null);
	}

	public Alert(String title, String alertText, Image alertImage, AlertType alertType)
	{
		setTitle(title);
		setString(alertText);
		setImage(alertImage);
		setType(alertType);

		setTimeout(getDefaultTimeout());

		addCommand(Alert.DISMISS_COMMAND);

		setCommandListener(defaultListener);
		platformImage = new PlatformImage(width, height);
	}

	public int getDefaultTimeout() { return Alert.FOREVER; }

	public int getTimeout() { return timeout; }

	public void setTimeout(int time) { timeout = time; }

	public AlertType getType() { return type; }

	public void setType(AlertType t) { type = t; }

	public String getString() { return message; }

	public void setString(String text)
	{
		message = text;
		render();
	}

	public Image getImage() { return image; }

	public void setImage(Image img) { image = img; render(); }

	public void setIndicator(Gauge gauge) { indicator = gauge; render(); }

	public Gauge getIndicator() { return indicator; }

	public Displayable getNextScreen() { return nextScreen; }

	public void setNextScreen(Displayable next) { nextScreen = next; }

	public void addCommand(Command cmd)
	{
		super.addCommand(cmd);

		if (getCommands().size() == 2)
		{
			super.removeCommand(Alert.DISMISS_COMMAND);
		}
		render();
	}

	public void removeCommand(Command cmd)
	{
		if (getCommands().size() > 1)
		{
			super.removeCommand(cmd);
		}
		render();
	}

	public void setCommandListener(CommandListener listener)
	{
		if (listener == null)
		{
			listener = defaultListener;
		}
		super.setCommandListener(listener);
	}

	public CommandListener defaultListener = new CommandListener()
	{
		public void commandAction(Command cmd, Displayable d)
		{
			dismiss();
		}
	};

	public synchronized void dismiss()
	{
		cancelTimer();
		Displayable target = nextScreen;
		if (target == null || target == this)
		{
			target = Mobile.getDisplay().getPrevious();
		}
		if (target != null && target != this)
		{
			Mobile.getDisplay().setCurrent(target);
		}
	}

	public synchronized void cancelTimer()
	{
		if (timer != null)
		{
			timer.cancel();
			timer = null;
		}
	}

	public synchronized void startTimer()
	{
		cancelTimer();
		if (timeout > 0)
		{
			timer = new Timer();
			timer.schedule(new TimerTask()
			{
				@Override
				public void run()
				{
					dismiss();
				}
			}, timeout);
		}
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
		if (listCommands)
		{
			keyPressedCommands(key);
			return;
		}
		switch (key)
		{
			case Mobile.NOKIA_SOFT1:
				doLeftCommand();
				break;
			case Mobile.NOKIA_SOFT2:
				doRightCommand();
				break;
			case Mobile.NOKIA_SOFT3:
			case Mobile.KEY_NUM5:
				doDefaultCommand();
				break;
		}
	}

	@Override
	protected void doLeftCommand()
	{
		cancelTimer();
		if (getCommands().size() > 0 && commandlistener != null && commandlistener != defaultListener)
		{
			commandlistener.commandAction(getCommands().get(0), this);
		}
		else
		{
			dismiss();
		}
	}

	@Override
	protected void doRightCommand()
	{
		cancelTimer();
		if (getCommands().size() > 1 && commandlistener != null && commandlistener != defaultListener)
		{
			commandlistener.commandAction(getCommands().get(1), this);
		}
		else
		{
			dismiss();
		}
	}

	@Override
	protected void doDefaultCommand()
	{
		cancelTimer();
		if (getCommands().size() > 0 && commandlistener != null && commandlistener != defaultListener)
		{
			commandlistener.commandAction(getCommands().get(0), this);
		}
		else
		{
			dismiss();
		}
	}

	public void render()
	{
		if (platformImage == null)
		{
			platformImage = new PlatformImage(width, height);
		}
		PlatformGraphics gc = platformImage.getGraphics();

		// Draw background
		gc.setColor(0x222222);
		gc.fillRect(0, 0, width, height);

		int cardMargin = 12;
		int cardW = width - (cardMargin * 2);
		int cardH = height - (cardMargin * 2);

		// Header color based on AlertType
		int headerColor = 0x0066CC;
		if (type == AlertType.ERROR) headerColor = 0xCC0000;
		else if (type == AlertType.WARNING) headerColor = 0xCC6600;
		else if (type == AlertType.CONFIRMATION) headerColor = 0x009933;
		else if (type == AlertType.ALARM) headerColor = 0x9900CC;

		// Draw dialog box card
		gc.setColor(0xFFFFFF);
		gc.fillRect(cardMargin, cardMargin, cardW, cardH);
		gc.setColor(headerColor);
		gc.fillRect(cardMargin, cardMargin, cardW, 24);

		// Header title
		gc.setColor(0xFFFFFF);
		gc.setFont(Font.getFont(Font.FACE_SYSTEM, Font.STYLE_BOLD, Font.SIZE_SMALL));
		String titleText = getTitle() != null ? getTitle() : "Alert";
		gc.drawString(titleText, cardMargin + 6, cardMargin + 4, Graphics.LEFT);

		// Message content
		gc.setColor(0x000000);
		gc.setFont(Font.getFont(Font.FACE_SYSTEM, Font.STYLE_PLAIN, Font.SIZE_SMALL));
		Font font = gc.getFont();
		int lineHeight = font.getHeight();
		int contentY = cardMargin + 32;

		if (image != null)
		{
			gc.drawImage(image, width / 2, contentY, Graphics.HCENTER | Graphics.TOP);
			contentY += image.getHeight() + 6;
		}

		if (message != null && !message.isEmpty())
		{
			int maxW = cardW - 12;
			int start = 0;
			while (start < message.length() && contentY + lineHeight < cardMargin + cardH - 24)
			{
				int len = 1;
				while (start + len <= message.length() && font.stringWidth(message.substring(start, start + len)) <= maxW)
				{
					len++;
				}
				len--;
				if (len <= 0) len = 1;
				gc.drawString(message.substring(start, start + len), cardMargin + 6, contentY, Graphics.LEFT);
				contentY += lineHeight;
				start += len;
			}
		}

		// Draw Commands / Softkeys at bottom
		gc.setFont(Font.getFont(Font.FACE_SYSTEM, Font.STYLE_BOLD, Font.SIZE_SMALL));
		gc.setColor(0x000000);
		int bottomY = height - cardMargin - 18;

		if (getCommands().size() == 1)
		{
			gc.drawString(getCommands().get(0).getLabel(), cardMargin + 6, bottomY, Graphics.LEFT);
		}
		else if (getCommands().size() >= 2)
		{
			gc.drawString(getCommands().get(0).getLabel(), cardMargin + 6, bottomY, Graphics.LEFT);
			gc.drawString(getCommands().get(1).getLabel(), width - cardMargin - 6, bottomY, Graphics.RIGHT);
		}
		else
		{
			gc.drawString("OK", cardMargin + 6, bottomY, Graphics.LEFT);
		}

		if (Mobile.getActiveDisplay() != null && Mobile.getActiveDisplay().getCurrent() == this)
		{
			Mobile.getPlatform().repaint(platformImage, 0, 0, width, height);
		}
	}

}
