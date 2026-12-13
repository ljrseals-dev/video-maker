#pragma once
// Unrealistic Video Maker – OpenEXR half-float writer (optional)
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// Behind #ifdef HAVE_OPENEXR
// MIT License.

#include "color_metadata.hpp"
#include <string>
#include <vector>
#include <cstdint>
#include <cmath>

#ifdef HAVE_OPENEXR
#include <OpenEXR/ImfRgbaFile.h>
#include <OpenEXR/ImfRgba.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfStandardAttributes.h>
#include <OpenEXR/half.h>
#endif

namespace im {

struct ExrWriterOptions {
    bool half_float = true;          // half (16-bit) vs float (32-bit)
    int compression = 3;             // 0=NONE, 1=RLE, 2=ZIPS, 3=ZIP, 4=PIZ …
    ColorMetadata metadata = ColorMetadata::ACEScg_Linear();
    bool write_chromaticities = true;
    // Future AOVs
    bool write_depth = false;
    bool write_normals = false;
    bool write_motion = false;
};

#ifdef HAVE_OPENEXR

inline bool write_exr(const std::string& path,
                      const float* rgba, int w, int h,
                      const ExrWriterOptions& opt = {}) {
    try {
        Imf::Header header(w, h);
        header.compression() = static_cast<Imf::Compression>(opt.compression);

        // Chromaticities for ACEScg / ACES2065-1 / Rec.2020
        if (opt.write_chromaticities) {
            Imf::Chromaticities chroma;
            switch (opt.metadata.primaries) {
                case ColorPrimaries::ACEScg:
                    // AP1 approximate
                    chroma.red   = Imath::V2f(0.713f, 0.293f);
                    chroma.green = Imath::V2f(0.165f, 0.830f);
                    chroma.blue  = Imath::V2f(0.128f, 0.044f);
                    chroma.white = Imath::V2f(0.32168f, 0.33767f); // ACES white
                    break;
                case ColorPrimaries::ACES2065_1:
                    chroma.red   = Imath::V2f(0.7347f, 0.2653f);
                    chroma.green = Imath::V2f(0.0000f, 1.0000f);
                    chroma.blue  = Imath::V2f(0.0001f, -0.0770f);
                    chroma.white = Imath::V2f(0.32168f, 0.33767f);
                    break;
                case ColorPrimaries::Rec2020:
                    chroma.red   = Imath::V2f(0.708f, 0.292f);
                    chroma.green = Imath::V2f(0.170f, 0.797f);
                    chroma.blue  = Imath::V2f(0.131f, 0.046f);
                    chroma.white = Imath::V2f(0.3127f, 0.3290f);
                    break;
                default: // sRGB
                    chroma.red   = Imath::V2f(0.64f, 0.33f);
                    chroma.green = Imath::V2f(0.30f, 0.60f);
                    chroma.blue  = Imath::V2f(0.15f, 0.06f);
                    chroma.white = Imath::V2f(0.3127f, 0.3290f);
                    break;
            }
            Imf::addChromaticities(header, chroma);
        }

        // Comments
        header.insert("comments", Imf::StringAttribute(
            "Unrealistic Video Maker – " + opt.metadata.description));

        if (opt.half_float) {
            std::vector<Imf::Rgba> pixels(static_cast<size_t>(w) * h);
            for (int i = 0; i < w * h; ++i) {
                pixels[i].r = half(rgba[i*4+0]);
                pixels[i].g = half(rgba[i*4+1]);
                pixels[i].b = half(rgba[i*4+2]);
                pixels[i].a = half(rgba[i*4+3]);
            }
            Imf::RgbaOutputFile file(path.c_str(), header, Imf::WRITE_RGBA);
            file.setFrameBuffer(pixels.data(), 1, w);
            file.writePixels(h);
        } else {
            // Full float – use generic channels
            header.channels().insert("R", Imf::Channel(Imf::FLOAT));
            header.channels().insert("G", Imf::Channel(Imf::FLOAT));
            header.channels().insert("B", Imf::Channel(Imf::FLOAT));
            header.channels().insert("A", Imf::Channel(Imf::FLOAT));
            Imf::OutputFile file(path.c_str(), header);
            Imf::FrameBuffer fb;
            fb.insert("R", Imf::Slice(Imf::FLOAT, (char*)(rgba + 0),
                                      sizeof(float)*4, sizeof(float)*4*w));
            fb.insert("G", Imf::Slice(Imf::FLOAT, (char*)(rgba + 1),
                                      sizeof(float)*4, sizeof(float)*4*w));
            fb.insert("B", Imf::Slice(Imf::FLOAT, (char*)(rgba + 2),
                                      sizeof(float)*4, sizeof(float)*4*w));
            fb.insert("A", Imf::Slice(Imf::FLOAT, (char*)(rgba + 3),
                                      sizeof(float)*4, sizeof(float)*4*w));
            file.setFrameBuffer(fb);
            file.writePixels(h);
        }
        return true;
    } catch (...) {
        return false;
    }
}

#else  // !HAVE_OPENEXR

// Stub – always fails loudly so callers know the backend is missing
inline bool write_exr(const std::string& /*path*/,
                      const float* /*rgba*/, int /*w*/, int /*h*/,
                      const ExrWriterOptions& /*opt*/ = {}) {
    return false;  // compile without OpenEXR → no EXR support
}

#endif

}  // namespace im
