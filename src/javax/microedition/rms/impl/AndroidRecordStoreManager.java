/*
 * MicroEmulator
 * Copyright (C) 2008 Bartek Teodorczyk <barteo@barteo.net>
 * Copyright (C) 2017-2018 Nikita Shakarun
 * <p>
 * It is licensed under the following two licenses as alternatives:
 * 1. GNU Lesser General Public License (the "LGPL") version 2.1 or any newer version
 * 2. Apache License (the "AL") Version 2.0
 * <p>
 * You may not use this file except in compliance with at least one of
 * the above two licenses.
 * <p>
 * You may obtain a copy of the LGPL at
 * http://www.gnu.org/licenses/old-licenses/lgpl-2.1.txt
 * <p>
 * You may obtain a copy of the AL at
 * http://www.apache.org/licenses/LICENSE-2.0
 * <p>
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the LGPL or the AL for the specific language governing permissions and
 * limitations.
 *
 * @version $Id$
 */
package javax.microedition.rms.impl;

import android.util.Log;

import java.io.DataInputStream;
import java.io.DataOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.FileNotFoundException;
import java.io.IOException;
import java.util.Map;
import java.util.concurrent.ConcurrentHashMap;

import javax.microedition.rms.InvalidRecordIDException;
import javax.microedition.rms.RecordStore;
import javax.microedition.rms.RecordStoreException;
import javax.microedition.rms.RecordStoreNotFoundException;

import org.recompile.mobile.Mobile;

public class AndroidRecordStoreManager implements RecordStoreManager {
	private static final String TAG = "RecordStore";

	private final static String RECORD_STORE_HEADER_SUFFIX = ".rsh";

	private final static String RECORD_STORE_RECORD_SUFFIX = ".rsr";

	private final static Object NULL_STORE = new Object();

	public static final String ILLEGAL_FILENAME_CHARS = "[/\\\\:*?\"<>|]";

	// Store isolated cache of record stores per game suitename
	private static final Map<String, Map<String, Object>> suiteRecordStores = new ConcurrentHashMap<>();

	@Override
	public String getName() {
		return "Android record store";
	}

	public static String getCurrentSuiteName() {
		String suitename = "";
		org.recompile.mobile.MobilePlatform ap = Mobile.getActivePlatform();
		if (ap != null && ap.loader != null && ap.loader.suitename != null && !ap.loader.suitename.isEmpty()) {
			suitename = ap.loader.suitename;
		} else if (Mobile.getPlatform() != null && Mobile.getPlatform().loader != null && Mobile.getPlatform().loader.suitename != null) {
			suitename = Mobile.getPlatform().loader.suitename;
		}
		if (suitename == null || suitename.isEmpty()) {
			suitename = "default";
		}
		return suitename;
	}
	
	public static String getDataDir() {
		return "./rms/" + getCurrentSuiteName();
	}
	
	public static FileOutputStream openFileOutput(String name) throws FileNotFoundException {
		File dir = new File(getDataDir());
		File file = new File(dir, name);
		if (!dir.isDirectory() && !dir.mkdirs()) {
			throw new FileNotFoundException("Can't create directory: " + dir);
		}
		return new FileOutputStream(file);
	}
	
	public static FileInputStream openFileInput(String name) throws FileNotFoundException {
		return new FileInputStream(getFileByName(name));
	}

	public static boolean deleteFile(String name) {
		return getFileByName(name).delete();
	}

	public static File getFileByName(String name) {
		return new File(getDataDir(), name);
	}

	private synchronized Map<String, Object> getRecordStoresForCurrentSuite() {
		String suiteName = getCurrentSuiteName();
		Map<String, Object> stores = suiteRecordStores.get(suiteName);
		if (stores == null) {
			stores = new ConcurrentHashMap<>();
			File dataDir = new File(getDataDir());
			String[] list = dataDir.list();
			if (list != null) {
				for (String fileName : list) {
					if (fileName.endsWith(RECORD_STORE_HEADER_SUFFIX)) {
						stores.put(fileName.substring(0,
								fileName.length() - RECORD_STORE_HEADER_SUFFIX.length()), NULL_STORE);
					}
				}
			}
			suiteRecordStores.put(suiteName, stores);
		}
		return stores;
	}

