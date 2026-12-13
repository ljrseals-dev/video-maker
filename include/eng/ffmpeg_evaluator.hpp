#pragma once
// Unrealistic Video Maker – shell-free FFmpeg rate/distortion adapter
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. POSIX process backend; requires ffmpeg in PATH.

#include "eng/rate_distortion.hpp"
#include "im/quality.hpp"
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
#if !defined(_WIN32)
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace eng {
struct FfmpegEvaluationOptions {
    std::string input_path;
    std::string ffmpeg_path = "ffmpeg";
    std::string codec = "libx264";
    double duration_seconds = 0.0;
    double peak_value = 255.0;
    int ssim_window = 8;
    std::string temporary_directory = "/tmp";
};

#if !defined(_WIN32)
namespace ffmpeg_detail {
class TemporaryFile {
public:
    explicit TemporaryFile(const std::string& directory) {
        std::string pattern = directory + "/video-maker-XXXXXX";
        std::vector<char> writable(pattern.begin(), pattern.end());
        writable.push_back('\0');
        int fd = ::mkstemp(writable.data());
        if (fd < 0) throw std::runtime_error("Unable to create FFmpeg temporary file");
        ::close(fd);
        path_ = writable.data();
    }
    ~TemporaryFile() { if (!path_.empty()) ::unlink(path_.c_str()); }
    TemporaryFile(const TemporaryFile&) = delete;
    TemporaryFile& operator=(const TemporaryFile&) = delete;
    const std::string& path() const noexcept { return path_; }
private:
    std::string path_;
};

inline int run(const std::vector<std::string>& args, const std::string& stdout_path) {
    if (args.empty()) throw std::invalid_argument("Empty process argument vector");
    pid_t pid = ::fork();
    if (pid < 0) throw std::runtime_error("fork() failed");
    if (pid == 0) {
        int out = ::open(stdout_path.c_str(), O_WRONLY | O_TRUNC);
        int err = ::open("/dev/null", O_WRONLY);
        if (out < 0 || err < 0) _exit(126);
        if (::dup2(out, STDOUT_FILENO) < 0 || ::dup2(err, STDERR_FILENO) < 0) _exit(126);
        ::close(out); ::close(err);
        std::vector<char*> argv;
        argv.reserve(args.size() + 1);
        for (const auto& s : args) argv.push_back(const_cast<char*>(s.c_str()));
        argv.push_back(nullptr);
        ::execvp(argv[0], argv.data());
        _exit(127);
    }
    int status = 0;
    while (::waitpid(pid, &status, 0) < 0) {
        if (errno == EINTR) continue;
        throw std::runtime_error("waitpid() failed");
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128;
}
inline std::uint64_t size(const std::string& path) {
    struct stat st {};
    if (::stat(path.c_str(), &st) != 0 || st.st_size < 0)
        throw std::runtime_error("Unable to stat FFmpeg output");
    return static_cast<std::uint64_t>(st.st_size);
}
inline std::vector<std::string> decode(const std::string& ffmpeg,
    const std::string& input, int w, int h, double duration) {
    return {ffmpeg, "-nostdin", "-v", "error", "-i", input,
        "-map", "0:v:0", "-an", "-sn", "-dn", "-t", std::to_string(duration),
        "-vf", "scale=" + std::to_string(w) + ":" + std::to_string(h) +
               ":flags=lanczos,format=rgb24",
        "-vsync", "0", "-f", "rawvideo", "pipe:1"};
}
} // namespace ffmpeg_detail
#endif

// Measures a candidate by encoding it, decoding both videos to same-sized RGB24
// streams, and comparing every frame. Any failed process, empty stream,
// truncation, or frame-count mismatch aborts the candidate.
class FfmpegRateDistortionMeasurer {
public:
    explicit FfmpegRateDistortionMeasurer(FfmpegEvaluationOptions options)
        : options_(std::move(options)) {
        if (options_.input_path.empty() || options_.ffmpeg_path.empty() ||
            options_.codec.empty() || !std::isfinite(options_.duration_seconds) ||
            options_.duration_seconds <= 0.0 || !std::isfinite(options_.peak_value) ||
            options_.peak_value <= 0.0 || options_.ssim_window < 1 ||
            options_.temporary_directory.empty())
            throw std::invalid_argument("Invalid FFmpeg evaluation options");
    }

    CandidateMeasurement operator()(const EncodingCandidate& c) const {
#if defined(_WIN32)
        (void)c;
        throw std::runtime_error("FFmpeg evaluator currently supports POSIX only");
#else
        if (c.width <= 0 || c.height <= 0 || c.crf < 0 || c.crf > 63 ||
            c.preset.empty() || c.pixel_format.empty())
            throw std::invalid_argument("Invalid encoding candidate");
        const std::uint64_t pixels = static_cast<std::uint64_t>(c.width) * c.height;
        if (pixels > std::numeric_limits<std::size_t>::max() / 3u)
            throw std::overflow_error("Frame dimensions overflow");
        const std::size_t frame_bytes = static_cast<std::size_t>(pixels) * 3u;

        ffmpeg_detail::TemporaryFile encoded(options_.temporary_directory);
        ffmpeg_detail::TemporaryFile ref_raw(options_.temporary_directory);
        ffmpeg_detail::TemporaryFile rec_raw(options_.temporary_directory);
        const auto start = std::chrono::steady_clock::now();
        const std::vector<std::string> args = {
            options_.ffmpeg_path, "-nostdin", "-y", "-v", "error",
            "-i", options_.input_path, "-map", "0:v:0", "-an", "-sn", "-dn",
            "-t", std::to_string(options_.duration_seconds),
            "-c:v", options_.codec, "-crf", std::to_string(c.crf),
            "-preset", c.preset,
            "-vf", "scale=" + std::to_string(c.width) + ":" +
                   std::to_string(c.height) + ":flags=lanczos",
            "-pix_fmt", c.pixel_format, "-f", "mp4", encoded.path()
        };
        if (ffmpeg_detail::run(args, "/dev/null") != 0)
            throw std::runtime_error("FFmpeg encode failed");
        const auto encoded_at = std::chrono::steady_clock::now();

        if (ffmpeg_detail::run(ffmpeg_detail::decode(options_.ffmpeg_path,
            options_.input_path, c.width, c.height, options_.duration_seconds),
            ref_raw.path()) != 0)
            throw std::runtime_error("FFmpeg reference decode failed");
        if (ffmpeg_detail::run(ffmpeg_detail::decode(options_.ffmpeg_path,
            encoded.path(), c.width, c.height, options_.duration_seconds),
            rec_raw.path()) != 0)
            throw std::runtime_error("FFmpeg candidate decode failed");

        const auto ref_size = ffmpeg_detail::size(ref_raw.path());
        const auto rec_size = ffmpeg_detail::size(rec_raw.path());
        if (!frame_bytes || !ref_size || ref_size != rec_size || ref_size % frame_bytes)
            throw std::runtime_error("Reference/candidate frame streams are empty or mismatched");

        std::ifstream rf(ref_raw.path(), std::ios::binary), cf(rec_raw.path(), std::ios::binary);
        if (!rf || !cf) throw std::runtime_error("Unable to read decoded streams");
        std::vector<std::uint8_t> rb(frame_bytes), cb(frame_bytes);
        std::vector<float> a(frame_bytes), b(frame_bytes);
        const std::uint64_t frames = ref_size / frame_bytes;
        double mse = 0.0, psnr = 0.0, ssim = 0.0;
        for (std::uint64_t f = 0; f < frames; ++f) {
            rf.read(reinterpret_cast<char*>(rb.data()), static_cast<std::streamsize>(frame_bytes));
            cf.read(reinterpret_cast<char*>(cb.data()), static_cast<std::streamsize>(frame_bytes));
            if (!rf || !cf) throw std::runtime_error("Truncated decoded frame stream");
            for (std::size_t i = 0; i < frame_bytes; ++i) {
                a[i] = static_cast<float>(rb[i]); b[i] = static_cast<float>(cb[i]);
            }
            const im::ImageView av{a.data(), c.width, c.height, 3};
            const im::ImageView bv{b.data(), c.width, c.height, 3};
            const auto q = im::evaluate_quality(av, bv, options_.peak_value, options_.ssim_window);
            mse += q.mse; psnr += q.psnr_db; ssim += q.ssim;
        }
        const double seconds = std::chrono::duration<double>(encoded_at - start).count();
        const auto bytes = ffmpeg_detail::size(encoded.path());
        CandidateMeasurement result;
        result.candidate = c;
        result.bitrate_kbps = static_cast<double>(bytes) * 8.0 /
                              options_.duration_seconds / 1000.0;
        result.ssim = ssim / static_cast<double>(frames);
        result.psnr_db = psnr / static_cast<double>(frames);
        result.output_bytes = bytes;
        result.encode_seconds = seconds;
        return result;
#endif
    }
private:
    FfmpegEvaluationOptions options_;
};
} // namespace eng
