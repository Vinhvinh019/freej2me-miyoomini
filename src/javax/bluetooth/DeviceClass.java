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
package javax.bluetooth;


public class DeviceClass
{
	private final int record;

	public DeviceClass(int record)
	{
		this.record = record;
	}

	public int getServiceClasses()
	{
		return record & 0x00FFE000;
	}

	public int getMajorDeviceClass()
	{
		return record & 0x00001F00;
	}

	public int getMinorDeviceClass()
	{
		return record & 0x000000FC;
	}
}
