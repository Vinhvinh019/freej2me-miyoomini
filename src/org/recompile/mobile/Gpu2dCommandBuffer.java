package org.recompile.mobile;

import java.awt.Color;
import java.awt.Font;
import java.awt.FontMetrics;
import java.awt.Graphics2D;
import java.awt.RenderingHints;
import java.awt.image.BufferedImage;
import java.awt.image.DataBuffer;
import java.awt.image.DataBufferInt;
import java.io.RandomAccessFile;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.MappedByteBuffer;
import java.nio.channels.FileChannel;
import java.util.LinkedHashMap;
import java.util.Map;
import java.util.concurrent.atomic.AtomicInteger;

/**
 * Modular Toggleable OpenGL ES 3.2 2D Command Buffer (Level 3B).
 * Controlled via Settings -> "Tang toc 2D (GPU)" (CMD 0x16) or FREEJ2ME_2D_GPU=1.
 * Default OFF for 100% compatibility; when ON, records 2D screen drawing ops into
 * double-buffered POSIX shared memory (/dev/shm/freej2me_cmd_<pid>) for GPU batching.
 */
public final class Gpu2dCommandBuffer {
    public static final byte CMD_CLIP          = 1;
    public static final byte CMD_FILL_RECT     = 2;
    public static final byte CMD_DRAW_LINE     = 3;
    public static final byte CMD_FILL_TRIANGLE = 4;
    public static final byte CMD_UPLOAD_TEX    = 5;
    public static final byte CMD_DRAW_REGION   = 6;
    public static final byte CMD_DELETE_TEX    = 7;

    private static final int SHM_SLOT_BYTES  = 2 * 1024 * 1024;
    private static final int SHM_TOTAL_BYTES = SHM_SLOT_BYTES * 2;
    private static final int MAX_CMD_BYTES   = SHM_SLOT_BYTES - 16;

    public static volatile boolean enabled = !"0".equals(System.getenv("FREEJ2ME_2D_GPU"));
    private static volatile boolean initialized = false;
    private static volatile boolean available = false;

    private static RandomAccessFile shmRaf = null;
    private static MappedByteBuffer shmBuf = null;
    private static int activeSlot = 0;

    // Staging buffer in RAM so recording is thread-safe and fast, then bulk-copied to SHM slot on flush
    private static ByteBuffer cmdBuf = ByteBuffer.allocate(256 * 1024).order(ByteOrder.LITTLE_ENDIAN);
    private static int cmdCount = 0;
    private static boolean frameAborted = false;
    private static volatile long last3dUseMs = 0;

    private static final AtomicInteger nextTexId = new AtomicInteger(1);

    // Lightweight LRU cache for GPU-uploaded HUD strings (avoids re-rasterizing static text every frame)
    private static final class TextTexEntry {
        final int texId;
        final int w;
        final int h;
        final int ascent;
        boolean uploaded;
        final int[] pixels;
        TextTexEntry(int texId, int w, int h, int ascent, int[] pixels) {
            this.texId = texId;
            this.w = w;
            this.h = h;
            this.ascent = ascent;
            this.pixels = pixels;
            this.uploaded = false;
        }
    }

    private static final LinkedHashMap<String, TextTexEntry> textCache =
        new LinkedHashMap<String, TextTexEntry>(128, 0.75f, true) {
            @Override
            protected boolean removeEldestEntry(Map.Entry<String, TextTexEntry> eldest) {
                if (size() > 160) {
                    recordDeleteTex(eldest.getValue().texId);
                    return true;
                }
                return false;
            }
        };

    public static void setEnabled(boolean on) {
        enabled = on;
        if (on) {
            ensureInit();
            resetFrame();
        }
        System.err.println("[GLES2D] 2D GPU Batch Renderer (3B): " + (on ? "ENABLED" : "DISABLED") + " (shm=" + available + ")");
    }

    public static void notify3DUsed() {
        last3dUseMs = System.currentTimeMillis();
        frameAborted = true;
    }

    public static boolean isActiveFor(BufferedImage targetCanvas) {
        if (!enabled || targetCanvas == null) return false;
        if (System.currentTimeMillis() - last3dUseMs < 1000) return false;
        ensureInit();
        if (!available) return false;
        MobilePlatform ap = Mobile.getActivePlatform();
        return (ap != null && ap.getLCD() == targetCanvas);
    }

