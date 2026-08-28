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


public class Form extends Screen
{

	public ItemStateListener listener;

	public Form(String title)
	{
		setTitle(title);
		platformImage = new PlatformImage(width, height);
		render();
	}

	public Form(String title, Item[] itemarray)
	{
		setTitle(title);

		if (items != null)
		{
			for (int i=0; i<itemarray.length; i++)
			{
				items.add(itemarray[i]);
			}
		}
		platformImage = new PlatformImage(width, height);
		render();
	}


	public int append(Image img) { items.add(new ImageItem("",img,0,"")); render(); return items.size()-1;  }

	public int append(Item item) { items.add(item);  render(); return items.size()-1; }

	public int append(String str) { items.add(new StringItem("",str)); render(); return items.size()-1;  }

	public void delete(int itemNum) { items.remove(itemNum); render(); }

	public void deleteAll() { items.clear(); render(); }

	public Item get(int itemNum) { return items.get(itemNum); }

	public int getHeight() { return 128; }

	public int getWidth() { return 64; }

	public void insert(int itemNum, Item item) { items.add(itemNum, item); render(); }

	public void set(int itemNum, Item item) { items.set(itemNum, item); render(); }

	public void setItemStateListener(ItemStateListener iListener) { listener = iListener; }

	public int size() { return items.size(); }

	/*
		Draw form, handle input
	*/

	public TextField getFocusedTextField() {
		if (currentItem >= 0 && currentItem < items.size() && items.get(currentItem) instanceof TextField) {
			return (TextField) items.get(currentItem);
		}
		return null;
	}

	public void keyPressed(int key)
	{
		if(listCommands==true)
		{
			keyPressedCommands(key);
			return;
		}

		if(items.size()<1) { return; }

		// If virtual keyboard is active, ignore input (keyboard handles navigation)
		if (org.recompile.freej2me.Anbu.instance != null
				&& org.recompile.freej2me.Anbu.instance.virtualKeyboard != null
				&& org.recompile.freej2me.Anbu.instance.virtualKeyboard.isActive()) {
			return;
		}

		boolean focusedOnTextField = currentItem >= 0 && currentItem < items.size()
				&& items.get(currentItem) instanceof TextField;
		boolean focusedOnChoiceGroup = currentItem >= 0 && currentItem < items.size()
				&& items.get(currentItem) instanceof ChoiceGroup;

		if (key == Mobile.NOKIA_SOFT3 || key == Mobile.KEY_NUM5) {
			if (focusedOnTextField) {
				// Open keyboard for editing instead of submitting
				if (org.recompile.freej2me.Anbu.instance != null && org.recompile.freej2me.Anbu.instance.virtualKeyboard != null) {
					Mobile.setTextField((TextField) items.get(currentItem));
					org.recompile.freej2me.Anbu.instance.virtualKeyboard.setActive(true);
				}
			} else if (focusedOnChoiceGroup) {
				ChoiceGroup cg = (ChoiceGroup) items.get(currentItem);
				if (cg.size() > 0) {
					if (cg.getType() == Choice.MULTIPLE) {
						int fIdx = cg.getFocusedIndex();
						boolean cur = cg.isSelected(fIdx);
						cg.setSelectedIndex(fIdx, !cur);
					} else {
						int next = (cg.getSelectedIndex() + 1) % cg.size();
						cg.setSelectedIndex(next, true);
						cg.setFocusedIndex(next);
					}
					if (listener != null) { listener.itemStateChanged(cg); }
				}
			} else {
				if (key == Mobile.NOKIA_SOFT3) { doDefaultCommand(); }
				else { doDefaultCommand(); }
			}
			render();
			return;
		}

		if (focusedOnChoiceGroup) {
			ChoiceGroup cg = (ChoiceGroup) items.get(currentItem);
			if (cg.getType() == Choice.MULTIPLE) {
				if (key == Mobile.NOKIA_UP || key == Mobile.KEY_NUM2) {
					if (cg.getFocusedIndex() > 0) {
						cg.setFocusedIndex(cg.getFocusedIndex() - 1);
						render();
						return;
					}
				} else if (key == Mobile.NOKIA_DOWN || key == Mobile.KEY_NUM8) {
					if (cg.getFocusedIndex() < cg.size() - 1) {
						cg.setFocusedIndex(cg.getFocusedIndex() + 1);
						render();
						return;
					}
				} else if (key == Mobile.NOKIA_LEFT || key == Mobile.KEY_NUM4) {
					cg.setFocusedIndex((cg.getFocusedIndex() - 1 + cg.size()) % cg.size());
					render();
					return;
				} else if (key == Mobile.NOKIA_RIGHT || key == Mobile.KEY_NUM6) {
					cg.setFocusedIndex((cg.getFocusedIndex() + 1) % cg.size());
					render();
					return;
				}
			} else {
				// EXCLUSIVE or POPUP
				if (key == Mobile.NOKIA_LEFT || key == Mobile.KEY_NUM4) {
					if (cg.size() > 0) {
						int prev = (cg.getSelectedIndex() - 1 + cg.size()) % cg.size();
						cg.setSelectedIndex(prev, true);
						cg.setFocusedIndex(prev);
						if (listener != null) { listener.itemStateChanged(cg); }
						render();
						return;
					}
				} else if (key == Mobile.NOKIA_RIGHT || key == Mobile.KEY_NUM6) {
					if (cg.size() > 0) {
						int next = (cg.getSelectedIndex() + 1) % cg.size();
						cg.setSelectedIndex(next, true);
						cg.setFocusedIndex(next);
						if (listener != null) { listener.itemStateChanged(cg); }
						render();
						return;
					}
				}
			}
		}

		switch(key)
		{
			case Mobile.KEY_NUM2: currentItem--; break;
			case Mobile.KEY_NUM8: currentItem++; break;
			case Mobile.NOKIA_UP: currentItem--; break;
			case Mobile.NOKIA_DOWN: currentItem++; break;
			case Mobile.NOKIA_SOFT1: doLeftCommand(); break;
			case Mobile.NOKIA_SOFT2: doRightCommand(); break;
		}
		if (currentItem>=items.size()) { currentItem=0; }
		if (currentItem<0) { currentItem = items.size()-1; }

		render();
	}

	public void notifySetCurrent()
	{
		render();
	}

}
