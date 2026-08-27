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
package org.recompile.freej2me;

import java.util.HashMap;
import java.io.File;
import java.io.BufferedReader;
import java.io.FileReader;
import java.io.FileOutputStream;
import java.io.BufferedWriter;
import java.io.OutputStreamWriter;
import java.nio.file.Files;
import java.nio.file.Paths;

import org.recompile.mobile.Mobile;

public class SDLConfig
{
	private int width;
	private int height;

	private File file;
	private String configPath = "";
	private String configFile = "";

	public static final HashMap<String, String> globalSettings = new HashMap<String, String>();

	public HashMap<String, String> settings = new HashMap<String, String>(6);

	public SDLConfig()
	{
		if (Mobile.getPlatform() != null) {
			width = Mobile.getPlatform().lcdWidth;
			height = Mobile.getPlatform().lcdHeight;
		} else {
			width = 240;
			height = 320;
		}
	}

	public static synchronized void loadGlobalConfig()
	{
		String dp = (Mobile.getPlatform() != null && Mobile.getPlatform().dataPath != null) ? Mobile.getPlatform().dataPath : "./";
		String globalConfigFile = dp + "./config/global.conf";
		try
		{
			File gfile = new File(globalConfigFile);
			if (gfile.exists())
			{
				BufferedReader reader = new BufferedReader(new FileReader(gfile));
				String line;
				while ((line = reader.readLine()) != null)
				{
					String[] parts = line.split(":");
					if (parts.length == 2)
					{
						String k = parts[0].trim();
						String v = parts[1].trim();
						if (!k.isEmpty() && !v.isEmpty())
						{
							globalSettings.put(k, v);
						}
					}
				}
				reader.close();
			}
		}
		catch (Exception e)
		{
			System.out.println("Problem Reading Global Config: " + globalConfigFile);
			System.out.println(e.getMessage());
		}
	}

	public static synchronized void saveGlobalConfig()
	{
		String dp = (Mobile.getPlatform() != null && Mobile.getPlatform().dataPath != null) ? Mobile.getPlatform().dataPath : "./";
		String globalConfigFile = dp + "./config/global.conf";
		try
		{
			File gfile = new File(globalConfigFile);
			if (gfile.getParentFile() != null)
			{
				gfile.getParentFile().mkdirs();
			}
			FileOutputStream gfout = new FileOutputStream(globalConfigFile);
			BufferedWriter gwriter = new BufferedWriter(new OutputStreamWriter(gfout));
			for (String key : globalSettings.keySet())
			{
				gwriter.write(key + ":" + globalSettings.get(key) + "\n");
			}
			gwriter.close();
		}
		catch (Exception e)
		{
			System.out.println("Problem Saving Global Config: " + globalConfigFile);
			System.out.println(e.getMessage());
		}
	}

	public static synchronized String getGlobal(String key, String def)
	{
		if (globalSettings.isEmpty())
		{
			loadGlobalConfig();
		}
		return globalSettings.getOrDefault(key, def);
	}

	public static synchronized void setGlobal(String key, String val)
	{
		if (globalSettings.isEmpty())
		{
			loadGlobalConfig();
		}
		globalSettings.put(key, val);
		saveGlobalConfig();
		// Sync to all running sessions
		for (int i = 0; i < Mobile.sessions.size(); i++)
		{
			if (Mobile.sessions.get(i).platform != null && Mobile.sessions.get(i).platform.config != null)
			{
				Mobile.sessions.get(i).platform.config.settings.put(key, val);
			}
		}
	}

	public static boolean isGlobalKey(String key)
	{
		return key.equals("showFpsPosition") || key.equals("scaleQuality") || key.equals("runInBackground")
				|| key.startsWith("rotation_") || key.startsWith("scaleQuality_");
	}

	public void init(String appname)
	{
		loadGlobalConfig();
		// Copy global settings to local instance
		settings.putAll(globalSettings);

		String dp = (Mobile.getPlatform() != null && Mobile.getPlatform().dataPath != null) ? Mobile.getPlatform().dataPath : "./";
		configPath = dp + "./config/" + appname;
		configFile = configPath + "/game.conf";
		// Load Config //
		try
		{
			Files.createDirectories(Paths.get(configPath));
		}
		catch (Exception e)
		{
			System.out.println("Problem Creating Config Path " + configPath);
			System.out.println(e.getMessage());
		}

		try // Check Config File
		{
			file = new File(configFile);
			if (!file.exists())
			{
				file.createNewFile();
				settings.put("width", "" + width);
				settings.put("height", "" + height);
				settings.put("sound", "100");
				settings.put("phone", "p");
				settings.put("fps", "60");
				saveGameConfigOnly();
			}
		}
		catch (Exception e)
		{
			System.out.println("Problem Opening Config " + configFile);
			System.out.println(e.getMessage());
		}

		try // Read Records
		{
			BufferedReader reader = new BufferedReader(new FileReader(file));
			String line;
			while ((line = reader.readLine()) != null)
			{
				String[] parts = line.split(":");
				if (parts.length == 2)
				{
					String k = parts[0].trim();
					String v = parts[1].trim();
					if (!k.isEmpty() && !v.isEmpty())
					{
						settings.put(k, v);
					}
				}
			}
			reader.close();
			if (!settings.containsKey("width")) { settings.put("width", "" + width); }
			if (!settings.containsKey("height")) { settings.put("height", "" + height); }
			if (!settings.containsKey("sound")) { settings.put("sound", "100"); }
			if (!settings.containsKey("phone")) { settings.put("phone", "p"); }
			if (!settings.containsKey("fps")) { settings.put("fps", "60"); }

			int w = Integer.parseInt(settings.get("width"));
			int h = Integer.parseInt(settings.get("height"));
			if (width != w || height != h)
			{
				width = w;
				height = h;
			}
		}
		catch (Exception e)
		{
			System.out.println("Problem Reading Config: " + configFile);
			System.out.println(e.getMessage());
		}
	}

	public void saveGameConfigOnly()
	{
		if (file == null) return;
		try
		{
			FileOutputStream fout = new FileOutputStream(file);
			BufferedWriter writer = new BufferedWriter(new OutputStreamWriter(fout));

			for (String key : settings.keySet())
			{
				if (isGlobalKey(key))
				{
					continue;
				}
				writer.write(key + ":" + settings.get(key) + "\n");
			}
			writer.close();
		}
		catch (Exception e)
		{
			System.out.println("Problem Saving Game Config " + configFile);
			System.out.println(e.getMessage());
		}
	}

	public void saveConfig()
	{
		// Sync any global keys from settings into globalSettings
		for (String key : settings.keySet())
		{
			if (isGlobalKey(key))
			{
				globalSettings.put(key, settings.get(key));
			}
		}
		saveGlobalConfig();
		saveGameConfigOnly();
	}
}
