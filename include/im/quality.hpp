#pragma once
// Unrealistic Video Maker – full-reference frame quality metrics
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>

namespace im {

struct ImageView {
    const float* data = nullptr;
    int width = 0;
    int height = 0;
    int channels = 0; // 1=Y, 3=RGB, 4=RGBA

    std::size_t samples() const {
        if (!data || width <= 0 || height <= 0 ||
            (channels != 1 && channels != 3 && channels != 4))
            throw std::invalid_argument("ImageView requires data, positive dimensions, and 1/3/4 channels");
        const auto w = static_cast<std::size_t>(width);
        const auto h = static_cast<std::size_t>(height);
        if (w > std::numeric_limits<std::size_t>::max() / h / static_cast<std::size_t>(channels))
            throw std::overflow_error("ImageView sample count overflow");
        return w * h * static_cast<std::size_t>(channels);
    }
};

inline void validate_pair(const ImageView& a, const ImageView& b) {
    (void)a.samples();
    (void)b.samples();
    if (a.width != b.width || a.height != b.height || a.channels != b.channels)
        throw std::invalid_argument("Reference and distorted images must have identical dimensions and channels");
}

struct QualityMetrics {
    double mse = 0.0;
    double psnr_db = std::numeric_limits<double>::infinity();
    double ssim = 1.0;
    std::size_t samples = 0;
};

inline double mean_squared_error(const ImageView& reference, const ImageView& distorted) {
    validate_pair(reference, distorted);
    const std::size_t n = reference.samples();
    double sum = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        const double a = reference.data[i], b = distorted.data[i];
        if (!std::isfinite(a) || !std::isfinite(b))
            throw std::invalid_argument("Quality metrics reject NaN and infinity samples");
        const double d = a - b;
        sum += d * d;
    }
    return sum / static_cast<double>(n);
}

inline double psnr(const ImageView& reference, const ImageView& distorted,
                   double peak_value = 1.0) {
    if (!(peak_value > 0.0) || !std::isfinite(peak_value))
        throw std::invalid_argument("PSNR peak_value must be finite and positive");
    const double mse = mean_squared_error(reference, distorted);
    if (mse == 0.0) return std::numeric_limits<double>::infinity();
    return 10.0 * std::log10((peak_value * peak_value) / mse);
}

// Uniform, non-overlapping local windows. This is a deterministic block-SSIM
// variant; callers needing benchmark-grade standard SSIM should use a
// separately validated Gaussian-window implementation (or VMAF/FFmpeg).
inline double ssim(const ImageView& reference, const ImageView& distorted,
                   double peak_value = 1.0, int window = 8) {
    validate_pair(reference, distorted);
    if (!(peak_value > 0.0) || !std::isfinite(peak_value) || window < 1)
        throw std::invalid_argument("SSIM requires a positive finite peak and window >= 1");

    const double c1 = (0.01 * peak_value) * (0.01 * peak_value);
    const double c2 = (0.03 * peak_value) * (0.03 * peak_value);
    double weighted_sum = 0.0;
    std::size_t total = 0;

    for (int y0 = 0; y0 < reference.height; y0 += window) {
        const int y1 = std::min(reference.height, y0 + window);
        for (int x0 = 0; x0 < reference.width; x0 += window) {
            const int x1 = std::min(reference.width, x0 + window);
            for (int ch = 0; ch < reference.channels; ++ch) {
                double sx = 0.0, sy = 0.0, sxx = 0.0, syy = 0.0, sxy = 0.0;
                std::size_t n = 0;
                for (int y = y0; y < y1; ++y) {
                    for (int x = x0; x < x1; ++x) {
                        const std::size_t i = (static_cast<std::size_t>(y) * reference.width + x)
                                              * reference.channels + ch;
                        const double a = reference.data[i], b = distorted.data[i];
                        if (!std::isfinite(a) || !std::isfinite(b))
                            throw std::invalid_argument("Quality metrics reject NaN and infinity samples");
                        sx += a; sy += b; sxx += a*a; syy += b*b; sxy += a*b; ++n;
                    }
                }
                const double dn = static_cast<double>(n);
                const double mx = sx / dn, my = sy / dn;
                const double vx = std::max(0.0, sxx / dn - mx * mx);
                const double vy = std::max(0.0, syy / dn - my * my);
                const double cov = sxy / dn - mx * my;
                const double numerator = (2.0 * mx * my + c1) * (2.0 * cov + c2);
                const double denominator = (mx*mx + my*my + c1) * (vx + vy + c2);
                weighted_sum += (denominator == 0.0 ? 1.0 : numerator / denominator) * dn;
                total += n;
            }
        }
    }
    return weighted_sum / static_cast<double>(total);
}

inline QualityMetrics evaluate_quality(const ImageView& reference,
                                       const ImageView& distorted,
                                       double peak_value = 1.0,
                                       int ssim_window = 8) {
    QualityMetrics result;
    result.mse = mean_squared_error(reference, distorted);
    result.psnr_db = result.mse == 0.0
        ? std::numeric_limits<double>::infinity()
        : 10.0 * std::log10((peak_value * peak_value) / result.mse);
    result.ssim = ssim(reference, distorted, peak_value, ssim_window);
    result.samples = reference.samples();
    return result;
}

} // namespace im
