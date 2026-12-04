// Colour glyphs: HarfBuzz's paint and draw callbacks recorded into plain arrays Java reads off the render thread.
// The op codes and their operands are HBPaintList's; keep the two together.
#include "headers.h"
#include <hb-ot.h>
#include <cstring>
#include <vector>

namespace {

enum Op {
    PUSH_TRANSFORM = 0, POP_TRANSFORM, PUSH_CLIP_GLYPH, PUSH_CLIP_RECT, POP_CLIP, SOLID,
    LINEAR, RADIAL, SWEEP, PUSH_GROUP, POP_GROUP, IMAGE
};

struct Recording {
    std::vector<jint> ops;
    std::vector<std::vector<char> > images;
    // Palette entries CSS replaced: index, ARGB pairs
    const jint *overrides;
    jsize overrideCount;

    void put(jint v) { ops.push_back(v); }
    void put(float v) { jint bits; memcpy(&bits, &v, 4); ops.push_back(bits); }
};

jint argbOf(hb_color_t c) {
    return (jint)((hb_color_get_alpha(c) << 24) | (hb_color_get_red(c) << 16)
                  | (hb_color_get_green(c) << 8) | hb_color_get_blue(c));
}

Recording *rec(void *data) { return static_cast<Recording *>(data); }

void pushTransform(hb_paint_funcs_t *, void *d, float xx, float yx, float xy, float yy, float dx, float dy, void *) {
    Recording *r = rec(d);
    r->put((jint)PUSH_TRANSFORM);
    r->put(xx); r->put(yx); r->put(xy); r->put(yy); r->put(dx); r->put(dy);
}
void popTransform(hb_paint_funcs_t *, void *d, void *) { rec(d)->put((jint)POP_TRANSFORM); }
void pushClipGlyph(hb_paint_funcs_t *, void *d, hb_codepoint_t glyph, hb_font_t *, void *) {
    rec(d)->put((jint)PUSH_CLIP_GLYPH);
    rec(d)->put((jint)glyph);
}
void pushClipRect(hb_paint_funcs_t *, void *d, float x0, float y0, float x1, float y1, void *) {
    Recording *r = rec(d);
    r->put((jint)PUSH_CLIP_RECT);
    r->put(x0); r->put(y0); r->put(x1); r->put(y1);
}
void popClip(hb_paint_funcs_t *, void *d, void *) { rec(d)->put((jint)POP_CLIP); }

void solid(hb_paint_funcs_t *, void *d, hb_bool_t foreground, hb_color_t color, void *) {
    Recording *r = rec(d);
    r->put((jint)SOLID);
    r->put((jint)(foreground ? 1 : 0));
    r->put(argbOf(color));
}

void colorLine(Recording *r, hb_color_line_t *line) {
    r->put((jint)hb_color_line_get_extend(line));
    unsigned int total = hb_color_line_get_color_stops(line, 0, NULL, NULL);
    std::vector<hb_color_stop_t> stops(total);
    unsigned int count = total;
    if (total > 0) hb_color_line_get_color_stops(line, 0, &count, &stops[0]);
    r->put((jint)count);
    for (unsigned int i = 0; i < count; i++) {
        r->put(stops[i].offset);
        r->put((jint)(stops[i].is_foreground ? 1 : 0));
        r->put(argbOf(stops[i].color));
    }
}

void linear(hb_paint_funcs_t *, void *d, hb_color_line_t *line, float x0, float y0, float x1, float y1,
            float x2, float y2, void *) {
    Recording *r = rec(d);
    r->put((jint)LINEAR);
    r->put(x0); r->put(y0); r->put(x1); r->put(y1); r->put(x2); r->put(y2);
    colorLine(r, line);
}
void radial(hb_paint_funcs_t *, void *d, hb_color_line_t *line, float x0, float y0, float r0,
            float x1, float y1, float r1, void *) {
    Recording *r = rec(d);
    r->put((jint)RADIAL);
    r->put(x0); r->put(y0); r->put(r0); r->put(x1); r->put(y1); r->put(r1);
    colorLine(r, line);
}
void sweep(hb_paint_funcs_t *, void *d, hb_color_line_t *line, float x, float y, float start, float end, void *) {
    Recording *r = rec(d);
    r->put((jint)SWEEP);
    r->put(x); r->put(y); r->put(start); r->put(end);
    colorLine(r, line);
}
void pushGroup(hb_paint_funcs_t *, void *d, void *) { rec(d)->put((jint)PUSH_GROUP); }
void popGroup(hb_paint_funcs_t *, void *d, hb_paint_composite_mode_t mode, void *) {
    rec(d)->put((jint)POP_GROUP);
    rec(d)->put((jint)mode);
}

hb_bool_t image(hb_paint_funcs_t *, void *d, hb_blob_t *blob, unsigned int width, unsigned int height,
                hb_tag_t format, float slant, hb_glyph_extents_t *extents, void *) {
    Recording *r = rec(d);
    unsigned int length = 0;
    const char *data = hb_blob_get_data(blob, &length);
    if (length == 0) return 0;
    r->put((jint)IMAGE);
    r->put((jint)r->images.size());
    r->put((jint)width);
    r->put((jint)height);
    r->put((jint)format);
    r->put(slant);
    r->put((jint)(extents != NULL ? 1 : 0));
    r->put((jint)(extents != NULL ? extents->x_bearing : 0));
    r->put((jint)(extents != NULL ? extents->y_bearing : 0));
    r->put((jint)(extents != NULL ? extents->width : 0));
    r->put((jint)(extents != NULL ? extents->height : 0));
    r->images.push_back(std::vector<char>(data, data + length));
    return 1;
}

hb_bool_t paletteColor(hb_paint_funcs_t *, void *d, unsigned int index, hb_color_t *color, void *) {
    Recording *r = rec(d);
    for (jsize i = 0; i + 1 < r->overrideCount; i += 2) {
        if ((unsigned int)r->overrides[i] != index) continue;
        unsigned int argb = (unsigned int)r->overrides[i + 1];
        *color = HB_COLOR(argb & 0xFF, (argb >> 8) & 0xFF, (argb >> 16) & 0xFF, argb >> 24);
        return 1;
    }
    return 0;
}

// Namespace-scope pointers, not function statics (no __cxa_guard on every target); callers hold one lock
hb_paint_funcs_t *paintFuncs = NULL;
hb_draw_funcs_t *drawFuncs = NULL;

hb_paint_funcs_t *paintCallbacks() {
    if (paintFuncs != NULL) return paintFuncs;
    hb_paint_funcs_t *f = hb_paint_funcs_create();
    hb_paint_funcs_set_push_transform_func(f, pushTransform, NULL, NULL);
    hb_paint_funcs_set_pop_transform_func(f, popTransform, NULL, NULL);
    hb_paint_funcs_set_push_clip_glyph_func(f, pushClipGlyph, NULL, NULL);
    hb_paint_funcs_set_push_clip_rectangle_func(f, pushClipRect, NULL, NULL);
    hb_paint_funcs_set_pop_clip_func(f, popClip, NULL, NULL);
    hb_paint_funcs_set_color_func(f, solid, NULL, NULL);
    hb_paint_funcs_set_image_func(f, image, NULL, NULL);
    hb_paint_funcs_set_linear_gradient_func(f, linear, NULL, NULL);
    hb_paint_funcs_set_radial_gradient_func(f, radial, NULL, NULL);
    hb_paint_funcs_set_sweep_gradient_func(f, sweep, NULL, NULL);
    hb_paint_funcs_set_push_group_func(f, pushGroup, NULL, NULL);
    hb_paint_funcs_set_pop_group_func(f, popGroup, NULL, NULL);
    hb_paint_funcs_set_custom_palette_color_func(f, paletteColor, NULL, NULL);
    hb_paint_funcs_make_immutable(f);
    paintFuncs = f;
    return f;
}

enum Segment { MOVE = 0, LINE, QUAD, CUBIC, CLOSE };

std::vector<jfloat> *path(void *data) { return static_cast<std::vector<jfloat> *>(data); }

void moveTo(hb_draw_funcs_t *, void *d, hb_draw_state_t *, float x, float y, void *) {
    std::vector<jfloat> *p = path(d);
    p->push_back((jfloat)MOVE); p->push_back(x); p->push_back(y);
}
void lineTo(hb_draw_funcs_t *, void *d, hb_draw_state_t *, float x, float y, void *) {
    std::vector<jfloat> *p = path(d);
    p->push_back((jfloat)LINE); p->push_back(x); p->push_back(y);
}
void quadTo(hb_draw_funcs_t *, void *d, hb_draw_state_t *, float cx, float cy, float x, float y, void *) {
    std::vector<jfloat> *p = path(d);
    p->push_back((jfloat)QUAD); p->push_back(cx); p->push_back(cy); p->push_back(x); p->push_back(y);
}
void cubicTo(hb_draw_funcs_t *, void *d, hb_draw_state_t *, float ax, float ay, float bx, float by,
             float x, float y, void *) {
    std::vector<jfloat> *p = path(d);
    p->push_back((jfloat)CUBIC);
    p->push_back(ax); p->push_back(ay); p->push_back(bx); p->push_back(by); p->push_back(x); p->push_back(y);
}
void closePath(hb_draw_funcs_t *, void *d, hb_draw_state_t *, void *) { path(d)->push_back((jfloat)CLOSE); }

hb_draw_funcs_t *drawCallbacks() {
    if (drawFuncs != NULL) return drawFuncs;
    hb_draw_funcs_t *f = hb_draw_funcs_create();
    hb_draw_funcs_set_move_to_func(f, moveTo, NULL, NULL);
    hb_draw_funcs_set_line_to_func(f, lineTo, NULL, NULL);
    hb_draw_funcs_set_quadratic_to_func(f, quadTo, NULL, NULL);
    hb_draw_funcs_set_cubic_to_func(f, cubicTo, NULL, NULL);
    hb_draw_funcs_set_close_path_func(f, closePath, NULL, NULL);
    hb_draw_funcs_make_immutable(f);
    drawFuncs = f;
    return f;
}

hb_font_t *fontOf(jlong ptr) { return (hb_font_t *)(intptr_t)ptr; }

}  // namespace

