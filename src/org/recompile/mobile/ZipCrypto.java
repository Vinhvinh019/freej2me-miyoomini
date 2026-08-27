/*
    This file is part of FreeJ2ME.
    PKWARE Traditional ZipCrypto Decryptor for Encrypted J2ME JARs
*/
package org.recompile.mobile;

import java.io.*;
import java.util.*;
import java.util.zip.CRC32;
import java.util.zip.Inflater;

public class ZipCrypto {
    private static final int[] CRC_TABLE = new int[256];
    static {
        CRC32 crc = new CRC32();
        for (int i = 0; i < 256; i++) {
            crc.reset();
            crc.update(i);
            CRC_TABLE[i] = (int) crc.getValue();
        }
    }

    private static int crc32(int key, byte b) {
        return (key >>> 8) ^ CRC_TABLE[(key ^ b) & 0xFF];
    }

    public static Map<String, byte[]> extractAll(InputStream is, String password) {
        Map<String, byte[]> map = new HashMap<String, byte[]>();
        if (is == null) return map;
        if (password == null) password = "";

        try {
            ByteArrayOutputStream baos = new ByteArrayOutputStream();
            byte[] buf = new byte[8192];
            int read;
            while ((read = is.read(buf)) != -1) {
                baos.write(buf, 0, read);
            }
            byte[] data = baos.toByteArray();
            int offset = 0;
            byte[] pwdBytes = password.getBytes("ISO-8859-1");

            while (offset + 30 <= data.length) {
                // Local File Header Signature = 0x04034b50 ("PK\3\4")
                if (data[offset] != 0x50 || data[offset + 1] != 0x4B || data[offset + 2] != 0x03 || data[offset + 3] != 0x04) {
                    break;
                }

                int flags = (data[offset + 6] & 0xFF) | ((data[offset + 7] & 0xFF) << 8);
                boolean isEncrypted = (flags & 1) != 0;
                int method = (data[offset + 8] & 0xFF) | ((data[offset + 9] & 0xFF) << 8);
                int compSize = (data[offset + 18] & 0xFF) | ((data[offset + 19] & 0xFF) << 8) | ((data[offset + 20] & 0xFF) << 16) | ((data[offset + 21] & 0xFF) << 24);
                int uncompSize = (data[offset + 22] & 0xFF) | ((data[offset + 23] & 0xFF) << 8) | ((data[offset + 24] & 0xFF) << 16) | ((data[offset + 25] & 0xFF) << 24);
                int nameLen = (data[offset + 26] & 0xFF) | ((data[offset + 27] & 0xFF) << 8);
                int extraLen = (data[offset + 28] & 0xFF) | ((data[offset + 29] & 0xFF) << 8);

                String name = new String(data, offset + 30, nameLen, "ISO-8859-1");
                int dataStart = offset + 30 + nameLen + extraLen;

                if (compSize < 0 || dataStart + compSize > data.length) {
                    break;
                }

                byte[] rawPayload = new byte[compSize];
                System.arraycopy(data, dataStart, rawPayload, 0, compSize);

                if (isEncrypted) {
                    // Decrypt using ZipCrypto
                    int key0 = 0x12345678;
                    int key1 = 0x23456789;
                    int key2 = 0x34567890;

                    for (byte pb : pwdBytes) {
                        key0 = crc32(key0, pb);
                        key1 = (key1 + (key0 & 0xFF)) * 134775813 + 1;
                        key2 = crc32(key2, (byte) (key1 >>> 24));
                    }

                    byte[] decrypted = new byte[compSize];
                    for (int i = 0; i < compSize; i++) {
                        int temp = (key2 | 2) & 0xFFFF;
                        byte k = (byte) (((temp * (temp ^ 1)) >>> 8) & 0xFF);
                        byte c = (byte) (rawPayload[i] ^ k);
                        decrypted[i] = c;

                        key0 = crc32(key0, c);
                        key1 = (key1 + (key0 & 0xFF)) * 134775813 + 1;
                        key2 = crc32(key2, (byte) (key1 >>> 24));
                    }

                    // Strip 12-byte encryption header
                    int actualCompSize = compSize - 12;
                    if (actualCompSize > 0) {
                        byte[] compressedPayload = new byte[actualCompSize];
                        System.arraycopy(decrypted, 12, compressedPayload, 0, actualCompSize);
                        rawPayload = compressedPayload;
                    }
                }

                byte[] decompressed = null;
                if (method == 8) { // DEFLATED
                    try {
                        Inflater inflater = new Inflater(true);
                        inflater.setInput(rawPayload);
                        ByteArrayOutputStream outStream = new ByteArrayOutputStream();
                        byte[] dBuf = new byte[4096];
                        while (!inflater.finished()) {
                            int count = inflater.inflate(dBuf);
                            if (count <= 0 && inflater.needsInput()) break;
                            outStream.write(dBuf, 0, count);
                        }
                        inflater.end();
                        decompressed = outStream.toByteArray();
                    } catch (Throwable it) {
                        decompressed = rawPayload;
                    }
                } else { // STORED (0)
                    decompressed = rawPayload;
                }

                if (!name.endsWith("/")) {
                    String normName = name.startsWith("/") ? name : ("/" + name);
                    map.put(normName, decompressed);
                }

                offset = dataStart + compSize;
            }
        } catch (Throwable t) {
            System.err.println("[ZipCrypto] Extraction error: " + t.getMessage());
        }
        return map;
    }
}
