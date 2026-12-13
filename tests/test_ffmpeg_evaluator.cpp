#include "eng/ffmpeg_evaluator.hpp"
#include <iostream>
#include <stdexcept>
int main() {
    int failures = 0;
    bool missing_input = false;
    try { eng::FfmpegRateDistortionMeasurer bad(eng::FfmpegEvaluationOptions{}); }
    catch (const std::invalid_argument&) { missing_input = true; }
    if (!missing_input) ++failures;
    eng::FfmpegEvaluationOptions options;
    options.input_path = "source.mp4";
    options.duration_seconds = 1.0;
    eng::FfmpegRateDistortionMeasurer valid(options);
    (void)valid;
    options.duration_seconds = 0.0;
    bool invalid_duration = false;
    try { eng::FfmpegRateDistortionMeasurer bad(options); }
    catch (const std::invalid_argument&) { invalid_duration = true; }
    if (!invalid_duration) ++failures;
    if (failures) std::cerr << failures << " FFmpeg evaluator contract checks failed\n";
    return failures ? 1 : 0;
}
