#pragma once
// Unrealistic Video Maker – abstract VideoWriter + backends
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.

#include "im/color_metadata.hpp"
#include "im/resolution.hpp"
#include "im/png_writer.hpp"
#include "im/exr_writer.hpp"
#include "im/jxl_writer.hpp"

#include <string>
#include <vector>
#include <memory>
#include <cstdio>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <stdexcept>

namespace eng {

// ---------------------------------------------------------------------------
// Abstract interface
// ---------------------------------------------------------------------------
class VideoWriter {
public:
    virtual ~VideoWriter() = default;

    // Begin sequence. Returns false on hard failure.
    virtual bool open(const std::string& path_or_pattern,
                      int width, int height,
                      double fps,
                      const im::ColorMetadata& meta) = 0;

    // Write one frame (linear float RGBA, row-major).
    // pts_seconds is the presentation timestamp (CFR or VFR).
    virtual bool write_frame(const float* rgba, double pts_seconds) = 0;

    // Finalise and close.
    virtual bool close() = 0;

    // Optional sidecar JSON path written at close().
    virtual void set_sidecar(const std::string& path) { sidecar_path_ = path; }

protected:
    std::string sidecar_path_;
    im::ColorMetadata meta_;
    int width_ = 0, height_ = 0;
    double fps_ = 24.0;
    int frame_index_ = 0;
};

// ---------------------------------------------------------------------------
// PNG sequence writer (frame_%06d.png)
// ---------------------------------------------------------------------------
class PngSequenceWriter : public VideoWriter {
public:
    PngSequenceWriter(bool sixteen_bit = false) : sixteen_(sixteen_bit) {}

    bool open(const std::string& pattern, int w, int h, double fps,
              const im::ColorMetadata& meta) override {
        pattern_ = pattern;
        if (pattern_.find('%') == std::string::npos)
            pattern_ = pattern_ + "_%06d.png";
        width_ = w; height_ = h; fps_ = fps; meta_ = meta;
        frame_index_ = 0;
        return true;
    }

    bool write_frame(const float* rgba, double /*pts*/) override {
        char buf[1024];
        snprintf(buf, sizeof(buf), pattern_.c_str(), frame_index_);
        bool ok;
        if (sixteen_) {
            ok = im::write_png_16(buf, rgba, width_, height_, /*srgb=*/false);
        } else {
            im::PngWriterOptions opt;
            opt.metadata = meta_;
            ok = im::write_png(buf, rgba, width_, height_, opt);
        }
        ++frame_index_;
        return ok;
    }

    bool close() override {
        if (!sidecar_path_.empty()) {
            std::ofstream f(sidecar_path_);
            if (f) f << im::to_json(meta_);
        }
        return true;
    }

private:
    std::string pattern_;
    bool sixteen_ = false;
};

// ---------------------------------------------------------------------------
// Raw RGBA / YUV dump (zero-dep fallback)
// ---------------------------------------------------------------------------
class RawDumpWriter : public VideoWriter {
public:
    enum class Format { RGBA32F, RGBA16, YUV420P10 };

    explicit RawDumpWriter(Format fmt = Format::RGBA32F) : fmt_(fmt) {}

    bool open(const std::string& path, int w, int h, double fps,
              const im::ColorMetadata& meta) override {
        path_ = path;
        width_ = w; height_ = h; fps_ = fps; meta_ = meta;
        file_ = fopen(path.c_str(), "wb");
        return file_ != nullptr;
    }

    bool write_frame(const float* rgba, double /*pts*/) override {
        if (!file_) return false;
        if (fmt_ == Format::RGBA32F) {
            size_t n = static_cast<size_t>(width_) * height_ * 4 * sizeof(float);
            return fwrite(rgba, 1, n, file_) == n;
        }
        // Simple 16-bit RGBA dump
        std::vector<uint16_t> buf(static_cast<size_t>(width_) * height_ * 4);
        for (size_t i = 0; i < buf.size(); ++i) {
            float v = std::max(0.f, std::min(1.f, rgba[i]));
            buf[i] = static_cast<uint16_t>(std::round(v * 65535.f));
        }
        size_t n = buf.size() * sizeof(uint16_t);
        return fwrite(buf.data(), 1, n, file_) == n;
    }

