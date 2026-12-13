#pragma once
// Unrealistic Video Maker – deterministic timeline & scene extensions
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.

#include "im/resolution.hpp"
#include "im/color_metadata.hpp"
#include <string>
#include <vector>
#include <cmath>
#include <cstdint>

namespace eng {

// ---------------------------------------------------------------------------
// Deterministic clock – independent of wall time
// ---------------------------------------------------------------------------
class Timeline {
public:
    // start_seconds, duration_seconds, fps
    Timeline(double start = 0.0, double duration = 10.0, double fps = 24.0)
        : start_(start), duration_(duration), fps_(fps) {
        total_frames_ = static_cast<int64_t>(std::round(duration * fps));
    }

    double start() const noexcept { return start_; }
    double duration() const noexcept { return duration_; }
    double fps() const noexcept { return fps_; }
    int64_t total_frames() const noexcept { return total_frames_; }

    // Frame index → presentation time
    double pts(int64_t frame) const noexcept {
        return start_ + static_cast<double>(frame) / fps_;
    }

    // Frame index → normalised t in [0,1]
    double t_norm(int64_t frame) const noexcept {
        if (total_frames_ <= 1) return 0.0;
        return static_cast<double>(frame) / static_cast<double>(total_frames_ - 1);
    }

    // Fixed-step tick (no wall clock)
    void reset() noexcept { current_ = 0; }
    bool advance() noexcept {
        if (current_ >= total_frames_) return false;
        ++current_;
        return current_ <= total_frames_;
    }
    int64_t current_frame() const noexcept { return current_; }
    double current_pts() const noexcept { return pts(current_); }
    double current_t() const noexcept { return t_norm(current_); }

    // Parse “timeline START DURATION FPS”
    static Timeline parse(double start, double duration, double fps) {
        return Timeline(start, duration, fps);
    }

private:
    double start_ = 0.0;
    double duration_ = 10.0;
    double fps_ = 24.0;
    int64_t total_frames_ = 240;
    int64_t current_ = 0;
};

// ---------------------------------------------------------------------------
// Output description parsed from scene statements
// ---------------------------------------------------------------------------
struct OutputDesc {
    std::string path = "out.mp4";
    std::string codec = "libx264";
    int crf = 18;
    im::Resolution resolution = im::Resolution::from_preset(im::ResolutionPreset::HD1080);
    double fps = 24.0;
    bool write_exr = false;
    bool exr_half = true;
    bool write_jxl = false;
    std::vector<std::string> aovs;   // linear, bloom, grade, depth, …
    im::ColorMetadata color = im::ColorMetadata::sRGB();
    std::string audio_path;          // optional
};

// Minimal scene-statement helpers (extend existing eng/scene.hpp style)
// Statements of the form:
//   timeline 0 10 30
//   resolution 3840 2160
//   output out.mp4 codec=av1 crf=20
//   audio track.wav
//   color primaries=rec2020 transfer=pq max_nits=1000

inline bool parse_timeline_line(const std::string& line, Timeline& out) {
    // expected: timeline START DURATION FPS
    if (line.compare(0, 8, "timeline") != 0) return false;
    double s = 0, d = 10, f = 24;
    if (sscanf(line.c_str() + 8, "%lf %lf %lf", &s, &d, &f) >= 2) {
        out = Timeline(s, d, f);
        return true;
    }
    return false;
}

inline bool parse_resolution_line(const std::string& line, im::Resolution& out) {
    if (line.compare(0, 10, "resolution") != 0) return false;
    int w = 0, h = 0;
    if (sscanf(line.c_str() + 10, "%d %d", &w, &h) == 2) {
        out.width = w; out.height = h;
        out.preset = im::ResolutionPreset::Custom;
        return true;
    }
    // named
    std::string name;
    if (sscanf(line.c_str() + 10, "%s", &name[0]) /* rough */) {
        // better: tokenise
        size_t pos = line.find_first_not_of(" \t", 10);
        if (pos != std::string::npos) {
            out = im::Resolution::parse(line.substr(pos));
            return true;
        }
    }
    return false;
}

}  // namespace eng