    private static synchronized void ensureInit() {
        if (initialized) return;
        initialized = true;
        String path = System.getenv("FREEJ2ME_CMD_SHM_PATH");
        if (path == null || path.isEmpty()) {
            available = false;
            return;
        }
        try {
            shmRaf = new RandomAccessFile(path, "rw");
            shmBuf = shmRaf.getChannel().map(FileChannel.MapMode.READ_WRITE, 0, SHM_TOTAL_BYTES);
            shmBuf.order(ByteOrder.LITTLE_ENDIAN);
            available = true;
            System.err.println("[GLES2D] Attached to 2D command buffer SHM: " + path);
        } catch (Throwable t) {
            System.err.println("[GLES2D] Failed to map command buffer SHM: " + t.getMessage());
            available = false;
        }
    }

    private static void ensureCapacity(int extra) {
        if (cmdBuf.position() + extra <= cmdBuf.capacity()) return;
        int newCap = Math.min(MAX_CMD_BYTES, Math.max(cmdBuf.capacity() * 2, cmdBuf.position() + extra + 4096));
        if (cmdBuf.position() + extra > newCap) {
            frameAborted = true;
            return;
        }
        ByteBuffer bigger = ByteBuffer.allocate(newCap).order(ByteOrder.LITTLE_ENDIAN);
        cmdBuf.flip();
        bigger.put(cmdBuf);
        cmdBuf = bigger;
    }

    public static synchronized void resetFrame() {
        cmdBuf.clear();
        cmdCount = 0;
        frameAborted = false;
    }

    public static synchronized boolean hasPendingFrame() {
        return enabled && available && !frameAborted && cmdCount > 0 && cmdBuf.position() > 0;
    }

    // Content hash of the staged frame (used by auto content-rate pacing).
    public static synchronized int pendingCrc() {
        java.util.zip.CRC32 crc = new java.util.zip.CRC32();
        crc.update(cmdBuf.array(), 0, cmdBuf.position());
        return (int) crc.getValue();
    }

    // Writes staged command stream into SHM slot and returns slot index (0 or 1), or -1 if fallback needed.
    public static synchronized int commitToShm() {
        if (!hasPendingFrame()) {
            resetFrame();
            return -1;
        }
        int len = cmdBuf.position();
        if (len <= 0 || len > MAX_CMD_BYTES) {
            resetFrame();
            return -1;
        }
        int slot = (activeSlot ^= 1);
        int base = slot * SHM_SLOT_BYTES;
        shmBuf.position(base);
        shmBuf.putInt(len);
        shmBuf.put(cmdBuf.array(), 0, len);
        resetFrame();
        return slot;
    }

    public static synchronized void recordClip(int x, int y, int w, int h) {
        if (frameAborted) return;
        ensureCapacity(9);
        if (frameAborted) return;
        cmdBuf.put(CMD_CLIP);
        cmdBuf.putShort((short) x);
        cmdBuf.putShort((short) y);
        cmdBuf.putShort((short) w);
        cmdBuf.putShort((short) h);
        cmdCount++;
    }

    public static synchronized void recordFillRect(int x, int y, int w, int h, int argb) {
        if (frameAborted || w <= 0 || h <= 0) return;
        ensureCapacity(13);
        if (frameAborted) return;
        cmdBuf.put(CMD_FILL_RECT);
        cmdBuf.putShort((short) x);
        cmdBuf.putShort((short) y);
        cmdBuf.putShort((short) w);
        cmdBuf.putShort((short) h);
        cmdBuf.putInt(argb);
        cmdCount++;
    }

    public static synchronized void recordDrawLine(int x1, int y1, int x2, int y2, int argb) {
        if (frameAborted) return;
        ensureCapacity(13);
        if (frameAborted) return;
        cmdBuf.put(CMD_DRAW_LINE);
        cmdBuf.putShort((short) x1);
        cmdBuf.putShort((short) y1);
        cmdBuf.putShort((short) x2);
        cmdBuf.putShort((short) y2);
        cmdBuf.putInt(argb);
        cmdCount++;
    }

    public static synchronized void recordFillTriangle(int x1, int y1, int x2, int y2, int x3, int y3, int argb) {
        if (frameAborted) return;
        ensureCapacity(17);
        if (frameAborted) return;
        cmdBuf.put(CMD_FILL_TRIANGLE);
        cmdBuf.putShort((short) x1);
        cmdBuf.putShort((short) y1);
        cmdBuf.putShort((short) x2);
        cmdBuf.putShort((short) y2);
        cmdBuf.putShort((short) x3);
        cmdBuf.putShort((short) y3);
        cmdBuf.putInt(argb);
        cmdCount++;
    }

    public static synchronized void recordDeleteTex(int texId) {
        if (!available || texId <= 0) return;
        ensureCapacity(5);
        if (frameAborted) return;
        cmdBuf.put(CMD_DELETE_TEX);
        cmdBuf.putInt(texId);
    }

