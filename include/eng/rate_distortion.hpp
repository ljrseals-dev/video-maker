#pragma once
// Unrealistic Video Maker – measured rate/distortion candidate ranking
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.

#include "im/quality.hpp"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace eng {

struct EncodingCandidate {
    int crf = 18;
    std::string preset = "medium";
    int width = 1920;
    int height = 1080;
    std::string pixel_format = "yuv420p";

    bool operator==(const EncodingCandidate& o) const noexcept {
        return crf == o.crf && preset == o.preset && width == o.width &&
               height == o.height && pixel_format == o.pixel_format;
    }
};

struct CandidateMeasurement {
    EncodingCandidate candidate;
    double bitrate_kbps = 0.0;
    double ssim = 0.0;
    double psnr_db = 0.0;
    std::uint64_t output_bytes = 0;
    double encode_seconds = 0.0;
};

struct RateDistortionOptions {
    // Objective = (1 - SSIM) + lambda * (bitrate_kbps / bitrate_scale_kbps).
    // lambda controls the quality/bitrate trade-off.
    double lambda = 0.05;
    double bitrate_scale_kbps = 1000.0;
    double max_bitrate_kbps = std::numeric_limits<double>::infinity();
    double min_ssim = 0.0;
};

inline double rate_distortion_score(const CandidateMeasurement& m,
                                    const RateDistortionOptions& o = {}) {
    if (!std::isfinite(m.bitrate_kbps) || m.bitrate_kbps < 0.0 ||
        !std::isfinite(m.ssim) || m.ssim < -1.0 || m.ssim > 1.0 ||
        !std::isfinite(o.lambda) || o.lambda < 0.0 ||
        !std::isfinite(o.bitrate_scale_kbps) || o.bitrate_scale_kbps <= 0.0 ||
        std::isnan(o.max_bitrate_kbps) || o.max_bitrate_kbps < 0.0 ||
        !std::isfinite(o.min_ssim) || o.min_ssim < -1.0 || o.min_ssim > 1.0)
        throw std::invalid_argument("Invalid rate-distortion measurement or options");
    if (m.bitrate_kbps > o.max_bitrate_kbps || m.ssim < o.min_ssim)
        return std::numeric_limits<double>::infinity();
    return (1.0 - m.ssim) + o.lambda * (m.bitrate_kbps / o.bitrate_scale_kbps);
}

inline const CandidateMeasurement* best_rate_distortion_candidate(
    const std::vector<CandidateMeasurement>& measurements,
    const RateDistortionOptions& options = {}) {
    const CandidateMeasurement* best = nullptr;
    double best_score = std::numeric_limits<double>::infinity();
    for (const auto& m : measurements) {
        const double score = rate_distortion_score(m, options);
        if (score < best_score) {
            best_score = score;
            best = &m;
        }
    }
    return best;
}

// Cartesian candidate grid. Every permitted combination is enumerated in a
// stable order; the hard limit prevents accidental combinatorial explosions.
struct EncodingGrid {
    std::vector<int> crfs{18, 22, 26, 30};
    std::vector<std::string> presets{"medium", "slow"};
    std::vector<std::pair<int,int>> resolutions{{1920,1080}};
    std::vector<std::string> pixel_formats{"yuv420p"};

    std::vector<EncodingCandidate> enumerate(std::size_t hard_limit = 4096) const {
        if (crfs.empty() || presets.empty() || resolutions.empty() || pixel_formats.empty())
            throw std::invalid_argument("EncodingGrid dimensions must not be empty");
        std::size_t count = 1;
        const std::size_t dims[] = {crfs.size(), presets.size(), resolutions.size(), pixel_formats.size()};
        for (std::size_t d : dims) {
            if (d == 0 || count > hard_limit / d)
                throw std::length_error("EncodingGrid exceeds hard candidate limit");
            count *= d;
        }
        std::vector<EncodingCandidate> out;
        out.reserve(count);
        for (int crf : crfs) for (const auto& preset : presets)
            for (const auto& resolution : resolutions) for (const auto& pix : pixel_formats) {
                if (crf < 0 || crf > 63 || preset.empty() || resolution.first <= 0 ||
                    resolution.second <= 0 || pix.empty())
                    throw std::invalid_argument("EncodingGrid contains an invalid value");
                out.push_back({crf, preset, resolution.first, resolution.second, pix});
            }
        return out;
    }
};

struct RateDistortionSearchResult {
    static constexpr std::size_t no_selection = std::numeric_limits<std::size_t>::max();
    std::vector<CandidateMeasurement> measurements;
    std::size_t best_index = no_selection;

    bool has_selection() const noexcept { return best_index < measurements.size(); }
    const CandidateMeasurement* best() const noexcept {
        return has_selection() ? &measurements[best_index] : nullptr;
    }
};

// The callback must perform the real encode/decode/measurement work and
// return evidence for exactly the candidate it was given. Exceptions abort
// the search; failed candidates are never silently omitted or scored as zero.
template <class Measure>
RateDistortionSearchResult evaluate_encoding_grid(
    const EncodingGrid& grid, Measure&& measure,
    const RateDistortionOptions& options = {},
    std::size_t hard_limit = 4096) {
    const auto candidates = grid.enumerate(hard_limit);
    RateDistortionSearchResult result;
    result.measurements.reserve(candidates.size());

    double best_score = std::numeric_limits<double>::infinity();
    for (const auto& candidate : candidates) {
        CandidateMeasurement m = measure(candidate);
        if (!(m.candidate == candidate))
            throw std::invalid_argument("Measurement callback returned a different candidate");
        if (m.output_bytes == 0 || !std::isfinite(m.encode_seconds) ||
            m.encode_seconds < 0.0 || std::isnan(m.psnr_db))
            throw std::invalid_argument("Measurement callback returned invalid encode evidence");

        const double score = rate_distortion_score(m, options);
        result.measurements.push_back(std::move(m));
        if (score < best_score) {
            best_score = score;
            result.best_index = result.measurements.size() - 1;
        }
    }
    return result;
}

} // namespace eng
