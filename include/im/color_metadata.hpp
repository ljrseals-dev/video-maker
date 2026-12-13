#pragma once
// Unrealistic Video Maker – Colour metadata & conversion matrices
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. Preserve this header.
//
// All colour math stays in linear scene-referred space until the final
// display transform. Matrices are compile-time where possible.

#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace im {

// ---------------------------------------------------------------------------
// Primaries / transfer / matrix enums (ISO / ITU / SMPTE naming)
// ---------------------------------------------------------------------------
enum class ColorPrimaries : uint8_t {
    Unknown = 0,
    sRGB = 1,          // BT.709 primaries, D65 (Rec.709 shares chromaticities)
    Rec709 = 2,        // distinct metadata tag; same matrix as sRGB
    Rec2020 = 9,       // BT.2020
    DCI_P3 = 11,       // DCI-P3 (theater, D60-ish; we use D65 variant)
    Display_P3 = 12,   // Apple Display P3 (D65)
    ACEScg = 13,       // AP1
    ACES2065_1 = 14,   // AP0
    XYZ = 15
};

enum class TransferFunction : uint8_t {
    Unknown = 0,
    Linear = 1,
    sRGB = 2,          // IEC 61966-2-1
    Rec709 = 3,        // BT.709 (≈ gamma 2.2 with linear toe)
    Gamma22 = 4,
    Gamma24 = 5,
    PQ = 16,           // ST.2084 / BT.2100 PQ
    HLG = 18,          // BT.2100 HLG
    ACES_CC = 20,      // log encoding used in some ACES pipelines
    ACES_CCT = 21
};

enum class MatrixCoefficients : uint8_t {
    Identity = 0,      // RGB / GBR
    BT709 = 1,
    Unspecified = 2,
    FCC = 4,
    BT470BG = 5,
    SMPTE170M = 6,
    BT2020_NCL = 9,
    BT2020_CL = 10,
    YCgCo = 8
};

// ---------------------------------------------------------------------------
// Mastering display (ST.2086) – future-proof for 4000-nit+ panels
// ---------------------------------------------------------------------------
struct Chromaticity { float x = 0.f, y = 0.f; };

struct MasteringDisplay {
    Chromaticity r{0.708f, 0.292f};   // Rec.2020 defaults
    Chromaticity g{0.170f, 0.797f};
    Chromaticity b{0.131f, 0.046f};
    Chromaticity wp{0.3127f, 0.3290f};
    float min_nits = 0.0001f;
    float max_nits = 1000.0f;        // 20-year horizon often targets 4000
};

// ---------------------------------------------------------------------------
// Mastering / content light level (HDR10-style)
// ---------------------------------------------------------------------------
struct ColorMetadata {
    ColorPrimaries primaries = ColorPrimaries::sRGB;
    TransferFunction transfer = TransferFunction::sRGB;
    MatrixCoefficients matrix = MatrixCoefficients::BT709;

    // Mastering display luminance (nits). 0 = unspecified.
    // Prefer mastering.max_nits / mastering.min_nits when set.
    float mastering_min_nits = 0.0f;
    float mastering_max_nits = 0.0f;   // e.g. 1000, 4000, 10000
    MasteringDisplay mastering{};

    // Content light level (MaxCLL / MaxFALL) – frame or sequence.
    float max_cll = 0.0f;
    float max_fall = 0.0f;

    // Optional human-readable description for JSON sidecar.
    std::string description;

    // Convenience factories
    static ColorMetadata sRGB() noexcept {
        ColorMetadata m;
        m.primaries = ColorPrimaries::sRGB;
        m.transfer = TransferFunction::sRGB;
        m.matrix = MatrixCoefficients::BT709;
        m.mastering_max_nits = 100.0f;
        m.description = "sRGB / Rec.709 SDR";
        return m;
    }

    static ColorMetadata Rec2020_PQ(float max_nits = 1000.0f) noexcept {
        ColorMetadata m;
        m.primaries = ColorPrimaries::Rec2020;
        m.transfer = TransferFunction::PQ;
        m.matrix = MatrixCoefficients::BT2020_NCL;
        m.mastering_min_nits = 0.0001f;
        m.mastering_max_nits = max_nits;
        m.mastering.min_nits = 0.0001f;
        m.mastering.max_nits = max_nits;
        m.description = "Rec.2020 PQ HDR10";
        return m;
    }

