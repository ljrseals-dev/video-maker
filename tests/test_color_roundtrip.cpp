// Colour & PNG round-trip tests
// Author: Lewis James Seals Jr. (@ljrseals-dev)
#include "im/color_metadata.hpp"
#include "im/png_writer.hpp"
#include <iostream>
#include <vector>
#include <cmath>
#include <cstdlib>
#include <cstdio>

using namespace im;

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { std::cerr << "FAIL: " #cond " at " << __LINE__ << "\n"; ++failures; } \
} while (0)

void test_aces_roundtrip() {
    // linear → ACEScg → linear should be near identity
    Mat3 to_aces = primaries_to_primaries(ColorPrimaries::sRGB, ColorPrimaries::ACEScg);
    Mat3 back    = primaries_to_primaries(ColorPrimaries::ACEScg, ColorPrimaries::sRGB);
    Mat3 round   = mul(back, to_aces);

    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            float expected = (i == j) ? 1.0f : 0.0f;
            CHECK(std::fabs(round[i][j] - expected) < 1e-4f);
        }
}

void test_transfer_roundtrip() {
    for (float v : {0.0f, 0.001f, 0.18f, 0.5f, 0.8f, 1.0f}) {
        float e = linear_to_srgb(v);
        float b = srgb_to_linear(e);
        CHECK(std::fabs(b - v) < 1e-5f);
    }
    // PQ
    for (float L : {0.1f, 1.0f, 10.0f, 100.0f, 1000.0f}) {
        float n = linear_to_pq(L);
        float back = pq_to_linear(n);
        CHECK(std::fabs(back - L) / std::max(L, 1e-6f) < 1e-4f);
    }
}

void test_png_8bit() {
    const int w = 32, h = 16;
    std::vector<float> rgba(w * h * 4);
    for (int i = 0; i < w * h; ++i) {
        rgba[i*4+0] = 0.18f;
        rgba[i*4+1] = 0.25f;
        rgba[i*4+2] = 0.40f;
        rgba[i*4+3] = 1.0f;
    }
    const char* path = "test_roundtrip.png";
    CHECK(write_png(path, rgba.data(), w, h));
    // We only verify that a file was written; full decode would need a reader.
    FILE* f = fopen(path, "rb");
    CHECK(f != nullptr);
    if (f) {
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fclose(f);
        CHECK(sz > 100);
        std::remove(path);
    }
}

void test_png_16bit() {
    const int w = 16, h = 8;
    std::vector<float> rgba(w * h * 4, 0.5f);
    const char* path = "test_16.png";
    CHECK(write_png_16(path, rgba.data(), w, h, false));
    FILE* f = fopen(path, "rb");
    CHECK(f != nullptr);
    if (f) {
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fclose(f);
        CHECK(sz > 50);
        std::remove(path);
    }
}

int main() {
    test_aces_roundtrip();
    test_transfer_roundtrip();
    test_png_8bit();
    test_png_16bit();
    if (failures) {
        std::cerr << failures << " failure(s)\n";
        return 1;
    }
    std::cout << "All colour / PNG tests passed\n";
    return 0;
}
