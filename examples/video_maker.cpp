// Unrealistic Video Maker – minimal CLI demonstration
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// Builds a short deterministic sequence and writes PNG frames + sidecar.
// Compile: g++ -std=c++17 -O2 -Iinclude examples/video_maker.cpp -o ue_video_maker
// MIT License.

#include "eng/video_writer.hpp"
#include "eng/timeline.hpp"
#include "im/resolution.hpp"
#include "im/color_metadata.hpp"

#include <iostream>
#include <vector>
#include <string>
#include <cmath>
#include <cstdlib>
#include <cstring>

using namespace eng;
using namespace im;

// Simple procedural frame generator (placeholder for full engine pipeline)
void generate_test_frame(float* rgba, int w, int h, double t, double fps) {
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float u = static_cast<float>(x) / w;
            float v = static_cast<float>(y) / h;
            // Moving gradient + soft circle
            float cx = 0.5f + 0.3f * std::sin(static_cast<float>(t) * 1.5f);
            float cy = 0.5f + 0.2f * std::cos(static_cast<float>(t) * 1.1f);
            float dx = u - cx, dy = v - cy;
            float d = std::sqrt(dx * dx + dy * dy);
            float circle = std::exp(-d * d * 18.0f);

            float r = 0.15f + 0.7f * u + 0.4f * circle;
            float g = 0.10f + 0.5f * v + 0.3f * circle;
            float b = 0.25f + 0.3f * std::sin(u * 6.0f + static_cast<float>(t)) + 0.5f * circle;
            float a = 1.0f;

            // Mild HDR peak
            r *= 1.0f + 1.5f * circle;
            g *= 1.0f + 1.2f * circle;
            b *= 1.0f + 1.8f * circle;

            int i = (y * w + x) * 4;
            rgba[i+0] = r; rgba[i+1] = g; rgba[i+2] = b; rgba[i+3] = a;
        }
    }
    (void)fps;
}

void usage(const char* argv0) {
    std::cerr <<
        "Usage: " << argv0 << " [options]\n"
        "  --out <path>          Output pattern or file (default: frames/frame_%06d.png)\n"
        "  --res <preset|WxH>    720p|1080p|4k|8k|1920x1080 (default: 1280x720)\n"
        "  --fps <n>             Frames per second (default: 24)\n"
        "  --duration <sec>      Sequence length (default: 2)\n"
        "  --codec <name>        For FFmpeg backend (libx264, libaom-av1, …)\n"
        "  --crf <n>             CRF quality (default: 18)\n"
        "  --backend png|png16|raw|ffmpeg  (default: png)\n"
        "  --exr-half            Also write half-float EXR (requires HAVE_OPENEXR)\n"
        "  --help                This message\n"
        "\nUnknown options cause a hard exit (engine philosophy).\n";
}

int main(int argc, char** argv) {
    std::string out = "frames/frame_%06d.png";
    std::string res_str = "720p";
    double fps = 24.0;
    double duration = 2.0;
    std::string codec = "libx264";
    int crf = 18;
    std::string backend = "png";
    bool want_exr = false;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto need = [&](const char* name) -> std::string {
            if (i + 1 >= argc) {
                std::cerr << "Missing value for " << name << "\n";
                std::exit(1);
            }
            return argv[++i];
        };
        if (a == "--help" || a == "-h") { usage(argv[0]); return 0; }
        else if (a == "--out") out = need("--out");
        else if (a == "--res") res_str = need("--res");
        else if (a == "--fps") fps = std::stod(need("--fps"));
        else if (a == "--duration") duration = std::stod(need("--duration"));
        else if (a == "--codec") codec = need("--codec");
        else if (a == "--crf") crf = std::stoi(need("--crf"));
        else if (a == "--backend") backend = need("--backend");
        else if (a == "--exr-half") want_exr = true;
        else {
            std::cerr << "Unknown option: " << a << "\n";
            usage(argv[0]);
            return 1;
        }
    }

    Resolution res = Resolution::parse(res_str);
    Timeline tl(0.0, duration, fps);

    std::cout << "Unrealistic Video Maker\n"
              << "  Resolution : " << res.width << "×" << res.height << "\n"
              << "  FPS        : " << fps << "\n"
              << "  Frames     : " << tl.total_frames() << "\n"
              << "  Backend    : " << backend << "\n";

    // Ensure output directory for PNG sequences
    if (backend == "png" || backend == "png16") {
        auto slash = out.find_last_of("/\\");
        if (slash != std::string::npos) {
            std::string dir = out.substr(0, slash);
            std::string cmd = "mkdir -p \"" + dir + "\"";
            std::system(cmd.c_str());
        }
    }

    std::unique_ptr<VideoWriter> writer;
    if (backend == "png") {
        writer = make_writer(WriterBackend::PngSequence);
    } else if (backend == "png16") {
        writer = make_writer(WriterBackend::Png16Sequence);
    } else if (backend == "raw") {
        writer = make_writer(WriterBackend::RawRGBA);
    } else if (backend == "ffmpeg") {
        FFmpegPipeWriter::Options ff;
        ff.codec = codec;
        ff.crf = crf;
        writer = make_writer(WriterBackend::FFmpeg, ff);
    } else {
        std::cerr << "Unknown backend: " << backend << "\n";
        return 1;
    }

    ColorMetadata meta = ColorMetadata::sRGB();
    if (!writer->open(out, res.width, res.height, fps, meta)) {
        std::cerr << "Failed to open writer\n";
        return 1;
    }
    writer->set_sidecar(out + ".color.json");

    std::vector<float> frame(static_cast<size_t>(res.width) * res.height * 4);

    for (int64_t f = 0; f < tl.total_frames(); ++f) {
        double t = tl.pts(f);
        generate_test_frame(frame.data(), res.width, res.height, t, fps);
        if (!writer->write_frame(frame.data(), t)) {
            std::cerr << "Write failed at frame " << f << "\n";
            return 1;
        }
        if (f % 10 == 0 || f + 1 == tl.total_frames())
            std::cout << "  frame " << f << " / " << tl.total_frames() << "\r" << std::flush;
    }
    std::cout << "\n";
    writer->close();

    if (want_exr) {
        std::string exr_path = "frame_000000.exr";
        ExrWriterOptions eopt;
        eopt.half_float = true;
        eopt.metadata = ColorMetadata::ACEScg_Linear();
        if (write_exr(exr_path, frame.data(), res.width, res.height, eopt))
            std::cout << "Wrote sample EXR: " << exr_path << "\n";
        else
            std::cout << "EXR write skipped (HAVE_OPENEXR not defined or failed)\n";
    }

    std::cout << "Done.\n";
    return 0;
}