extern "C" {

// {int[] ops, byte[] image0, byte[] image1, ...}
JNIEXPORT jobjectArray JNICALL Java_com_crystalgraphics_harfbuzz_HBFont_nPaintGlyph
  (JNIEnv *env, jclass, jlong fontPtr, jint glyph, jint palette, jint foreground, jintArray jOverrides) {
    Recording r;
    r.overrides = NULL;
    r.overrideCount = 0;
    std::vector<jint> overrides;
    if (jOverrides != NULL && env->GetArrayLength(jOverrides) > 0) {
        overrides.resize(env->GetArrayLength(jOverrides));
        env->GetIntArrayRegion(jOverrides, 0, (jsize)overrides.size(), &overrides[0]);
        r.overrides = &overrides[0];
        r.overrideCount = (jsize)overrides.size();
    }
    unsigned int fg = (unsigned int)foreground;
    hb_font_paint_glyph(fontOf(fontPtr), (hb_codepoint_t)glyph, paintCallbacks(), &r, (unsigned int)palette,
                        HB_COLOR(fg & 0xFF, (fg >> 8) & 0xFF, (fg >> 16) & 0xFF, fg >> 24));

    jclass objectClass = env->FindClass("java/lang/Object");
    jobjectArray result = env->NewObjectArray((jsize)(1 + r.images.size()), objectClass, NULL);
    env->DeleteLocalRef(objectClass);
    if (result == NULL) return NULL;
    jintArray ops = env->NewIntArray((jsize)r.ops.size());
    if (ops == NULL) return NULL;
    if (!r.ops.empty()) env->SetIntArrayRegion(ops, 0, (jsize)r.ops.size(), &r.ops[0]);
    env->SetObjectArrayElement(result, 0, ops);
    env->DeleteLocalRef(ops);
    for (size_t i = 0; i < r.images.size(); i++) {
        jbyteArray bytes = env->NewByteArray((jsize)r.images[i].size());
        if (bytes == NULL) return NULL;
        env->SetByteArrayRegion(bytes, 0, (jsize)r.images[i].size(), (const jbyte *)&r.images[i][0]);
        env->SetObjectArrayElement(result, (jsize)(i + 1), bytes);
        env->DeleteLocalRef(bytes);
    }
    return result;
}

JNIEXPORT jfloatArray JNICALL Java_com_crystalgraphics_harfbuzz_HBFont_nDrawGlyph
  (JNIEnv *env, jclass, jlong fontPtr, jint glyph) {
    std::vector<jfloat> segments;
    hb_font_draw_glyph(fontOf(fontPtr), (hb_codepoint_t)glyph, drawCallbacks(), &segments);
    jfloatArray result = env->NewFloatArray((jsize)segments.size());
    if (result != NULL && !segments.empty()) {
        env->SetFloatArrayRegion(result, 0, (jsize)segments.size(), &segments[0]);
    }
    return result;
}

// xBearing, yBearing, width, height (height negative: the box grows downward)
JNIEXPORT jboolean JNICALL Java_com_crystalgraphics_harfbuzz_HBFont_nGlyphExtents
  (JNIEnv *env, jclass, jlong fontPtr, jint glyph, jintArray out) {
    hb_glyph_extents_t e;
    if (!hb_font_get_glyph_extents(fontOf(fontPtr), (hb_codepoint_t)glyph, &e)) return JNI_FALSE;
    jint v[4] = { e.x_bearing, e.y_bearing, e.width, e.height };
    env->SetIntArrayRegion(out, 0, 4, v);
    return JNI_TRUE;
}

JNIEXPORT jint JNICALL Java_com_crystalgraphics_harfbuzz_HBFont_nGlyphAdvance
  (JNIEnv *, jclass, jlong fontPtr, jint glyph) {
    return hb_font_get_glyph_h_advance(fontOf(fontPtr), (hb_codepoint_t)glyph);
}

JNIEXPORT jint JNICALL Java_com_crystalgraphics_harfbuzz_HBFont_nNominalGlyph
  (JNIEnv *, jclass, jlong fontPtr, jint codepoint) {
    hb_codepoint_t glyph = 0;
    hb_font_get_nominal_glyph(fontOf(fontPtr), (hb_codepoint_t)codepoint, &glyph);
    return (jint)glyph;
}

// ascender, descender (negative), line gap
JNIEXPORT jboolean JNICALL Java_com_crystalgraphics_harfbuzz_HBFont_nHExtents
  (JNIEnv *env, jclass, jlong fontPtr, jintArray out) {
    hb_font_extents_t e;
    hb_bool_t found = hb_font_get_h_extents(fontOf(fontPtr), &e);
    jint v[3] = { e.ascender, e.descender, e.line_gap };
    env->SetIntArrayRegion(out, 0, 3, v);
    return found ? JNI_TRUE : JNI_FALSE;
}

// upem, glyph count, then 1 per colour format present: 1 layers, 2 paint, 4 png, 8 svg
JNIEXPORT jintArray JNICALL Java_com_crystalgraphics_harfbuzz_HBFont_nFaceInfo
  (JNIEnv *env, jclass, jlong fontPtr) {
    hb_face_t *face = hb_font_get_face(fontOf(fontPtr));
    jint v[3];
    v[0] = (jint)hb_face_get_upem(face);
    v[1] = (jint)hb_face_get_glyph_count(face);
    v[2] = (hb_ot_color_has_layers(face) ? 1 : 0) | (hb_ot_color_has_paint(face) ? 2 : 0)
         | (hb_ot_color_has_png(face) ? 4 : 0) | (hb_ot_color_has_svg(face) ? 8 : 0);
    jintArray result = env->NewIntArray(3);
    env->SetIntArrayRegion(result, 0, 3, v);
    return result;
}

// Every palette's colours, one after another: {paletteCount, coloursPerPalette, flags..., ARGB...}
JNIEXPORT jintArray JNICALL Java_com_crystalgraphics_harfbuzz_HBFont_nPalettes
  (JNIEnv *env, jclass, jlong fontPtr) {
    hb_face_t *face = hb_font_get_face(fontOf(fontPtr));
    unsigned int palettes = hb_ot_color_palette_get_count(face);
    std::vector<jint> out;
    out.push_back((jint)palettes);
    unsigned int per = palettes > 0 ? hb_ot_color_palette_get_colors(face, 0, 0, NULL, NULL) : 0;
    out.push_back((jint)per);
    for (unsigned int p = 0; p < palettes; p++) out.push_back((jint)hb_ot_color_palette_get_flags(face, p));
    std::vector<hb_color_t> colors(per);
    for (unsigned int p = 0; p < palettes; p++) {
        unsigned int count = per;
        if (per > 0) hb_ot_color_palette_get_colors(face, p, 0, &count, &colors[0]);
        for (unsigned int i = 0; i < per; i++) out.push_back(i < count ? argbOf(colors[i]) : 0);
    }
    jintArray result = env->NewIntArray((jsize)out.size());
    env->SetIntArrayRegion(result, 0, (jsize)out.size(), &out[0]);
    return result;
}

}  // extern "C"
