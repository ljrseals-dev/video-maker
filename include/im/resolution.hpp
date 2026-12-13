#pragma once
// Unrealistic Video Maker – Resolution manager, tiles, SSAA
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.

#include <cstdint>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>

namespace im {

enum class ResolutionPreset : uint8_t {
    Custom = 0,
    HD720,       // 1280×720
    HD1080,      // 1920×1080
    DCI2K,       // 2048×1080
    UHD4K,       // 3840×2160
    DCI4K,       // 4096×2160
    UHD8K,       // 7680×4320
    Future16K    // 15360×8640 – 20-year horizon placeholder
};

struct Resolution {
    int width = 1920;
    int height = 1080;
    ResolutionPreset preset = ResolutionPreset::HD1080;

    static Resolution from_preset(ResolutionPreset p) noexcept {
        Resolution r;
        r.preset = p;
        switch (p) {
            case ResolutionPreset::HD720:    r.width = 1280; r.height = 720;  break;
            case ResolutionPreset::HD1080:   r.width = 1920; r.height = 1080; break;
            case ResolutionPreset::DCI2K:    r.width = 2048; r.height = 1080; break;
            case ResolutionPreset::UHD4K:    r.width = 3840; r.height = 2160; break;
            case ResolutionPreset::DCI4K:    r.width = 4096; r.height = 2160; break;
            case ResolutionPreset::UHD8K:    r.width = 7680; r.height = 4320; break;
            case ResolutionPreset::Future16K:r.width = 15360; r.height = 8640; break;
            default: break;
        }
        return r;
    }

    static Resolution parse(const std::string& s) {
        if (s == "720p" || s == "hd720" || s == "HD720") return from_preset(ResolutionPreset::HD720);
        if (s == "1080p" || s == "hd" || s == "HD1080") return from_preset(ResolutionPreset::HD1080);
        if (s == "2k" || s == "DCI2K") return from_preset(ResolutionPreset::DCI2K);
        if (s == "4k" || s == "uhd" || s == "UHD4K") return from_preset(ResolutionPreset::UHD4K);
        if (s == "dci4k" || s == "DCI4K") return from_preset(ResolutionPreset::DCI4K);
        if (s == "8k" || s == "UHD8K") return from_preset(ResolutionPreset::UHD8K);
        if (s == "16k" || s == "Future16K") return from_preset(ResolutionPreset::Future16K);
        // "WxH"
        auto x = s.find('x');
        if (x != std::string::npos) {
            Resolution r;
            r.width = std::stoi(s.substr(0, x));
            r.height = std::stoi(s.substr(x + 1));
            r.preset = ResolutionPreset::Custom;
            return r;
        }
        return from_preset(ResolutionPreset::HD1080);
    }

    int pixel_count() const noexcept { return width * height; }
    bool is_uhd_or_higher() const noexcept { return width >= 3840 || height >= 2160; }
};

// ---------------------------------------------------------------------------
// Tile-based rendering for high resolutions (CPU-friendly)
// ---------------------------------------------------------------------------
struct Tile {
    int x0 = 0, y0 = 0;   // top-left inclusive
    int x1 = 0, y1 = 0;   // bottom-right exclusive
    int width() const noexcept { return x1 - x0; }
    int height() const noexcept { return y1 - y0; }
};

struct TileGrid {
    int tile_w = 256;
    int tile_h = 256;
    std::vector<Tile> tiles;

    // Build a grid covering [0,width) × [0,height)
    static TileGrid make(int width, int height, int tile_size = 256) {
        TileGrid g;
        g.tile_w = tile_size;
        g.tile_h = tile_size;
        for (int y = 0; y < height; y += tile_size) {
            for (int x = 0; x < width; x += tile_size) {
                Tile t;
                t.x0 = x;
                t.y0 = y;
                t.x1 = std::min(x + tile_size, width);
                t.y1 = std::min(y + tile_size, height);
                g.tiles.push_back(t);
            }
        }
        return g;
    }

    size_t count() const noexcept { return tiles.size(); }
};

// ---------------------------------------------------------------------------
// Supersampling (SSAA) with box filter downsample
// ---------------------------------------------------------------------------
enum class SSAAFactor : uint8_t {
    None = 1,
    X2 = 2,
    X4 = 4
};

struct SSAAConfig {
    SSAAFactor factor = SSAAFactor::None;
    // When true, render at factor× resolution then box-filter down.
    bool enabled() const noexcept { return factor != SSAAFactor::None; }
    int scale() const noexcept { return static_cast<int>(factor); }
};

// Box-filter downsample from src (sw×sh) into dst (dw×dh).
// Assumes sw == dw * scale and sh == dh * scale, RGBA float.
inline void box_downsample(
    const float* src, int sw, int sh,
    float* dst, int dw, int dh,
    int scale) noexcept
{
    const int scale2 = scale * scale;
    for (int y = 0; y < dh; ++y) {
        for (int x = 0; x < dw; ++x) {
            float r = 0, g = 0, b = 0, a = 0;
            for (int j = 0; j < scale; ++j) {
                for (int i = 0; i < scale; ++i) {
                    int sx = x * scale + i;
                    int sy = y * scale + j;
                    const float* p = src + (sy * sw + sx) * 4;
                    r += p[0]; g += p[1]; b += p[2]; a += p[3];
                }
            }
            float* d = dst + (y * dw + x) * 4;
            d[0] = r / scale2;
            d[1] = g / scale2;
            d[2] = b / scale2;
            d[3] = a / scale2;
        }
    }
}

// ---------------------------------------------------------------------------
// Bloom mip-chain size helper (resolution-aware)
// ---------------------------------------------------------------------------
// Returns number of useful mip levels for a given frame size.
// Stops when min dimension < 8.
inline int bloom_mip_levels(int width, int height) noexcept {
    int levels = 1;
    int w = width, h = height;
    while (w > 8 && h > 8 && levels < 8) {
        w = (w + 1) / 2;
        h = (h + 1) / 2;
        ++levels;
    }
    return levels;
}

}  // namespace im