    static ColorMetadata ACEScg_Linear() noexcept {
        ColorMetadata m;
        m.primaries = ColorPrimaries::ACEScg;
        m.transfer = TransferFunction::Linear;
        m.matrix = MatrixCoefficients::Identity;
        m.description = "ACEScg linear (AP1)";
        return m;
    }

    static ColorMetadata ACES2065_1() noexcept {
        ColorMetadata m;
        m.primaries = ColorPrimaries::ACES2065_1;
        m.transfer = TransferFunction::Linear;
        m.matrix = MatrixCoefficients::Identity;
        m.description = "ACES2065-1 (AP0) master";
        return m;
    }
};

// ---------------------------------------------------------------------------
// 3×3 matrix helpers (row-major)
// ---------------------------------------------------------------------------
using Mat3 = std::array<std::array<float, 3>, 3>;

inline Mat3 mul(const Mat3& a, const Mat3& b) noexcept {
    Mat3 r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j)
            r[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
    return r;
}

inline void apply(const Mat3& m, float& r, float& g, float& b) noexcept {
    float x = r, y = g, z = b;
    r = m[0][0] * x + m[0][1] * y + m[0][2] * z;
    g = m[1][0] * x + m[1][1] * y + m[1][2] * z;
    b = m[2][0] * x + m[2][1] * y + m[2][2] * z;
}

// ---------------------------------------------------------------------------
// Chromaticity → XYZ (D65 white) helpers
// ---------------------------------------------------------------------------
// Standard D65 white point
constexpr float D65_X = 0.95047f;
constexpr float D65_Y = 1.00000f;
constexpr float D65_Z = 1.08883f;

// Rec.709 / sRGB primaries (x,y)
constexpr float REC709_R_x = 0.640f, REC709_R_y = 0.330f;
constexpr float REC709_G_x = 0.300f, REC709_G_y = 0.600f;
constexpr float REC709_B_x = 0.150f, REC709_B_y = 0.060f;

// Rec.2020
constexpr float REC2020_R_x = 0.708f, REC2020_R_y = 0.292f;
constexpr float REC2020_G_x = 0.170f, REC2020_G_y = 0.797f;
constexpr float REC2020_B_x = 0.131f, REC2020_B_y = 0.046f;

// DCI-P3 (D65 adapted)
constexpr float P3_R_x = 0.680f, P3_R_y = 0.320f;
constexpr float P3_G_x = 0.265f, P3_G_y = 0.690f;
constexpr float P3_B_x = 0.150f, P3_B_y = 0.060f;

// ACEScg (AP1) – approximate for matrix construction
// Full ACES matrices are taken from AMPAS aces-dev (same source as tonemap.hpp)

// Precomputed RGB→XYZ matrices (D65) – derived offline, commented for audit.
// Source: ITU-R BT.709 / BT.2020 / SMPTE EG 432-1 + Bradford adaptation notes.

// sRGB / Rec.709 RGB → XYZ
constexpr Mat3 M_sRGB_to_XYZ = {{
    {{0.4124564f, 0.3575761f, 0.1804375f}},
    {{0.2126729f, 0.7151522f, 0.0721750f}},
    {{0.0193339f, 0.1191920f, 0.9503041f}}
}};

// XYZ → sRGB
constexpr Mat3 M_XYZ_to_sRGB = {{
    {{ 3.2404542f, -1.5371385f, -0.4985314f}},
    {{-0.9692660f,  1.8760108f,  0.0415560f}},
    {{ 0.0556434f, -0.2040259f,  1.0572252f}}
}};

// Rec.2020 RGB → XYZ
constexpr Mat3 M_Rec2020_to_XYZ = {{
    {{0.6369580f, 0.1446169f, 0.1688558f}},
    {{0.2627002f, 0.6779981f, 0.0593017f}},
    {{0.0000000f, 0.0280727f, 1.0609851f}}
}};

