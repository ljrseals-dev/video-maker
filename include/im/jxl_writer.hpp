#pragma once
// Unrealistic Video Maker – JPEG XL writer (optional, 20-year horizon format)
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// Behind #ifdef HAVE_JXL
// MIT License.

#include "color_metadata.hpp"
#include <string>
#include <vector>
#include <cstdint>
#include <cmath>

#ifdef HAVE_JXL
#include <jxl/encode.h>
#include <jxl/encode_cxx.h>
#include <jxl/thread_parallel_runner_cxx.h>
#endif

namespace im {

struct JxlWriterOptions {
    bool lossless = false;
    float distance = 1.0f;       // Butteraugli distance (0=lossless-ish, 1=visually lossless)
    int effort = 7;              // 1–9
    int bits_per_sample = 16;    // 8, 10, 12, 16
    bool linear = true;          // scene-linear vs display-referred
    ColorMetadata metadata = ColorMetadata::Rec2020_PQ();
};

#ifdef HAVE_JXL

inline bool write_jxl(const std::string& path,
                      const float* rgba, int w, int h,
                      const JxlWriterOptions& opt = {}) {
    auto enc = JxlEncoderMake(nullptr);
    if (!enc) return false;

    auto runner = JxlThreadParallelRunnerMake(nullptr,
                        JxlThreadParallelRunnerDefaultNumWorkerThreads());
    if (JXL_ENC_SUCCESS != JxlEncoderSetParallelRunner(enc.get(),
            JxlThreadParallelRunner, runner.get())) {
        return false;
    }

    JxlBasicInfo info;
    JxlEncoderInitBasicInfo(&info);
    info.xsize = static_cast<uint32_t>(w);
    info.ysize = static_cast<uint32_t>(h);
    info.bits_per_sample = opt.bits_per_sample;
    info.exponent_bits_per_sample = 0; // integer samples
    info.num_color_channels = 3;
    info.num_extra_channels = 1;       // alpha
    info.alpha_bits = opt.bits_per_sample;
    info.uses_original_profile = JXL_FALSE;

    // Colour space hints
    JxlColorEncoding color;
    JxlColorEncodingSetToSRGB(&color, /*is_gray=*/JXL_FALSE);
    if (opt.metadata.primaries == ColorPrimaries::Rec2020) {
        color.color_space = JXL_COLOR_SPACE_RGB;
        color.white_point = JXL_WHITE_POINT_D65;
        color.primaries = JXL_PRIMARIES_2100; // Rec.2020
        color.transfer_function = (opt.metadata.transfer == TransferFunction::PQ)
            ? JXL_TRANSFER_FUNCTION_PQ
            : JXL_TRANSFER_FUNCTION_LINEAR;
    } else if (opt.linear) {
        color.transfer_function = JXL_TRANSFER_FUNCTION_LINEAR;
    }

    if (JXL_ENC_SUCCESS != JxlEncoderSetBasicInfo(enc.get(), &info)) return false;
    if (JXL_ENC_SUCCESS != JxlEncoderSetColorEncoding(enc.get(), &color)) return false;

    JxlEncoderFrameSettings* frame = JxlEncoderFrameSettingsCreate(enc.get(), nullptr);
    if (opt.lossless) {
        JxlEncoderSetFrameDistance(frame, 0.0f);
        JxlEncoderSetFrameLossless(frame, JXL_TRUE);
    } else {
        JxlEncoderSetFrameDistance(frame, opt.distance);
    }
    JxlEncoderFrameSettingsSetOption(frame, JXL_ENC_FRAME_SETTING_EFFORT, opt.effort);

    // Convert float → integer samples
    const int bps = opt.bits_per_sample;
    const uint32_t maxv = (1u << bps) - 1;
    std::vector<uint16_t> samples(static_cast<size_t>(w) * h * 4);
    for (int i = 0; i < w * h * 4; ++i) {
        float v = std::max(0.0f, std::min(1.0f, rgba[i]));
        samples[i] = static_cast<uint16_t>(std::round(v * maxv));
    }

    JxlPixelFormat fmt = {4, JXL_TYPE_UINT16, JXL_NATIVE_ENDIAN, 0};
    if (JXL_ENC_SUCCESS != JxlEncoderAddImageFrame(frame, &fmt,
            samples.data(), samples.size() * sizeof(uint16_t))) {
        return false;
    }
    JxlEncoderCloseInput(enc.get());

    // Encode to buffer
    std::vector<uint8_t> compressed;
    compressed.resize(64 * 1024);
    uint8_t* next_out = compressed.data();
    size_t avail_out = compressed.size();
    JxlEncoderStatus status = JXL_ENC_NEED_MORE_OUTPUT;
    while (status == JXL_ENC_NEED_MORE_OUTPUT) {
        status = JxlEncoderProcessOutput(enc.get(), &next_out, &avail_out);
        if (status == JXL_ENC_NEED_MORE_OUTPUT) {
            size_t offset = compressed.size() - avail_out;
            compressed.resize(compressed.size() * 2);
            next_out = compressed.data() + offset;
            avail_out = compressed.size() - offset;
        }
    }
    if (status != JXL_ENC_SUCCESS) return false;
    compressed.resize(compressed.size() - avail_out);

    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    fwrite(compressed.data(), 1, compressed.size(), f);
    fclose(f);
    return true;
}

#else

inline bool write_jxl(const std::string& /*path*/,
                      const float* /*rgba*/, int /*w*/, int /*h*/,
                      const JxlWriterOptions& /*opt*/ = {}) {
    return false;
}

#endif

}  // namespace im