	public static synchronized boolean backupCurrentSuiteToRmsFile(File targetFile) {
		try {
			if (targetFile.getParentFile() != null && !targetFile.getParentFile().exists()) {
				targetFile.getParentFile().mkdirs();
			}

			File dataDir = new File(getDataDir());
			if (!dataDir.exists() || !dataDir.isDirectory()) {
				Log.w(TAG, "No RMS data directory found to backup: " + dataDir.getPath());
				// Still create a valid empty RMS backup file
				try (DataOutputStream dos = new DataOutputStream(new FileOutputStream(targetFile))) {
					dos.write(new byte[]{ 'R', 'M', 'S', 0 });
					dos.writeInt(0);
				}
				return true;
			}

			File[] headerFiles = dataDir.listFiles(new java.io.FilenameFilter() {
				public boolean accept(File dir, String name) {
					return name.endsWith(RECORD_STORE_HEADER_SUFFIX);
				}
			});

			int numStores = (headerFiles != null) ? headerFiles.length : 0;
			try (DataOutputStream dos = new DataOutputStream(new FileOutputStream(targetFile))) {
				// 1. Magic
				dos.write(new byte[]{ 'R', 'M', 'S', 0 });
				// 2. Store Count
				dos.writeInt(numStores);

				if (headerFiles != null) {
					// Sort for deterministic order
					java.util.Arrays.sort(headerFiles, new java.util.Comparator<File>() {
						public int compare(File f1, File f2) {
							return f1.getName().compareTo(f2.getName());
						}
					});

					for (File hFile : headerFiles) {
						String hName = hFile.getName();
						String storeName = hName.substring(0, hName.length() - RECORD_STORE_HEADER_SUFFIX.length());

						int lastRecordId = 0;
						try (DataInputStream dis = new DataInputStream(new FileInputStream(hFile))) {
							RecordStoreImpl rsi = new RecordStoreImpl(null);
							rsi.readHeader(dis);
							lastRecordId = rsi.getNumRecords() > 0 ? rsi.getNumRecords() : 1;
						} catch (Exception e) {
							Log.e(TAG, "Error reading header: " + hFile, e);
						}

						// Find all record files for this store
						final String prefix = storeName + ".";
						File[] recFiles = dataDir.listFiles(new java.io.FilenameFilter() {
							public boolean accept(File dir, String name) {
								return name.startsWith(prefix) && name.endsWith(RECORD_STORE_RECORD_SUFFIX);
							}
						});

						java.util.Map<Integer, byte[]> recordsMap = new java.util.TreeMap<>();
						if (recFiles != null) {
							for (File rFile : recFiles) {
								String rName = rFile.getName();
								try {
									int pLen = prefix.length();
									int sLen = RECORD_STORE_RECORD_SUFFIX.length();
									int recId = Integer.parseInt(rName.substring(pLen, rName.length() - sLen));
									try (DataInputStream rDis = new DataInputStream(new FileInputStream(rFile))) {
										int id = rDis.readInt();
										int tag = rDis.readInt();
										int len = rDis.readInt();
										byte[] rData = new byte[len];
										rDis.readFully(rData);
										recordsMap.put(recId, rData);
										if (recId > lastRecordId) {
											lastRecordId = recId;
										}
									}
								} catch (Exception e) {
									Log.e(TAG, "Error reading record: " + rFile, e);
								}
							}
						}

						int nextRecordId = Math.max(lastRecordId + 1, recordsMap.size() + 1);
						dos.writeUTF(storeName);
						dos.writeInt(nextRecordId);

						for (int id = 1; id < nextRecordId; id++) {
							byte[] rData = recordsMap.get(id);
							if (rData == null) {
								rData = new byte[0];
							}
							dos.writeInt(id);
							dos.writeShort(0x002B);
							dos.writeInt(rData.length);
							dos.write(rData);
						}
					}
				}
			}

			Log.d(TAG, "RMS Backup created successfully at: " + targetFile.getAbsolutePath());
			return true;
		} catch (Exception e) {
			Log.e(TAG, "Failed to backup RMS: " + e.getMessage(), e);
			return false;
		}
	}