    bool close() override {
        if (file_) { fclose(file_); file_ = nullptr; }
        if (!sidecar_path_.empty()) {
            std::ofstream f(sidecar_path_);
            if (f) f << im::to_json(meta_);
        }
        return true;
    }

private:
    std::string path_;
    Format fmt_;
    FILE* file_ = nullptr;
};

// ---------------------------------------------------------------------------
// FFmpeg pipe writer (subprocess, zero-link dependency)
// Requires ffmpeg binary in PATH. Supports AV1 / H.264 / ProRes / etc.
// ---------------------------------------------------------------------------
class FFmpegPipeWriter : public VideoWriter {
public:
    struct Options {
        std::string codec = "libx264";   // libaom-av1, libsvtav1, libx265, prores_ks …
        int crf = 18;
        std::string pix_fmt = "yuv420p";
        std::string extra_args;          // e.g. "-x265-params hdr-opt=1"
        bool overwrite = true;
    };

    FFmpegPipeWriter() = default;
    explicit FFmpegPipeWriter(Options opt) : opt_(std::move(opt)) {}

    bool open(const std::string& path, int w, int h, double fps,
              const im::ColorMetadata& meta) override {
        width_ = w; height_ = h; fps_ = fps; meta_ = meta;
        path_ = path;

        // Build ffmpeg command that reads raw RGBA float from stdin
        // Note: ffmpeg does not natively take float RGBA easily; we send
        // 16-bit RGBA and let it convert.
        std::ostringstream cmd;
        cmd << "ffmpeg -y -f rawvideo -pix_fmt rgba64be -s " << w << "x" << h
            << " -r " << fps
            << " -i - "
            << "-c:v " << opt_.codec
            << " -crf " << opt_.crf
            << " -pix_fmt " << opt_.pix_fmt;
        if (!opt_.extra_args.empty()) cmd << " " << opt_.extra_args;
        // Colour metadata side-data (HDR10)
        if (meta.transfer == im::TransferFunction::PQ) {
            cmd << " -color_primaries bt2020 -color_trc smpte2084 -colorspace bt2020nc";
            if (meta.mastering_max_nits > 0) {
                cmd << " -metadata:s:v:0 master-display="
                    << "G(13250,34500)B(7500,3000)R(34000,16000)WP(15635,16450)"
                    << "L(" << static_cast<int>(meta.mastering_max_nits * 10000)
                    << "," << static_cast<int>(meta.mastering_min_nits * 10000) << ")";
            }
        }
        cmd << " \"" << path << "\" 2>/dev/null";

        pipe_ = popen(cmd.str().c_str(), "w");
        return pipe_ != nullptr;
    }

    bool write_frame(const float* rgba, double /*pts*/) override {
        if (!pipe_) return false;
        // Convert to big-endian 16-bit RGBA
        std::vector<uint8_t> buf(static_cast<size_t>(width_) * height_ * 8);
        size_t off = 0;
        for (int i = 0; i < width_ * height_ * 4; ++i) {
            float v = std::max(0.f, std::min(1.f, rgba[i]));
            uint16_t u = static_cast<uint16_t>(std::round(v * 65535.f));
            buf[off++] = (u >> 8) & 0xFF;
            buf[off++] = u & 0xFF;
        }
        size_t n = buf.size();
        return fwrite(buf.data(), 1, n, pipe_) == n;
    }

    bool close() override {
        if (pipe_) {
            pclose(pipe_);
            pipe_ = nullptr;
        }
        if (!sidecar_path_.empty()) {
            std::ofstream f(sidecar_path_);
            if (f) f << im::to_json(meta_);
        }
        return true;
    }

private:
    Options opt_;
    std::string path_;
    FILE* pipe_ = nullptr;
};

// ---------------------------------------------------------------------------
// Factory
// ---------------------------------------------------------------------------
enum class WriterBackend {
    PngSequence,
    Png16Sequence,
    RawRGBA,
    FFmpeg
};

inline std::unique_ptr<VideoWriter> make_writer(WriterBackend b,
                                                FFmpegPipeWriter::Options ffopt = FFmpegPipeWriter::Options{}) {
    switch (b) {
        case WriterBackend::PngSequence:   return std::make_unique<PngSequenceWriter>(false);
        case WriterBackend::Png16Sequence: return std::make_unique<PngSequenceWriter>(true);
        case WriterBackend::RawRGBA:       return std::make_unique<RawDumpWriter>();
        case WriterBackend::FFmpeg:        return std::make_unique<FFmpegPipeWriter>(std::move(ffopt));
    }
    return nullptr;
}

}  // namespace eng
