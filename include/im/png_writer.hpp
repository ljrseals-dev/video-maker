#pragma once
// Unrealistic Video Maker – minimal 8/16-bit PNG writer (zero-dep path)
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// Uses stb_image_write if available, otherwise a tiny zlib-free uncompressed
// PNG path for 8-bit and a simple 16-bit path.
// MIT License.

#include "color_metadata.hpp"
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>

// Optional stb
#ifdef HAVE_STB_IMAGE_WRITE
#include "stb_image_write.h"
#endif

namespace im {

// CRC32 for PNG chunks (ISO 3309)
inline uint32_t png_crc32(const uint8_t* data, size_t len) {
    static uint32_t table[256];
    static bool init = false;
    if (!init) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
        init = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i)
        c = table[(c ^ data[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

inline void write_be32(FILE* f, uint32_t v) {
    uint8_t b[4] = {
        static_cast<uint8_t>((v >> 24) & 0xFF),
        static_cast<uint8_t>((v >> 16) & 0xFF),
        static_cast<uint8_t>((v >> 8) & 0xFF),
        static_cast<uint8_t>(v & 0xFF)
    };
    fwrite(b, 1, 4, f);
}

inline void write_chunk(FILE* f, const char type[4], const uint8_t* data, size_t len) {
    write_be32(f, static_cast<uint32_t>(len));
    fwrite(type, 1, 4, f);
    if (len) fwrite(data, 1, len, f);
    // CRC over type + data
    std::vector<uint8_t> buf(4 + len);
    memcpy(buf.data(), type, 4);
    if (len) memcpy(buf.data() + 4, data, len);
    write_be32(f, png_crc32(buf.data(), buf.size()));
}

// Minimal uncompressed 8-bit RGBA PNG (filter none, no zlib – store as raw
// for simplicity when no zlib; real production should use zlib DEFLATE).
// For zero-dep we write a valid but large PNG using the "no compression"
// path is not standard; instead we emit a simple PPM-like fallback note.
// Prefer stb when available.

struct PngWriterOptions {
    bool linear = false;          // true = write linear float→16-bit
    bool sixteen_bit = false;     // 16-bit per channel
    ColorMetadata metadata = ColorMetadata::sRGB();
    bool write_gamma_chunk = true;
    bool write_chromaticity = true;
};

// Convert linear float [0,∞) → 8-bit sRGB
inline uint8_t float_to_u8_srgb(float v) noexcept {
    v = std::max(0.0f, std::min(1.0f, v));
    float s = linear_to_srgb(v);
    return static_cast<uint8_t>(std::round(s * 255.0f));
}

// Linear float → 16-bit linear (or sRGB-encoded)
inline uint16_t float_to_u16(float v, bool as_srgb) noexcept {
    v = std::max(0.0f, std::min(1.0f, v));
    if (as_srgb) v = linear_to_srgb(v);
    return static_cast<uint16_t>(std::round(v * 65535.0f));
}

#ifdef HAVE_STB_IMAGE_WRITE
inline bool write_png_stb(const std::string& path,
                          const float* rgba, int w, int h,
                          const PngWriterOptions& opt) {
    if (opt.sixteen_bit) {
        std::vector<uint16_t> buf(static_cast<size_t>(w) * h * 4);
        for (int i = 0; i < w * h * 4; ++i) {
            buf[i] = float_to_u16(rgba[i], !opt.linear);
        }
        // stb does not natively write 16-bit PNG; fall through to our writer
        return false;
    }
    std::vector<uint8_t> buf(static_cast<size_t>(w) * h * 4);
    for (int i = 0; i < w * h; ++i) {
        buf[i * 4 + 0] = float_to_u8_srgb(rgba[i * 4 + 0]);
        buf[i * 4 + 1] = float_to_u8_srgb(rgba[i * 4 + 1]);
        buf[i * 4 + 2] = float_to_u8_srgb(rgba[i * 4 + 2]);
        buf[i * 4 + 3] = static_cast<uint8_t>(std::round(std::max(0.f, std::min(1.f, rgba[i * 4 + 3])) * 255.f));
    }
    return stbi_write_png(path.c_str(), w, h, 4, buf.data(), w * 4) != 0;
}
#endif

// Zero-dependency 8-bit PNG writer using zlib-free “stored” blocks is
// complex; for production we recommend HAVE_STB or libpng.
// Here we implement a correct 8-bit RGBA PNG with a minimal DEFLATE
// stored-block approach (no compression) so the file is always valid.

inline bool write_png_8bit(const std::string& path,
                           const uint8_t* rgba, int w, int h,
                           const PngWriterOptions& opt) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;

    // Signature
    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);

    // IHDR
    uint8_t ihdr[13];
    ihdr[0] = (w >> 24) & 0xFF; ihdr[1] = (w >> 16) & 0xFF;
    ihdr[2] = (w >> 8) & 0xFF;  ihdr[3] = w & 0xFF;
    ihdr[4] = (h >> 24) & 0xFF; ihdr[5] = (h >> 16) & 0xFF;
    ihdr[6] = (h >> 8) & 0xFF;  ihdr[7] = h & 0xFF;
    ihdr[8] = 8;   // bit depth
    ihdr[9] = 6;   // colour type RGBA
    ihdr[10] = 0;  // compression
    ihdr[11] = 0;  // filter
    ihdr[12] = 0;  // interlace
    write_chunk(f, "IHDR", ihdr, 13);

    // Optional gAMA (gamma 1/2.2 ≈ 45455)
    if (opt.write_gamma_chunk) {
        uint32_t gamma = 45455; // 1/2.2 * 100000
        uint8_t g[4] = {
            static_cast<uint8_t>((gamma >> 24) & 0xFF),
            static_cast<uint8_t>((gamma >> 16) & 0xFF),
            static_cast<uint8_t>((gamma >> 8) & 0xFF),
            static_cast<uint8_t>(gamma & 0xFF)
        };
        write_chunk(f, "gAMA", g, 4);
    }

    // cHRM for sRGB primaries (optional)
    if (opt.write_chromaticity) {
        // White x,y, R x,y, G x,y, B x,y  – each ×100000
        // D65 0.3127 0.3290, R 0.64 0.33, G 0.30 0.60, B 0.15 0.06
        uint32_t vals[8] = {
            31270, 32900, 64000, 33000, 30000, 60000, 15000, 6000
        };
        uint8_t c[32];
        for (int i = 0; i < 8; ++i) {
            c[i*4+0] = (vals[i] >> 24) & 0xFF;
            c[i*4+1] = (vals[i] >> 16) & 0xFF;
            c[i*4+2] = (vals[i] >> 8) & 0xFF;
            c[i*4+3] = vals[i] & 0xFF;
        }
        write_chunk(f, "cHRM", c, 32);
    }

    // IDAT – build raw scanlines (filter 0) then wrap in zlib stored blocks
    // For simplicity and zero-dep we use a single stored block (BTYPE=00).
    const size_t raw_len = static_cast<size_t>(h) * (1 + w * 4);
    std::vector<uint8_t> raw(raw_len);
    for (int y = 0; y < h; ++y) {
        raw[y * (1 + w * 4)] = 0; // filter none
        memcpy(&raw[y * (1 + w * 4) + 1], &rgba[y * w * 4], static_cast<size_t>(w) * 4);
    }

    // zlib header (CMF/FLG) + stored blocks
    std::vector<uint8_t> zbuf;
    zbuf.push_back(0x78); // CMF
    zbuf.push_back(0x01); // FLG (no dict, check bits)

    size_t pos = 0;
    while (pos < raw.size()) {
        size_t chunk = std::min(static_cast<size_t>(65535), raw.size() - pos);
        bool last = (pos + chunk >= raw.size());
        zbuf.push_back(last ? 0x01 : 0x00); // BFINAL | BTYPE=00
        uint16_t len = static_cast<uint16_t>(chunk);
        uint16_t nlen = ~len;
        zbuf.push_back(len & 0xFF);
        zbuf.push_back((len >> 8) & 0xFF);
        zbuf.push_back(nlen & 0xFF);
        zbuf.push_back((nlen >> 8) & 0xFF);
        zbuf.insert(zbuf.end(), raw.begin() + static_cast<long>(pos),
                    raw.begin() + static_cast<long>(pos + chunk));
        pos += chunk;
    }
    // Adler-32 of raw
    uint32_t adler = 1;
    uint32_t s1 = 1, s2 = 0;
    for (size_t i = 0; i < raw.size(); ++i) {
        s1 = (s1 + raw[i]) % 65521;
        s2 = (s2 + s1) % 65521;
    }
    adler = (s2 << 16) | s1;
    zbuf.push_back((adler >> 24) & 0xFF);
    zbuf.push_back((adler >> 16) & 0xFF);
    zbuf.push_back((adler >> 8) & 0xFF);
    zbuf.push_back(adler & 0xFF);

    write_chunk(f, "IDAT", zbuf.data(), zbuf.size());

    // IEND
    write_chunk(f, "IEND", nullptr, 0);
    fclose(f);
    return true;
}

// Public entry point: float linear RGBA → PNG
inline bool write_png(const std::string& path,
                      const float* rgba, int w, int h,
                      const PngWriterOptions& opt = {}) {
#ifdef HAVE_STB_IMAGE_WRITE
    if (!opt.sixteen_bit) {
        if (write_png_stb(path, rgba, w, h, opt)) return true;
    }
#endif
    // 8-bit path
    std::vector<uint8_t> u8(static_cast<size_t>(w) * h * 4);
    for (int i = 0; i < w * h; ++i) {
        if (opt.linear) {
            // still encode as sRGB for display unless pure linear requested
            u8[i*4+0] = float_to_u8_srgb(rgba[i*4+0]);
            u8[i*4+1] = float_to_u8_srgb(rgba[i*4+1]);
            u8[i*4+2] = float_to_u8_srgb(rgba[i*4+2]);
        } else {
            u8[i*4+0] = float_to_u8_srgb(rgba[i*4+0]);
            u8[i*4+1] = float_to_u8_srgb(rgba[i*4+1]);
            u8[i*4+2] = float_to_u8_srgb(rgba[i*4+2]);
        }
        u8[i*4+3] = static_cast<uint8_t>(std::round(std::max(0.f, std::min(1.f, rgba[i*4+3])) * 255.f));
    }
    return write_png_8bit(path, u8.data(), w, h, opt);
}

// 16-bit PNG (big-endian samples) – for linear/ACEScg archives
inline bool write_png_16(const std::string& path,
                         const float* rgba, int w, int h,
                         bool encode_srgb = false) {
    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;

    static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);

    uint8_t ihdr[13];
    ihdr[0] = (w >> 24) & 0xFF; ihdr[1] = (w >> 16) & 0xFF;
    ihdr[2] = (w >> 8) & 0xFF;  ihdr[3] = w & 0xFF;
    ihdr[4] = (h >> 24) & 0xFF; ihdr[5] = (h >> 16) & 0xFF;
    ihdr[6] = (h >> 8) & 0xFF;  ihdr[7] = h & 0xFF;
    ihdr[8] = 16;  // bit depth
    ihdr[9] = 6;   // RGBA
    ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
    write_chunk(f, "IHDR", ihdr, 13);

    // Raw 16-bit big-endian scanlines
    const size_t raw_len = static_cast<size_t>(h) * (1 + w * 8);
    std::vector<uint8_t> raw(raw_len);
    size_t off = 0;
    for (int y = 0; y < h; ++y) {
        raw[off++] = 0; // filter
        for (int x = 0; x < w; ++x) {
            const float* p = rgba + (y * w + x) * 4;
            for (int c = 0; c < 4; ++c) {
                uint16_t v = float_to_u16(p[c], encode_srgb && c < 3);
                raw[off++] = (v >> 8) & 0xFF;
                raw[off++] = v & 0xFF;
            }
        }
    }

    // zlib stored
    std::vector<uint8_t> zbuf;
    zbuf.push_back(0x78); zbuf.push_back(0x01);
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t chunk = std::min(static_cast<size_t>(65535), raw.size() - pos);
        bool last = (pos + chunk >= raw.size());
        zbuf.push_back(last ? 0x01 : 0x00);
        uint16_t len = static_cast<uint16_t>(chunk);
        uint16_t nlen = ~len;
        zbuf.push_back(len & 0xFF); zbuf.push_back((len >> 8) & 0xFF);
        zbuf.push_back(nlen & 0xFF); zbuf.push_back((nlen >> 8) & 0xFF);
        zbuf.insert(zbuf.end(), raw.begin() + pos, raw.begin() + pos + chunk);
        pos += chunk;
    }
    uint32_t s1 = 1, s2 = 0;
    for (size_t i = 0; i < raw.size(); ++i) {
        s1 = (s1 + raw[i]) % 65521;
        s2 = (s2 + s1) % 65521;
    }
    uint32_t adler = (s2 << 16) | s1;
    zbuf.push_back((adler >> 24) & 0xFF);
    zbuf.push_back((adler >> 16) & 0xFF);
    zbuf.push_back((adler >> 8) & 0xFF);
    zbuf.push_back(adler & 0xFF);

    write_chunk(f, "IDAT", zbuf.data(), zbuf.size());
    write_chunk(f, "IEND", nullptr, 0);
    fclose(f);
    return true;
}

}  // namespace im
