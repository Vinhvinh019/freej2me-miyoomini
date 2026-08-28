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



public class ChoiceGroup extends Item implements Choice
{

	private String label;

    private int type;

	private ArrayList<String> strings = new ArrayList<String>();

	private ArrayList<Image> images = new ArrayList<Image>();

	private ArrayList<Boolean> selectedStates = new ArrayList<Boolean>();

	private int fitPolicy;

	private int selectedIndex = 0;

	private int focusedIndex = 0;

	public String getLabel() { return label != null ? label : ""; }

	public int getType() { return type; }

	public int getFocusedIndex() { return focusedIndex; }

	public void setFocusedIndex(int index) {
		if (strings.isEmpty()) { focusedIndex = 0; return; }
		if (index < 0) index = 0;
		if (index >= strings.size()) index = strings.size() - 1;
		focusedIndex = index;
	}

	public ChoiceGroup(String choiceLabel, int choiceType)
	{
		label = choiceLabel;
		type = choiceType;
	}

	public ChoiceGroup(String choiceLabel, int choiceType, String[] stringElements, Image[] imageElements)
	{
		label = choiceLabel;
		type = choiceType;
		if (stringElements != null) {
			for(int i=0; i<stringElements.length; i++)
			{
				try
				{
					strings.add(stringElements[i]);
					images.add(imageElements != null && i < imageElements.length ? imageElements[i] : null);
					if (type == Choice.MULTIPLE) {
						selectedStates.add(false);
					} else {
						selectedStates.add(selectedStates.isEmpty());
					}
				}
				catch(Exception e) { }
			}
		}
	}

	ChoiceGroup(String choiceLabel, int choiceType, boolean validateChoiceType)
	{
		label = choiceLabel;
		type = choiceType;
	}

	ChoiceGroup(String choiceLabel, int choiceType, String[] stringElements, Image[] imageElements, boolean validateChoiceType)
	{
		this(choiceLabel, choiceType, stringElements, imageElements);
	}

	public int append(String stringPart, Image imagePart) {
		strings.add(stringPart);
		images.add(imagePart);
		if (type == Choice.MULTIPLE) {
			selectedStates.add(false);
		} else {
			selectedStates.add(selectedStates.isEmpty());
		}
		return strings.size() - 1;
	}

	public void delete(int itemNum) {
		if (itemNum >= 0 && itemNum < strings.size()) {
			strings.remove(itemNum);
			images.remove(itemNum);
			if (itemNum < selectedStates.size()) {
				selectedStates.remove(itemNum);
			}
			if (focusedIndex >= strings.size()) {
				focusedIndex = Math.max(0, strings.size() - 1);
			}
			if (selectedIndex >= strings.size()) {
				selectedIndex = Math.max(0, strings.size() - 1);
			}
		}
	}

	public void deleteAll() {
		strings.clear();
		images.clear();
		selectedStates.clear();
		focusedIndex = 0;
		selectedIndex = 0;
	}

	public int getFitPolicy() { return fitPolicy; }

	public Font getFont(int itemNum) { return Font.getDefaultFont(); }

	public Image getImage(int elementNum) {
		if (elementNum >= 0 && elementNum < images.size()) return images.get(elementNum);
		return null;
	}

	public int getSelectedFlags(boolean[] selectedArray) {
		if (selectedArray == null) return 0;
		int count = 0;
		for (int i = 0; i < selectedArray.length && i < strings.size(); i++) {
			boolean s = isSelected(i);
			selectedArray[i] = s;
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
		return selectedIndex;
	}

	public String getString(int elementNum) {
		if (elementNum >= 0 && elementNum < strings.size()) return strings.get(elementNum);
		return "";
	}

  	public void insert(int elementNum, String stringPart, Image imagePart)
	{
		if (elementNum >= 0 && elementNum <= strings.size()) {
			strings.add(elementNum, stringPart);
			images.add(elementNum, imagePart);
			if (type == Choice.MULTIPLE) {
				selectedStates.add(elementNum, false);
			} else {
				selectedStates.add(elementNum, selectedStates.isEmpty());
			}
		}
	}

  	public boolean isSelected(int elementNum) {
		if (type == Choice.MULTIPLE) {
			if (elementNum >= 0 && elementNum < selectedStates.size()) {
				return selectedStates.get(elementNum);
			}
			return false;
		}
		return elementNum == selectedIndex;
	}

  	public void set(int elementNum, String stringPart, Image imagePart)
	{
		if (elementNum >= 0 && elementNum < strings.size()) {
			strings.set(elementNum, stringPart);
			images.set(elementNum, imagePart);
		}
	}

	public void setFitPolicy(int policy) { fitPolicy = policy; }

	public void setFont(int itemNum, Font font) { }

	public void setSelectedFlags(boolean[] selectedArray) {
		if (selectedArray == null) return;
		if (type == Choice.MULTIPLE) {
			for (int i = 0; i < selectedArray.length && i < strings.size(); i++) {
				while (selectedStates.size() <= i) {
					selectedStates.add(false);
				}
				selectedStates.set(i, selectedArray[i]);
			}
		} else {
			for (int i = 0; i < selectedArray.length && i < strings.size(); i++) {
				if (selectedArray[i]) {
					setSelectedIndex(i, true);
					break;
				}
			}
		}
	}

  	public void setSelectedIndex(int elementNum, boolean selected) {
		if (elementNum < 0 || elementNum >= strings.size()) return;
		if (type == Choice.MULTIPLE) {
			while (selectedStates.size() <= elementNum) {
				selectedStates.add(false);
			}
			selectedStates.set(elementNum, selected);
		} else {
			if (selected) {
				selectedIndex = elementNum;
				for (int i = 0; i < selectedStates.size(); i++) {
					selectedStates.set(i, i == elementNum);
				}
			}
		}
	}

	public int size() { return strings.size(); }

}
