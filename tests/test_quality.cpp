// Video quality and rate-distortion regression tests
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.

#include "im/quality.hpp"
#include "eng/rate_distortion.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL: " #x << " at " << __LINE__ << "\n"; ++failures; } } while (0)

int main() {
    const std::vector<float> reference(16, 0.5f);
    const std::vector<float> identical = reference;
    const std::vector<float> changed(16, 0.6f);
    im::ImageView a{reference.data(), 4, 4, 1};
    im::ImageView same{identical.data(), 4, 4, 1};
    im::ImageView b{changed.data(), 4, 4, 1};

    CHECK(im::mean_squared_error(a, same) == 0.0);
    CHECK(std::isinf(im::psnr(a, same)));
    CHECK(std::fabs(im::ssim(a, same) - 1.0) < 1e-12);
    CHECK(im::mean_squared_error(a, b) > 0.0);
    CHECK(im::psnr(a, b) < 30.0);
    CHECK(im::ssim(a, b) > 0.0 && im::ssim(a, b) < 1.0);

    bool mismatch = false;
    try { (void)im::psnr(a, im::ImageView{changed.data(), 2, 8, 1}); }
    catch (const std::invalid_argument&) { mismatch = true; }
    CHECK(mismatch);

    std::vector<float> invalid = reference;
    invalid[0] = std::numeric_limits<float>::quiet_NaN();
    bool nan_rejected = false;
    try { (void)im::ssim(a, im::ImageView{invalid.data(), 4, 4, 1}); }
    catch (const std::invalid_argument&) { nan_rejected = true; }
    CHECK(nan_rejected);

    eng::EncodingGrid grid;
    grid.crfs = {18, 24};
    grid.presets = {"fast", "slow"};
    grid.resolutions = {{1280,720}, {1920,1080}};
    const auto candidates = grid.enumerate();
    CHECK(candidates.size() == 8);

    std::vector<eng::CandidateMeasurement> measurements{
        {candidates[0], 900.0, 0.98, 42.0, 1000000, 2.0},
        {candidates[1], 500.0, 0.95, 36.0, 600000, 1.0}
    };
    eng::RateDistortionOptions options;
    options.lambda = 0.05;
    options.bitrate_scale_kbps = 1000.0;
    const auto* best = eng::best_rate_distortion_candidate(measurements, options);
    CHECK(best == &measurements[0]);

    options.max_bitrate_kbps = 600.0;
    best = eng::best_rate_distortion_candidate(measurements, options);
    CHECK(best == &measurements[1]);

    bool limit_rejected = false;
    try { (void)grid.enumerate(2); }
    catch (const std::length_error&) { limit_rejected = true; }
    CHECK(limit_rejected);

    // The runner invokes the measurement callback once per enumerated choice.
    grid.crfs = {18, 24};
    grid.presets = {"fast"};
    grid.resolutions = {{1280,720}};
    std::size_t calls = 0;
    const auto run = eng::evaluate_encoding_grid(grid, [&](const eng::EncodingCandidate& c) {
        ++calls;
        return eng::CandidateMeasurement{c, c.crf == 18 ? 900.0 : 500.0,
            c.crf == 18 ? 0.98 : 0.95, c.crf == 18 ? 42.0 : 36.0,
            c.crf == 18 ? 1000000u : 600000u, c.crf == 18 ? 2.0 : 1.0};
    }, options);
    CHECK(calls == 2);
    CHECK(run.measurements.size() == 2);
    CHECK(run.has_selection());
    CHECK(run.best() != nullptr && run.best()->candidate.crf == 24);

    bool wrong_candidate_rejected = false;
    try {
        (void)eng::evaluate_encoding_grid(grid, [](const eng::EncodingCandidate&) {
            return eng::CandidateMeasurement{};
        });
    } catch (const std::invalid_argument&) { wrong_candidate_rejected = true; }
    CHECK(wrong_candidate_rejected);

    if (failures) return 1;
    std::cout << "All video quality tests passed\n";
    return 0;
}