	public static synchronized boolean restoreCurrentSuiteFromRmsFile(File backupFile) {
		try {
			if (!backupFile.exists() || !backupFile.isFile()) {
				Log.e(TAG, "Backup file does not exist: " + backupFile.getAbsolutePath());
				return false;
			}

			// Clear current suite data first
			clearCurrentSuiteData();

			File dataDir = new File(getDataDir());
			if (!dataDir.exists()) {
				dataDir.mkdirs();
			}

			try (DataInputStream dis = new DataInputStream(new FileInputStream(backupFile))) {
				byte[] magic = new byte[4];
				dis.readFully(magic);
				if (magic[0] != 'R' || magic[1] != 'M' || magic[2] != 'S' || magic[3] != 0) {
					Log.e(TAG, "Invalid RMS backup magic header");
					return false;
				}

				int numStores = dis.readInt();
				for (int s = 0; s < numStores; s++) {
					String storeName = dis.readUTF();
					int nextRecordId = dis.readInt();
					int numRecords = Math.max(0, nextRecordId - 1);

					RecordStoreImpl rsi = new RecordStoreImpl(null, storeName);

					for (int r = 0; r < numRecords; r++) {
						int recId = dis.readInt();
						short marker = dis.readShort(); // 0x002B
						int dataLen = dis.readInt();
						byte[] recData = new byte[dataLen];
						dis.readFully(recData);

						// Write record file
						File recFile = new File(dataDir, storeName + "." + recId + RECORD_STORE_RECORD_SUFFIX);
						try (DataOutputStream rDos = new DataOutputStream(new FileOutputStream(recFile))) {
							rDos.writeInt(recId);
							rDos.writeInt(0); // tag
							rDos.writeInt(dataLen);
							rDos.write(recData);
						}

						rsi.records.put(recId, recData);
					}

					// Write header file
					File headerFile = new File(dataDir, storeName + RECORD_STORE_HEADER_SUFFIX);
					try (DataOutputStream hDos = new DataOutputStream(new FileOutputStream(headerFile))) {
						rsi.writeHeader(hDos);
					}
				}
			}

			// Reset cache
			suiteRecordStores.remove(getCurrentSuiteName());
			Log.d(TAG, "RMS Restored successfully from: " + backupFile.getAbsolutePath());
			return true;
		} catch (Exception e) {
			Log.e(TAG, "Failed to restore RMS: " + e.getMessage(), e);
			return false;
		}
	}

	public static synchronized boolean clearCurrentSuiteData() {
		try {
			File dataDir = new File(getDataDir());
			if (dataDir.exists() && dataDir.isDirectory()) {
				File[] files = dataDir.listFiles();
				if (files != null) {
					for (File f : files) {
						f.delete();
					}
				}
			}
			suiteRecordStores.remove(getCurrentSuiteName());
			Log.d(TAG, "RMS Data cleared for suite: " + getCurrentSuiteName());
			return true;
		} catch (Exception e) {
			Log.e(TAG, "Failed to clear RMS data: " + e.getMessage(), e);
			return false;
		}
	}

	@Override
	public void deleteRecordStore(String recordStoreName) throws RecordStoreException {
		Map<String, Object> recordStores = getRecordStoresForCurrentSuite();

		recordStoreName = recordStoreName.replaceAll(ILLEGAL_FILENAME_CHARS, "");
		Object value = recordStores.get(recordStoreName);
		if (value == null) {
			throw new RecordStoreNotFoundException(recordStoreName);
		}
		if (value instanceof RecordStoreImpl && ((RecordStoreImpl) value).isOpen()) {
			throw new RecordStoreException();
		}

		File dataDir = new File(getDataDir());
		String prefix = recordStoreName + ".";
		String[] files = dataDir.list();
		if (files != null) {
			for (String name : files) {
				int dot = name.indexOf('.', prefix.length() + 1);
				if ((dot == -1 || dot == name.lastIndexOf('.')) && name.startsWith(prefix)) {
					//noinspection ResultOfMethodCallIgnored
					new File(dataDir, name).delete();
				}
			}
		}

		recordStores.remove(recordStoreName);
		Log.d(TAG, "RecordStore " + recordStoreName + " deleted from " + dataDir.getPath());
	}

	@Override
	public RecordStore openRecordStore(String recordStoreName, boolean createIfNecessary)
			throws RecordStoreException {
		Map<String, Object> recordStores = getRecordStoresForCurrentSuite();
		recordStoreName = recordStoreName.replaceAll(ILLEGAL_FILENAME_CHARS, "");

		Object value = recordStores.get(recordStoreName);
		if (value instanceof RecordStoreImpl && ((RecordStoreImpl) value).isOpen()) {
			((RecordStoreImpl) value).setOpen();
			return (RecordStoreImpl) value;
		}

		RecordStoreImpl recordStoreImpl;
		String headerName = getHeaderFileName(recordStoreName);
		File headerFile = new File(getDataDir(), headerName);
		try (DataInputStream dis = new DataInputStream(new FileInputStream(headerFile))) {
			recordStoreImpl = new RecordStoreImpl(this);
			recordStoreImpl.readHeader(dis);
			recordStoreImpl.setOpen();
		} catch (FileNotFoundException e) {
			if (!createIfNecessary) {
				throw new RecordStoreNotFoundException(recordStoreName);
			}
			recordStoreImpl = new RecordStoreImpl(this, recordStoreName);
			recordStoreImpl.setOpen();
			saveToDisk(recordStoreImpl, -1);
		} catch (IOException e) {
			Log.e(TAG, "openRecordStore: broken header " + headerFile, e);
			recordStoreImpl = new RecordStoreImpl(this, recordStoreName);
			recordStoreImpl.setOpen();
			saveToDisk(recordStoreImpl, -1);
		}

		recordStores.put(recordStoreName, recordStoreImpl);
		synchronized (recordStoreImpl.records) {
			File dataDir = new File(getDataDir());
			String prefix = recordStoreName + ".";
			String[] files = dataDir.list();
			if (files != null) {
				for (String name : files) {
					if (name.startsWith(prefix) && name.endsWith(RECORD_STORE_RECORD_SUFFIX)) {
						File file = new File(dataDir, name);
						try (DataInputStream dis = new DataInputStream(new FileInputStream(file))) {
							recordStoreImpl.readRecord(dis);
						} catch (IOException e) {
							Log.e(TAG, "loadFromDisk: broken record " + file, e);
							int pLen = prefix.length();
							int sLen = RECORD_STORE_RECORD_SUFFIX.length();
							int nLen = name.length();
							if (pLen + sLen < nLen) {
								try {
									int recordId = Integer.parseInt(name.substring(pLen, nLen - sLen));
									recordStoreImpl.records.put(recordId, new byte[0]);
								} catch (NumberFormatException numberFormatException) {
									Log.d(TAG, "loadFromDisk: ERROR stubbing broken record " + file);
								}
							}
						}
					}
				}
			}

		}

		Log.d(TAG, "RecordStore " + recordStoreName + " opened in " + getDataDir());
		return recordStoreImpl;
	}

