package com.crystalgraphics.harfbuzz;

/**
 * One glyph's colour painting, as HarfBuzz walks it: {@code COLR} (both versions), {@code SVG}, {@code CBDT} and
 * {@code sbix}, all as one list of operations in font units, y up.
 *
 * <pre>{@code
 * HBPaintList paint = font.paintGlyph(glyph, 0, 0xFF000000, null);
 * int[] ops = paint.ops();
 * for (int at = 0; at < ops.length; ) {
 *     switch (ops[at++]) {
 *         case HBPaintList.SOLID -> { boolean foreground = ops[at++] != 0; int argb = ops[at++]; }
 *         case HBPaintList.PUSH_CLIP_GLYPH -> { int clip = ops[at++]; float[] outline = font.drawGlyph(clip); }
 *         // ...
 *     }
 * }
 * }</pre>
 *
 * <p>Operands follow each code; a float operand is its {@link Float#intBitsToFloat raw bits}. A gradient's colour
 * line is {@code extend, count} then {@code offset(float), isForeground, argb} per stop, unsorted. Empty for a glyph
 * with neither paint, picture nor outline.</p>
 */
public final class HBPaintList {

    /** xx, yx, xy, yy, dx, dy (floats): applies until {@link #POP_TRANSFORM}. */
    public static final int PUSH_TRANSFORM = 0;
    public static final int POP_TRANSFORM = 1;
    /** glyph: clips to its outline ({@code HBFont.drawGlyph}) until {@link #POP_CLIP}. */
    public static final int PUSH_CLIP_GLYPH = 2;
    /** xMin, yMin, xMax, yMax (floats). */
    public static final int PUSH_CLIP_RECT = 3;
    public static final int POP_CLIP = 4;
    /** isForeground, argb: fills the clip. A foreground colour's alpha is the paint's own, its colour the text's. */
    public static final int SOLID = 5;
    /** x0, y0, x1, y1, x2, y2 (floats), then the colour line: OpenType's linear gradient, x2/y2 its rotation point. */
    public static final int LINEAR = 6;
    /** x0, y0, r0, x1, y1, r1 (floats), then the colour line. */
    public static final int RADIAL = 7;
    /** x, y, startAngle, endAngle (floats, radians counter-clockwise from +x), then the colour line. */
    public static final int SWEEP = 8;
    public static final int PUSH_GROUP = 9;
    /** mode: composites the group onto what is below it; {@code HB_PAINT_COMPOSITE_MODE_*}. */
    public static final int POP_GROUP = 10;
    /**
     * image index, width, height, format tag, slant (float), hasExtents, xBearing, yBearing, boxWidth, boxHeight.
     * The box is in font units; its height is negative.
     */
    public static final int IMAGE = 11;

    public static final int EXTEND_PAD = 0, EXTEND_REPEAT = 1, EXTEND_REFLECT = 2;
    public static final int FORMAT_PNG = tag('p', 'n', 'g', ' '), FORMAT_SVG = tag('s', 'v', 'g', ' '),
            FORMAT_BGRA = tag('B', 'G', 'R', 'A');

    private final int[] ops;
    private final byte[][] images;

    HBPaintList(int[] ops, byte[][] images) {
        this.ops = ops;
        this.images = images;
    }

    public int[] ops() {
        return ops;
    }

    /** The bytes an {@link #IMAGE} op's index names. */
    public byte[] image(int index) {
        return images[index];
    }

    public boolean isEmpty() {
        return ops.length == 0;
    }

    private static int tag(char a, char b, char c, char d) {
        return a << 24 | b << 16 | c << 8 | d;
    }
}