// XYZ → Rec.2020
constexpr Mat3 M_XYZ_to_Rec2020 = {{
    {{ 1.7166512f, -0.3556708f, -0.2533663f}},
    {{-0.6666844f,  1.6164812f,  0.0157685f}},
    {{ 0.0176399f, -0.0427706f,  0.9421031f}}
}};

// Display-P3 → XYZ (D65)
constexpr Mat3 M_P3_to_XYZ = {{
    {{0.4865709f, 0.2656677f, 0.1982173f}},
    {{0.2289746f, 0.6917385f, 0.0792869f}},
    {{0.0000000f, 0.0451134f, 1.0439444f}}
}};

// XYZ → Display-P3
constexpr Mat3 M_XYZ_to_P3 = {{
    {{ 2.4934969f, -0.9313836f, -0.4027108f}},
    {{-0.8294890f,  1.7626641f,  0.0236247f}},
    {{ 0.0358458f, -0.0761724f,  0.9568845f}}
}};

// ACES AP0 (ACES2065-1) ↔ XYZ (from AMPAS)
// AP0 → XYZ
constexpr Mat3 M_AP0_to_XYZ = {{
    {{0.9525524f, 0.0000000f, 0.0000937f}},
    {{0.3439664f, 0.7281661f, -0.0721325f}},
    {{0.0000000f, 0.0000000f, 1.0088252f}}
}};

// XYZ → AP0
constexpr Mat3 M_XYZ_to_AP0 = {{
    {{ 1.0498110f,  0.0000000f, -0.0000975f}},
    {{-0.4959030f,  1.3733130f,  0.0982400f}},
    {{ 0.0000000f,  0.0000000f,  0.9912520f}}
}};

// ACEScg (AP1) ↔ XYZ (AMPAS)
constexpr Mat3 M_AP1_to_XYZ = {{
    {{0.6624542f, 0.1340042f, 0.1561877f}},
    {{0.2722287f, 0.6740818f, 0.0536895f}},
    {{-0.0055746f, 0.0040609f, 1.0103391f}}
}};

constexpr Mat3 M_XYZ_to_AP1 = {{
    {{ 1.6410234f, -0.3248033f, -0.2364247f}},
    {{-0.6636629f,  1.6153316f,  0.0167563f}},
    {{ 0.0117219f, -0.0082844f,  0.9883949f}}
}};

// Convenience: source primaries → destination primaries via XYZ
inline Mat3 primaries_to_primaries(ColorPrimaries src, ColorPrimaries dst) noexcept {
    if (src == dst) {
        return {{{1,0,0},{0,1,0},{0,0,1}}};
    }
    Mat3 to_xyz{}, from_xyz{};
    switch (src) {
        case ColorPrimaries::sRGB:
        case ColorPrimaries::Rec709: to_xyz = M_sRGB_to_XYZ; break;
        case ColorPrimaries::Rec2020: to_xyz = M_Rec2020_to_XYZ; break;
        case ColorPrimaries::DCI_P3:
        case ColorPrimaries::Display_P3: to_xyz = M_P3_to_XYZ; break;
        case ColorPrimaries::ACEScg: to_xyz = M_AP1_to_XYZ; break;
        case ColorPrimaries::ACES2065_1: to_xyz = M_AP0_to_XYZ; break;
        default: to_xyz = M_sRGB_to_XYZ; break;
    }
    switch (dst) {
        case ColorPrimaries::sRGB:
        case ColorPrimaries::Rec709: from_xyz = M_XYZ_to_sRGB; break;
        case ColorPrimaries::Rec2020: from_xyz = M_XYZ_to_Rec2020; break;
        case ColorPrimaries::DCI_P3:
        case ColorPrimaries::Display_P3: from_xyz = M_XYZ_to_P3; break;
        case ColorPrimaries::ACEScg: from_xyz = M_XYZ_to_AP1; break;
        case ColorPrimaries::ACES2065_1: from_xyz = M_XYZ_to_AP0; break;
        default: from_xyz = M_XYZ_to_sRGB; break;
    }
    return mul(from_xyz, to_xyz);
}

