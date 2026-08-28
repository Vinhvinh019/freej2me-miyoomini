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
import org.recompile.mobile.PlatformImage;
import org.recompile.mobile.PlatformGraphics;

import java.util.ArrayList;

public class List extends Screen implements Choice
{

	public static Command SELECT_COMMAND = new Command("Select", Command.SCREEN, 0);

	private int fitPolicy = Choice.TEXT_WRAP_ON;

	private int type;

	private ArrayList<Boolean> selectedStates = new ArrayList<Boolean>();

	public int getType() { return type; }

	public List(String title, int listType)
	{
		setTitle(title);
		type = listType;

		platformImage = new PlatformImage(width, height);

		render();
	}

	public List(String title, int listType, String[] stringElements, Image[] imageElements)
	{
		setTitle(title);
		type = listType;

		if (stringElements != null) {
			for(int i=0; i<stringElements.length; i++)
			{
				if(imageElements!=null && i < imageElements.length && imageElements[i] != null)
				{
					items.add(new ImageItem(stringElements[i], imageElements[i], 0, stringElements[i]));
				}	
				else
				{
					items.add(new StringItem(stringElements[i], stringElements[i]));
				}
				if (type == Choice.MULTIPLE) {
					selectedStates.add(false);
				} else {
					selectedStates.add(selectedStates.isEmpty());
				}
			}
		}

		platformImage = new PlatformImage(width, height);
		render();
	}

	public int append(String stringPart, Image imagePart)
	{ 
			if(imagePart!=null)
			{
				items.add(new ImageItem(stringPart, imagePart, 0, stringPart));
			}
			else
			{
				items.add(new StringItem(stringPart, stringPart));
			}
			if (type == Choice.MULTIPLE) {
				selectedStates.add(false);
			} else {
				selectedStates.add(selectedStates.isEmpty());
			}
			render();
			return items.size()-1;
	}

	public void delete(int elementNum)
	{
		try
		{
			if (elementNum >= 0 && elementNum < items.size()) {
				items.remove(elementNum);
				if (elementNum < selectedStates.size()) {
					selectedStates.remove(elementNum);
				}
			}
		}
		catch (Exception e) { }
		render();
	}

	public void deleteAll() { items.clear(); selectedStates.clear(); render(); }

	public int getFitPolicy() { return fitPolicy; }

	public Font getFont(int elementNum) { return Font.getDefaultFont(); }

	public Image getImage(int elementNum) {
		if (elementNum >= 0 && elementNum < items.size() && items.get(elementNum) instanceof ImageItem) {
			return ((ImageItem)(items.get(elementNum))).getImage();
		}
		return null;
	}
	
	public int getSelectedFlags(boolean[] selectedArray_return) {
		if (selectedArray_return == null) return 0;
		int count = 0;
		for (int i = 0; i < selectedArray_return.length && i < items.size(); i++) {
			boolean s = isSelected(i);
			selectedArray_return[i] = s;
			if (s) count++;
		}
		return count;
	}

	public int getSelectedIndex() {
		if (type == Choice.MULTIPLE) {
			for (int i = 0; i < selectedStates.size(); i++) {
				if (selectedStates.get(i)) return i;
			}
			return -1;
		}
		return currentItem;
	}

	public String getString(int elementNum) {
		if (elementNum >= 0 && elementNum < items.size() && items.get(elementNum) instanceof StringItem) {
			return ((StringItem)(items.get(elementNum))).getText();
		}
		return "";
	}

	public void insert(int elementNum, String stringPart, Image imagePart)
	{
		if(elementNum<items.size() && elementNum>=0)
		{
			try
			{
				if(imagePart!=null)
				{
					items.add(elementNum, new ImageItem(stringPart, imagePart, 0, stringPart));
				}
				else
				{
					items.add(elementNum, new StringItem(stringPart, stringPart));
				}
				if (type == Choice.MULTIPLE) {
					selectedStates.add(elementNum, false);
				} else {
					selectedStates.add(elementNum, selectedStates.isEmpty());
				}
			}
			catch(Exception e)
			{
				append(stringPart, imagePart);
			} 
		}
		else
		{
			append(stringPart, imagePart);
		}
		render();
	}

	public boolean isSelected(int elementNum) {
		if (type == Choice.MULTIPLE) {
			if (elementNum >= 0 && elementNum < selectedStates.size()) {
				return selectedStates.get(elementNum);
			}
			return false;
		}
		return elementNum == currentItem;
	}

	public void set(int elementNum, String stringPart, Image imagePart)
	{
		if (elementNum >= 0 && elementNum < items.size()) {
			if(imagePart!=null)
			{
				items.set(elementNum, new ImageItem(stringPart, imagePart, 0, stringPart));
			}
			else
			{
				items.set(elementNum, new StringItem(stringPart, stringPart));
			}
		}
	}
	
	public void setFitPolicy(int fitpolicy) { fitPolicy = fitpolicy; }

	public void setFont(int elementNum, Font font) { }
		
	public void setSelectCommand(Command command) { SELECT_COMMAND = command; }
 
	public void setSelectedFlags(boolean[] selectedArray) {
		if (selectedArray == null) return;
		if (type == Choice.MULTIPLE) {
			for (int i = 0; i < selectedArray.length && i < items.size(); i++) {
				while (selectedStates.size() <= i) {
					selectedStates.add(false);
				}
				selectedStates.set(i, selectedArray[i]);
			}
		} else {
			for (int i = 0; i < selectedArray.length && i < items.size(); i++) {
				if (selectedArray[i]) {
					setSelectedIndex(i, true);
					break;
				}
			}
		}
	}

	public void setSelectedIndex(int elementNum, boolean selected)
	{
		if (elementNum < 0 || elementNum >= items.size()) return;
		if (type == Choice.MULTIPLE) {
			while (selectedStates.size() <= elementNum) {
				selectedStates.add(false);
			}
			selectedStates.set(elementNum, selected);
		} else {
			if(selected == true)
			{
				currentItem = elementNum;
				for (int i = 0; i < selectedStates.size(); i++) {
					selectedStates.set(i, i == elementNum);
				}
			}
		}
		render();
	}

	public int size() { return items.size(); }

	/*
		Draw list, handle input
	*/

	public void keyPressed(int key)
	{
		if(items.size()<1) { return; }
		switch(key)
		{
			case Mobile.KEY_NUM2: currentItem--; break;
			case Mobile.KEY_NUM8: currentItem++; break;
			case Mobile.NOKIA_UP: currentItem--; break;
			case Mobile.NOKIA_DOWN: currentItem++; break;
			case Mobile.NOKIA_SOFT1: doLeftCommand(); break;
			case Mobile.NOKIA_SOFT2: doRightCommand(); break;
			case Mobile.NOKIA_SOFT3:
			case Mobile.KEY_NUM5:
				if (type == Choice.MULTIPLE) {
					setSelectedIndex(currentItem, !isSelected(currentItem));
				}
				doDefaultCommand();
				break;
		}
		if (currentItem>=items.size()) { currentItem=0; }
		if (currentItem<0) { currentItem = items.size()-1; }
		render();
	}

	protected void doDefaultCommand()
	{
		if(commandlistener!=null)
		{
			commandlistener.commandAction(SELECT_COMMAND, this);
		}
	}

	public void notifySetCurrent()
	{
		render();
	}
}
