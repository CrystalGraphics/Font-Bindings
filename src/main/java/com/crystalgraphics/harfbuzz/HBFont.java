package com.crystalgraphics.harfbuzz;

import com.crystalgraphics.NativeLoader;
import com.crystalgraphics.NativeReachability;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;

/**
 * HarfBuzz font object. Wraps a native hb_font_t pointer.
 * Created from an FT_Face via {@link com.crystalgraphics.text.FreeTypeHarfBuzzIntegration}
 * or directly from a font file.
 * Must be explicitly destroyed via {@link #destroy()}.
 */
public final class HBFont {

    private long nativePtr;

    public HBFont(long nativePtr) {
        this.nativePtr = nativePtr;
    }

    public static HBFont createFromFile(String filePath, int faceIndex) {
        NativeLoader.ensureLoaded();
        long ptr = nCreateFromFile(filePath, faceIndex);
        if (ptr == 0) {
            throw new RuntimeException("Failed to create HarfBuzz font from: " + filePath);
        }
        return new HBFont(ptr);
    }

    public static HBFont createFromFile(String filePath) {
        return createFromFile(filePath, 0);
    }

    public static HBFont createFromMemory(byte[] data, int faceIndex) {
        NativeLoader.ensureLoaded();
        if (data == null || data.length == 0) {
            throw new IllegalArgumentException("data must not be null or empty");
        }
        long ptr = nCreateFromMemory(data, data.length, faceIndex);
        if (ptr == 0) {
            throw new RuntimeException("Failed to create HarfBuzz font from memory ("
                    + data.length + " bytes)");
        }
        return new HBFont(ptr);
    }

    public static HBFont createFromMemory(byte[] data) {
        return createFromMemory(data, 0);
    }

    public static HBFont createFromStream(InputStream stream, int faceIndex) throws IOException {
        if (stream == null) {
            throw new IllegalArgumentException("stream must not be null");
        }
        byte[] data = readAllBytes(stream);
        return createFromMemory(data, faceIndex);
    }

    public static HBFont createFromStream(InputStream stream) throws IOException {
        return createFromStream(stream, 0);
    }

    public void setScale(int xScale, int yScale) {
        checkNotDestroyed();
        nSetScale(nativePtr, xScale, yScale);
    }

    public int[] getScale() {
        checkNotDestroyed();
        return nGetScale(nativePtr);
    }

    public void setPpem(int xPpem, int yPpem) {
        checkNotDestroyed();
        nSetPpem(nativePtr, xPpem, yPpem);
    }

    public int[] getPpem() {
        checkNotDestroyed();
        return nGetPpem(nativePtr);
    }

    public void setVariations(String[] axisTags, float[] values) {
        checkNotDestroyed();
        if (axisTags == null || values == null) {
            throw new IllegalArgumentException("axisTags and values must not be null");
        }
        if (axisTags.length != values.length) {
            throw new IllegalArgumentException("axisTags and values length must match");
        }
        if (axisTags.length == 0) {
            return;
        }
        try {
            nSetVariations(nativePtr, axisTags, values);
        } catch (UnsatisfiedLinkError e) {
            throw new UnsupportedOperationException("Variable-font shaping requires updated native bindings", e);
        }
    }

    // ── Colour glyphs ──────────────────────────────────────────────────────────
    //
    // HarfBuzz is built without locks (HB_NO_MT), so every call below holds one, whatever the font. Painting reads
    // HarfBuzz's own font functions: a font made from a file or memory, not one wrapped around an FT_Face.

    private static final Object COLOUR_LOCK = new Object();

    /** Bits of {@link #colourFormats}. */
    public static final int LAYERS = 1, PAINT = 2, PNG = 4, SVG = 8;

    /**
     * How {@code glyph} paints, in the units of {@link #setScale} (set it to {@link #upem} for font units). A stored
     * picture is chosen for {@link #setPpem}: set it to the pixel size drawn at.
     *
     * <pre>{@code
     * HBFont font = HBFont.createFromFile("NotoColorEmoji.ttf", 0);
     * font.setScale(font.upem(), font.upem());
     * font.setPpem(32, 32);
     * HBPaintList paint = font.paintGlyph(font.nominalGlyph(0x1F600), 0, 0xFF000000, null);
     * }</pre>
     *
     * @param palette    the CPAL palette; one the font lacks reads palette 0
     * @param foreground ARGB the font's foreground colour stands for
     * @param overrides  palette entries to replace, as index then ARGB pairs, or null
     */
    public HBPaintList paintGlyph(int glyph, int palette, int foreground, int[] overrides) {
        checkNotDestroyed();
        try {
            synchronized (COLOUR_LOCK) {
                Object[] parts = nPaintGlyph(nativePtr, glyph, palette, foreground, overrides);
                byte[][] images = new byte[parts.length - 1][];
                for (int i = 0; i < images.length; i++) images[i] = (byte[]) parts[i + 1];
                return new HBPaintList((int[]) parts[0], images);
            }
        } finally {
            NativeReachability.fence(this);
        }
    }