    private static void emitUploadTex(int texId, int w, int h, int[] pixels) {
        int byteSize = w * h * 4;
        ensureCapacity(9 + byteSize);
        if (frameAborted) return;
        cmdBuf.put(CMD_UPLOAD_TEX);
        cmdBuf.putInt(texId);
        cmdBuf.putShort((short) w);
        cmdBuf.putShort((short) h);
        // Bulk little-endian int[] write
        cmdBuf.asIntBuffer().put(pixels, 0, w * h);
        cmdBuf.position(cmdBuf.position() + byteSize);
    }

    private static int ensureImageUploaded(PlatformImage img) {
        if (img == null || img.getCanvas() == null) return 0;
        BufferedImage bi = img.getCanvas();
        int w = bi.getWidth();
        int h = bi.getHeight();
        if (w <= 0 || h <= 0) return 0;

        if (img.gpuTexId == 0) {
            img.gpuTexId = nextTexId.getAndIncrement();
            img.gpuTexDirty = true;
        }
        if (img.gpuTexDirty) {
            int[] pixels;
            DataBuffer db = bi.getRaster().getDataBuffer();
            if (db instanceof DataBufferInt) {
                pixels = ((DataBufferInt) db).getData();
            } else {
                pixels = bi.getRGB(0, 0, w, h, null, 0, w);
            }
            emitUploadTex(img.gpuTexId, w, h, pixels);
            img.gpuTexDirty = false;
        }
        return img.gpuTexId;
    }

    public static synchronized void recordDrawRegion(PlatformImage img, int sx, int sy, int sw, int sh,
                                                     int transform, int dx, int dy) {
        if (frameAborted || img == null || sw <= 0 || sh <= 0) return;
        int texId = ensureImageUploaded(img);
        if (texId == 0 || frameAborted) return;
        ensureCapacity(19);
        if (frameAborted) return;
        cmdBuf.put(CMD_DRAW_REGION);
        cmdBuf.putInt(texId);
        cmdBuf.putShort((short) sx);
        cmdBuf.putShort((short) sy);
        cmdBuf.putShort((short) sw);
        cmdBuf.putShort((short) sh);
        cmdBuf.putShort((short) dx);
        cmdBuf.putShort((short) dy);
        cmdBuf.putShort((short) transform);
        cmdCount++;
    }

    public static synchronized void recordDrawString(String str, int x, int y, Font font, int argb) {
        if (frameAborted || str == null || str.isEmpty() || font == null) return;
        String key = font.getName() + ":" + font.getStyle() + ":" + font.getSize() + ":" + argb + ":" + str;
        TextTexEntry entry = textCache.get(key);
        if (entry == null) {
            BufferedImage tmp = new BufferedImage(1, 1, BufferedImage.TYPE_INT_ARGB);
            Graphics2D gTmp = tmp.createGraphics();
            gTmp.setFont(font);
            FontMetrics fm = gTmp.getFontMetrics();
            int tw = Math.max(1, fm.stringWidth(str) + 2);
            int th = Math.max(1, fm.getHeight() + 2);
            int ascent = fm.getAscent();
            gTmp.dispose();

            BufferedImage bi = new BufferedImage(tw, th, BufferedImage.TYPE_INT_ARGB);
            Graphics2D g = bi.createGraphics();
            g.setFont(font);
            g.setColor(new Color(argb, true));
            g.setRenderingHint(RenderingHints.KEY_TEXT_ANTIALIASING, RenderingHints.VALUE_TEXT_ANTIALIAS_OFF);
            g.drawString(str, 0, ascent);
            g.dispose();

            int[] px = ((DataBufferInt) bi.getRaster().getDataBuffer()).getData();
            entry = new TextTexEntry(nextTexId.getAndIncrement(), tw, th, ascent, px);
            textCache.put(key, entry);
        }
        if (!entry.uploaded) {
            emitUploadTex(entry.texId, entry.w, entry.h, entry.pixels);
            entry.uploaded = true;
        }
        if (frameAborted) return;
        ensureCapacity(19);
        if (frameAborted) return;
        cmdBuf.put(CMD_DRAW_REGION);
        cmdBuf.putInt(entry.texId);
        cmdBuf.putShort((short) 0);
        cmdBuf.putShort((short) 0);
        cmdBuf.putShort((short) entry.w);
        cmdBuf.putShort((short) entry.h);
        cmdBuf.putShort((short) x);
        cmdBuf.putShort((short) (y - entry.ascent));
        cmdBuf.putShort((short) 0);
        cmdCount++;
    }
}