// ---------------------------------------------------------------------------
// Transfer functions (linear ↔ encoded)
// ---------------------------------------------------------------------------
inline float linear_to_srgb(float v) noexcept {
    if (v <= 0.0031308f) return 12.92f * v;
    return 1.055f * std::pow(v, 1.0f / 2.4f) - 0.055f;
}

inline float srgb_to_linear(float v) noexcept {
    if (v <= 0.04045f) return v / 12.92f;
    return std::pow((v + 0.055f) / 1.055f, 2.4f);
}

// ST.2084 PQ (absolute, L in nits, normalised by 10000)
inline float linear_to_pq(float L, float max_nits = 10000.0f) noexcept {
    const float m1 = 0.1593017578125f;   // 2610/16384
    const float m2 = 78.84375f;          // 2523/32
    const float c1 = 0.8359375f;         // 3424/4096
    const float c2 = 18.8515625f;        // 2413/128
    const float c3 = 18.6875f;           // 2392/128
    float Y = std::max(0.0f, L / max_nits);
    float Ym = std::pow(Y, m1);
    return std::pow((c1 + c2 * Ym) / (1.0f + c3 * Ym), m2);
}

inline float pq_to_linear(float N, float max_nits = 10000.0f) noexcept {
    const float m1 = 0.1593017578125f;
    const float m2 = 78.84375f;
    const float c1 = 0.8359375f;
    const float c2 = 18.8515625f;
    const float c3 = 18.6875f;
    float Np = std::pow(std::max(0.0f, N), 1.0f / m2);
    float num = std::max(0.0f, Np - c1);
    float den = c2 - c3 * Np;
    float Y = std::pow(num / den, 1.0f / m1);
    return Y * max_nits;
}

// HLG (BT.2100) – scene-referred form (simplified)
inline float linear_to_hlg(float L, float Lw = 1000.0f) noexcept {
    // Normalise to [0,1] peak
    float E = std::max(0.0f, L / Lw);
    const float a = 0.17883277f;
    const float b = 0.28466892f;
    const float c = 0.55991073f;
    if (E <= 1.0f / 12.0f)
        return std::sqrt(3.0f * E);
    return a * std::log(12.0f * E - b) + c;
}

// ---------------------------------------------------------------------------
// JSON sidecar helper (minimal, no external JSON lib)
// ---------------------------------------------------------------------------
inline std::string to_json(const ColorMetadata& m) {
    auto prim = [](ColorPrimaries p) -> const char* {
        switch (p) {
            case ColorPrimaries::sRGB: return "sRGB";
            case ColorPrimaries::Rec2020: return "Rec2020";
            case ColorPrimaries::DCI_P3: return "DCI-P3";
            case ColorPrimaries::Display_P3: return "Display-P3";
            case ColorPrimaries::ACEScg: return "ACEScg";
            case ColorPrimaries::ACES2065_1: return "ACES2065-1";
            default: return "Unknown";
        }
    };
    auto tf = [](TransferFunction t) -> const char* {
        switch (t) {
            case TransferFunction::Linear: return "Linear";
            case TransferFunction::sRGB: return "sRGB";
            case TransferFunction::Rec709: return "Rec709";
            case TransferFunction::Gamma22: return "Gamma2.2";
            case TransferFunction::Gamma24: return "Gamma2.4";
            case TransferFunction::PQ: return "PQ";
            case TransferFunction::HLG: return "HLG";
            default: return "Unknown";
        }
    };
    std::string s = "{\n";
    s += "  \"primaries\": \"" + std::string(prim(m.primaries)) + "\",\n";
    s += "  \"transfer\": \"" + std::string(tf(m.transfer)) + "\",\n";
    s += "  \"mastering_min_nits\": " + std::to_string(m.mastering_min_nits) + ",\n";
    s += "  \"mastering_max_nits\": " + std::to_string(m.mastering_max_nits) + ",\n";
    s += "  \"max_cll\": " + std::to_string(m.max_cll) + ",\n";
    s += "  \"max_fall\": " + std::to_string(m.max_fall) + ",\n";
    s += "  \"description\": \"" + m.description + "\"\n";
    s += "}\n";
    return s;
}

}  // namespace im