	@Override
	public String[] listRecordStores() {
		Map<String, Object> recordStores = getRecordStoresForCurrentSuite();
		String[] result = recordStores.keySet().toArray(new String[0]);

		if (result.length > 0) {
			return result;
		} else {
			return null;
		}
	}

	@Override
	public void deleteRecord(RecordStoreImpl recordStoreImpl, int recordId)
			throws RecordStoreException {
		deleteFromDisk(recordStoreImpl, recordId);
	}

	@Override
	public void loadRecord(RecordStoreImpl recordStoreImpl, int recordId)
			throws RecordStoreException {
		String recordName = getRecordFileName(recordStoreImpl.getName(), recordId);
		try (DataInputStream dis = new DataInputStream(openFileInput(recordName))) {
			recordStoreImpl.readRecord(dis);
		} catch (FileNotFoundException e) {
			throw new InvalidRecordIDException();
		} catch (IOException e) {
			Log.e(TAG, "RecordStore.loadFromDisk: ERROR reading " + recordName, e);
		}
	}

	@Override
	public void saveRecord(RecordStoreImpl recordStoreImpl, int recordId)
			throws RecordStoreException {
		saveToDisk(recordStoreImpl, recordId);
	}

	private synchronized void deleteFromDisk(RecordStoreImpl recordStore, int recordId)
			throws RecordStoreException {
		String headerName = getHeaderFileName(recordStore.getName());
		try (DataOutputStream dos = new DataOutputStream(openFileOutput(headerName))) {
			recordStore.writeHeader(dos);
		} catch (IOException e) {
			Log.e(TAG, "RecordStore.saveToDisk: ERROR writing object to " + headerName, e);
			throw new RecordStoreException(e.getMessage());
		}

		deleteFile(getRecordFileName(recordStore.getName(), recordId));
	}

	/**
	 * @param recordId -1 for storing only header
	 */
	private synchronized void saveToDisk(RecordStoreImpl recordStore, int recordId)
			throws RecordStoreException {
		String headerName = getHeaderFileName(recordStore.getName());
		try (DataOutputStream dos = new DataOutputStream(openFileOutput(headerName))) {
			recordStore.writeHeader(dos);
		} catch (IOException e) {
			Log.e(TAG, "RecordStore.saveToDisk: ERROR writing object to " + headerName, e);
			throw new RecordStoreException(e.getMessage());
		}

		if (recordId != -1) {
			String recordName = getRecordFileName(recordStore.getName(), recordId);
			try (DataOutputStream dos = new DataOutputStream(openFileOutput(recordName))) {
				recordStore.writeRecord(dos, recordId);
			} catch (IOException e) {
				Log.e(TAG, "RecordStore.saveToDisk: ERROR writing object to " + recordName, e);
				throw new RecordStoreException(e.getMessage());
			}
		}
	}

	@Override
	public int getSizeAvailable(RecordStoreImpl recordStoreImpl) {
		// TODO should return free space on device
		return 1024 * 1024;
	}

	private String getHeaderFileName(String recordStoreName) {
		return recordStoreName + RECORD_STORE_HEADER_SUFFIX;
	}

	private String getRecordFileName(String recordStoreName, int recordId) {
		return recordStoreName + "." + recordId + RECORD_STORE_RECORD_SUFFIX;
	}
}