    /**
     * {@code glyph}'s outline as segments: {@code 0 x y} move, {@code 1 x y} line, {@code 2 cx cy x y} quadratic,
     * {@code 3 c1x c1y c2x c2y x y} cubic, {@code 4} close; y up.
     */
    public float[] drawGlyph(int glyph) {
        checkNotDestroyed();
        try {
            synchronized (COLOUR_LOCK) {
                return nDrawGlyph(nativePtr, glyph);
            }
        } finally {
            NativeReachability.fence(this);
        }
    }

    /** Writes x bearing, y bearing, width and height (negative, the box grows down); false for no extents. */
    public boolean glyphExtents(int glyph, int[] out) {
        checkNotDestroyed();
        try {
            synchronized (COLOUR_LOCK) {
                return nGlyphExtents(nativePtr, glyph, out);
            }
        } finally {
            NativeReachability.fence(this);
        }
    }

    public int glyphAdvance(int glyph) {
        checkNotDestroyed();
        try {
            synchronized (COLOUR_LOCK) {
                return nGlyphAdvance(nativePtr, glyph);
            }
        } finally {
            NativeReachability.fence(this);
        }
    }

    /** The glyph the cmap gives {@code codepoint}, or 0. */
    public int nominalGlyph(int codepoint) {
        checkNotDestroyed();
        try {
            synchronized (COLOUR_LOCK) {
                return nNominalGlyph(nativePtr, codepoint);
            }
        } finally {
            NativeReachability.fence(this);
        }
    }

    /** Writes ascender, descender (negative) and line gap; false where the font states none. */
    public boolean horizontalExtents(int[] out) {
        checkNotDestroyed();
        try {
            synchronized (COLOUR_LOCK) {
                return nHExtents(nativePtr, out);
            }
        } finally {
            NativeReachability.fence(this);
        }
    }

    public int upem() {
        return faceInfo()[0];
    }

    public int glyphCount() {
        return faceInfo()[1];
    }

    /** Which colour tables the face has: {@link #LAYERS}, {@link #PAINT}, {@link #PNG}, {@link #SVG}. */
    public int colourFormats() {
        return faceInfo()[2];
    }

    private int[] faceInfo() {
        checkNotDestroyed();
        try {
            synchronized (COLOUR_LOCK) {
                return nFaceInfo(nativePtr);
            }
        } finally {
            NativeReachability.fence(this);
        }
    }

    /**
     * Every CPAL palette: {@code {count, coloursEach, flags × count, ARGB × count × coloursEach}}; flags are
     * {@code 1} usable on a light background, {@code 2} on a dark one.
     */
    public int[] palettes() {
        checkNotDestroyed();
        try {
            synchronized (COLOUR_LOCK) {
                return nPalettes(nativePtr);
            }
        } finally {
            NativeReachability.fence(this);
        }
    }

    public long getNativePtr() {
        return nativePtr;
    }

    public void destroy() {
        if (nativePtr != 0) {
            nDestroy(nativePtr);
            nativePtr = 0;
        }
    }

    public boolean isDestroyed() {
        return nativePtr == 0;
    }

    @Override
    @SuppressWarnings("deprecation")
    protected void finalize() throws Throwable {
        try {
            if (nativePtr != 0) {
                System.err.println("[CrystalGraphics] WARNING: HBFont was not destroyed! "
                    + "Call destroy() explicitly to avoid native memory leaks.");
                nDestroy(nativePtr);
                nativePtr = 0;
            }
        } finally {
            super.finalize();
        }
    }

    private void checkNotDestroyed() {
        if (nativePtr == 0) {
            throw new IllegalStateException("HBFont has been destroyed");
        }
    }

    private static native Object[] nPaintGlyph(long fontPtr, int glyph, int palette, int foreground, int[] overrides);
    private static native float[] nDrawGlyph(long fontPtr, int glyph);
    private static native boolean nGlyphExtents(long fontPtr, int glyph, int[] out);
    private static native int nGlyphAdvance(long fontPtr, int glyph);
    private static native int nNominalGlyph(long fontPtr, int codepoint);
    private static native boolean nHExtents(long fontPtr, int[] out);
    private static native int[] nFaceInfo(long fontPtr);
    private static native int[] nPalettes(long fontPtr);
    private static native long nCreateFromFile(String filePath, int faceIndex);
    private static native long nCreateFromMemory(byte[] data, int dataLen, int faceIndex);
    private static native void nDestroy(long fontPtr);
    private static native void nSetScale(long fontPtr, int xScale, int yScale);
    private static native int[] nGetScale(long fontPtr);
    private static native void nSetPpem(long fontPtr, int xPpem, int yPpem);
    private static native int[] nGetPpem(long fontPtr);
    private static native void nSetVariations(long fontPtr, String[] axisTags, float[] values);

    private static byte[] readAllBytes(InputStream stream) throws IOException {
        ByteArrayOutputStream bos = new ByteArrayOutputStream();
        byte[] buf = new byte[8192];
        int n;
        while ((n = stream.read(buf)) != -1) {
            bos.write(buf, 0, n);
        }
        return bos.toByteArray();
    }
}
