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


public class LocalDevice
{
	private static final LocalDevice INSTANCE = new LocalDevice();
	private final DiscoveryAgent discoveryAgent = new DiscoveryAgent();

	private LocalDevice() {}

	public static LocalDevice getLocalDevice() throws BluetoothStateException
	{
		return INSTANCE;
	}

	public DiscoveryAgent getDiscoveryAgent()
	{
		return discoveryAgent;
	}

	public String getBluetoothAddress()
	{
		return "000000000000";
	}

	public String getFriendlyName()
	{
		return "FreeJ2ME";
	}

	public int getDiscoverable()
	{
		return DiscoveryAgent.NOT_DISCOVERABLE;
	}

	public boolean setDiscoverable(int mode)
	{
		return mode == DiscoveryAgent.NOT_DISCOVERABLE || mode == DiscoveryAgent.GIAC || mode == DiscoveryAgent.LIAC;
	}

	public static boolean isPowerOn()
	{
		return false;
	}

	public static String getProperty(String property)
	{
		return null;
	}

	public ServiceRecord getRecord(javax.microedition.io.Connection notifier)
	{
		return null;
	}

	public void updateRecord(ServiceRecord srvRecord)
	{
	}
}
