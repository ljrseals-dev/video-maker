// Unrealistic Video Maker – minimal CLI demonstration
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// Builds a short deterministic sequence and writes PNG frames + sidecar.
// Compile: g++ -std=c++17 -O2 -Iinclude examples/video_maker.cpp -o ue_video_maker
// MIT License.

#include "eng/video_writer.hpp"
#include "eng/timeline.hpp"
#include "im/resolution.hpp"
#include "im/color_metadata.hpp"
#include "im/color_grade.hpp"
#include "im/cube_lut.hpp"
#include "ue_integration/executor.hpp"
#include "ue_integration/framebuffer.hpp"
#include "ue_integration/adapters/procedural_gradient_renderer.hpp"
#include "ue_integration/adapters/meteor_shower_city_renderer.hpp"
#include "ue_integration/adapters/underwater_caustics_renderer.hpp"

#include <iostream>
#include <string>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>

using namespace eng;
using namespace im;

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
        "  --look <name>         neutral|warm-fade|cool-dusk (default: neutral)\n"
        "  --animate-look        Animate warm-fade to cool-dusk over the sequence\n"
        "  --lut <file.cube>     Apply a validated 3D .cube LUT after the look\n"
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
    std::string look_name = "neutral";
    bool animate_look = false;
    std::string lut_path;
    std::string scene_name = "gradient";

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
        else if (a == "--look") look_name = need("--look");
        else if (a == "--animate-look") animate_look = true;
        else if (a == "--lut") lut_path = need("--lut");
        else if (a == "--scene") scene_name = need("--scene");
        else {
            std::cerr << "Unknown option: " << a << "\n";
            usage(argv[0]);
            return 1;
        }
    }

    Resolution res = Resolution::parse(res_str);
    if (res.width <= 0 || res.height <= 0) {
        std::cerr << "Resolution dimensions must be positive\n";
        return 1;
    }
    Timeline tl(0.0, duration, fps);

    if (scene_name != "gradient" && scene_name != "meteor-city" && scene_name != "underwater") {
        std::cerr << "Unknown scene: " << scene_name << "\\n";
        return 1;
    }

    if (look_name != "neutral" && look_name != "warm-fade" && look_name != "cool-dusk") {
        std::cerr << "Unknown look: " << look_name << "\\n";
        return 1;
    }
    std::unique_ptr<im::CubeLut> cube_lut;
    if (!lut_path.empty()) {
        try {
            std::ifstream lut_file(lut_path);
            if (!lut_file) {
                std::cerr << "Cannot open LUT: " << lut_path << "\\n";
                return 1;
            }
            cube_lut = std::make_unique<im::CubeLut>(im::load_cube_lut(lut_file));
        } catch (const std::exception& e) {
            std::cerr << "Invalid .cube LUT: " << e.what() << "\\n";
            return 1;
        }
    }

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

    ColorMetadata buffer_meta = ColorMetadata::sRGB();
    buffer_meta.transfer = TransferFunction::Linear;
    buffer_meta.matrix = MatrixCoefficients::Identity;
    buffer_meta.description = "Linear-light sRGB primaries";
    ue::integration::Framebuffer frame_buffer(
        static_cast<std::uint32_t>(res.width),
        static_cast<std::uint32_t>(res.height), buffer_meta);
    ue::integration::TileConfig render_config;
    render_config.width = 256;
    render_config.height = 256;

    for (int64_t f = 0; f < tl.total_frames(); ++f) {
        double t = tl.pts(f);
        std::unique_ptr<ue::integration::RendererInterface> renderer;
        if (scene_name == "meteor-city")
            renderer = std::make_unique<ue::integration::MeteorShowerCityRenderer>(t);
        else if (scene_name == "underwater")
            renderer = std::make_unique<ue::integration::UnderwaterCausticsRenderer>(t);
        else
            renderer = std::make_unique<ue::integration::ProceduralGradientRenderer>(t);
        const auto render = ue::integration::execute_render(
            *renderer, ue::integration::SceneData{}, frame_buffer, render_config);
        if (!render.success) {
            std::cerr << "Render failed at frame " << f << ": "
                      << render.error_message << "\n";
            return 1;
        }
        auto frame_view = frame_buffer.full_view();
        im::GradeParams grade;
        if (animate_look) {
            grade = im::interpolate_grade(im::palette_warm_fade().grade,
                                          im::palette_cool_dusk().grade,
                                          static_cast<float>(tl.t_norm(f)));
        } else if (look_name == "warm-fade") {
            grade = im::palette_warm_fade().grade;
        } else if (look_name == "cool-dusk") {
            grade = im::palette_cool_dusk().grade;
        }
        const std::size_t pixel_count =
            static_cast<std::size_t>(frame_buffer.width()) * frame_buffer.height();
        if (!im::apply_grade(frame_view.data, pixel_count, grade)) {
            std::cerr << "Color grading failed at frame " << f << "\\n";
            return 1;
        }
        if (cube_lut && !im::apply_cube_lut(frame_view, *cube_lut)) {
            std::cerr << "LUT application failed at frame " << f << "\\n";
            return 1;
        }
        const float* frame = frame_buffer.pixels().data();
        if (!writer->write_frame(frame, t)) {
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
        if (write_exr(exr_path, frame_buffer.pixels().data(), res.width, res.height, eopt))
            std::cout << "Wrote sample EXR: " << exr_path << "\n";
        else
            std::cout << "EXR write skipped (HAVE_OPENEXR not defined or failed)\n";
    }

    std::cout << "Done.\n";
    return 0;
}
