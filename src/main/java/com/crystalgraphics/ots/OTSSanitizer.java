package com.crystalgraphics.ots;

import com.crystalgraphics.NativeLoader;

/**
 * OTS, the OpenType Sanitiser Chromium and Firefox run on every web font: parses a font and writes it again from what
 * it understood, so a malformed one is refused before FreeType or HarfBuzz reads it. Takes TTF, OTF, TTC, WOFF and
 * WOFF2; answers TTF, OTF or TTC.
 *
 * <pre>{@code
 * byte[] safe = OTSSanitizer.sanitize(downloaded, 128 << 20);   // throws, naming why, for a font it refuses
 * }</pre>
 *
 * <ul>
 *   <li>Tables it neither checks nor keeps are dropped: Graphite and AAT ({@code morx}, {@code kerx}) among them.</li>
 *   <li>{@code COLR}, {@code CBDT}, {@code sbix}, {@code SVG } and the layout and variation tables are kept as they
 *       are, for their readers to check.</li>
 *   <li>Any thread.</li>
 * </ul>
 */
public final class OTSSanitizer {

    private OTSSanitizer() {
    }

    /**
     * {@code font} sanitised, at most {@code maxBytes} long once decompressed.
     *
     * @throws IllegalArgumentException for a font OTS refuses, or one over the cap, with its reason
     */
    public static byte[] sanitize(byte[] font, int maxBytes) {
        if (font == null) throw new IllegalArgumentException("font must not be null");
        if (maxBytes <= 0) throw new IllegalArgumentException("maxBytes must be > 0, got: " + maxBytes);
        NativeLoader.ensureLoaded();
        String[] error = new String[1];
        byte[] safe = nSanitize(font, maxBytes, error);
        if (safe == null) throw new IllegalArgumentException("font refused: " + error[0]);
        return safe;
    }

    private static native byte[] nSanitize(byte[] font, int maxBytes, String[] error);
}
