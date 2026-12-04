// OTSSanitizer: Chromium's font sanitiser over TTF, OTF, TTC, WOFF and WOFF2.
#include "headers.h"
#include <cstdarg>
#include <cstdio>
#include <new>
#include <string>
#include <vector>

#include "opentype-sanitiser.h"
#include "ots-memory-stream.h"

namespace {

class Context : public ots::OTSContext {
public:
    std::string errors;

    void Message(int level, const char *format, ...) {
        // Level 0 is why a font is refused; the rest are warnings about what was dropped
        if (level > 0 || errors.size() >= 1024) return;
        char line[256];
        va_list args;
        va_start(args, format);
        vsnprintf(line, sizeof(line), format, args);
        va_end(args);
        if (!errors.empty()) errors += "; ";
        errors += line;
    }

    // Chromium's list (web_font_decoder.cc): kept as they are, for HarfBuzz to check as it reads them. And SVG,
    // which the engine's own SVG reader parses
    ots::TableAction GetTableAction(uint32_t tag) {
        static const char *kept[] = {"CBDT", "CBLC", "COLR", "CPAL", "CFF2", "sbix", "STAT", "BASE", "GDEF", "GPOS",
                                     "GSUB", "avar", "cvar", "fvar", "gvar", "HVAR", "MVAR", "VVAR", "SVG "};
        for (size_t i = 0; i < sizeof(kept) / sizeof(kept[0]); i++) {
            const char *t = kept[i];
            if (tag == OTS_TAG(t[0], t[1], t[2], t[3])) return ots::TABLE_ACTION_PASSTHRU;
        }
        return ots::TABLE_ACTION_DEFAULT;
    }
};

void refuse(JNIEnv *env, jobjectArray error, const char *why) {
    jstring text = env->NewStringUTF(why);
    if (text != NULL) env->SetObjectArrayElement(error, 0, text);
}

}  // namespace

extern "C" {

JNIEXPORT jbyteArray JNICALL Java_com_crystalgraphics_ots_OTSSanitizer_nSanitize(
        JNIEnv *env, jclass, jbyteArray font, jint maxBytes, jobjectArray error) {
    jsize length = env->GetArrayLength(font);
    if (length <= 0) {
        refuse(env, error, "empty");
        return NULL;
    }
    try {
        std::vector<uint8_t> input((size_t) length);
        env->GetByteArrayRegion(font, 0, length, reinterpret_cast<jbyte *>(&input[0]));
        size_t limit = (size_t) maxBytes;
        ots::ExpandingMemoryStream output(input.size() < limit ? input.size() : limit, limit);
        Context context;
        if (!context.Process(&output, &input[0], input.size())) {
            refuse(env, error, context.errors.empty() ? "not a font OTS takes" : context.errors.c_str());
            return NULL;
        }
        jsize size = (jsize) output.Tell();
        jbyteArray result = env->NewByteArray(size);
        if (result != NULL) {
            env->SetByteArrayRegion(result, 0, size, reinterpret_cast<const jbyte *>(output.get()));
        }
        return result;
    } catch (const std::bad_alloc &) {
        refuse(env, error, "out of memory");
        return NULL;
    }
}

}  // extern "C"
