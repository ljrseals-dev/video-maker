// Scene-linear grading, palette and 3D LUT contract tests
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.

#include "im/color_grade.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL: " #x << " at " << __LINE__ << "\n"; ++failures; } } while (0)

static bool near(float a, float b, float eps = 1e-5f) {
    return std::fabs(a - b) <= eps;
}

int main() {
    {
        float rgba[] = {-0.025f, 0.5f, 1.25f, 0.37f};
        CHECK(im::apply_grade(rgba, 1, im::GradeParams{}));
        CHECK(near(rgba[0], -0.025f) && near(rgba[1], 0.5f));
        CHECK(near(rgba[2], 1.25f)); // identity preserves HDR values
        CHECK(near(rgba[3], 0.37f)); // alpha is untouched
    }
    {
        float rgba[] = {0.25f, 0.5f, 1.5f, 0.8f};
        im::GradeParams p;
        p.exposure_stops = 1.0f;
        CHECK(im::apply_grade(rgba, 1, p));
        CHECK(near(rgba[0], 0.5f) && near(rgba[1], 1.0f));
        CHECK(near(rgba[2], 3.0f) && near(rgba[3], 0.8f));
    }
    {
        float rgba[] = {0.2f, 0.3f, 0.4f, 0.6f};
        const auto a = im::palette_warm_fade();
        const auto b = im::palette_cool_dusk();
        float warm[] = {rgba[0],rgba[1],rgba[2],rgba[3]};
        float cool[] = {rgba[0],rgba[1],rgba[2],rgba[3]};
        CHECK(im::apply_grade(warm, 1, a.grade));
        CHECK(im::apply_grade(cool, 1, b.grade));
        CHECK(std::isfinite(warm[0]) && std::isfinite(cool[2]));
        CHECK(!near(warm[0], cool[0], 1e-4f));
    }
    {
        im::GradeParams a, b;
        a.exposure_stops = 0.0f; b.exposure_stops = 2.0f;
        const auto mid = im::interpolate_grade(a, b, 0.5f);
        CHECK(near(mid.exposure_stops, 1.0f));
        CHECK(near(im::interpolate_grade(a,b,-1.0f).exposure_stops, 0.0f));
        CHECK(near(im::interpolate_grade(a,b,2.0f).exposure_stops, 2.0f));
    }
    {
        std::vector<im::Color3f> identity;
        for (int z=0; z<2; ++z)
            for (int y=0; y<2; ++y)
                for (int x=0; x<2; ++x)
                    identity.push_back({static_cast<float>(x),static_cast<float>(y),static_cast<float>(z)});
        im::Lut3D lut(2, identity);
        CHECK(lut.valid());
        const auto v = lut.sample({0.25f,0.5f,0.75f});
        CHECK(near(v.r,0.25f) && near(v.g,0.5f) && near(v.b,0.75f));
        float rgba[] = {0.25f,0.5f,0.75f,0.4f};
        CHECK(im::apply_lut(rgba,1,lut));
        CHECK(near(rgba[0],0.25f) && near(rgba[1],0.5f) && near(rgba[2],0.75f));
        CHECK(near(rgba[3],0.4f));
        float hdr[] = {2.0f,1.0f,0.5f,1.0f};
        CHECK(im::apply_lut(hdr,1,lut));
        CHECK(near(hdr[0],2.0f) && near(hdr[1],1.0f) && near(hdr[2],0.5f));
    }
    {
        bool bad_edge = false, bad_size = false, bad_nan = false;
        try { im::Lut3D bad(1, {}); } catch (const std::invalid_argument&) { bad_edge = true; }
        try { im::Lut3D bad(2, {}); } catch (const std::invalid_argument&) { bad_size = true; }
        std::vector<im::Color3f> values(8);
        values[0].r = std::numeric_limits<float>::quiet_NaN();
        try { im::Lut3D bad(2, values); } catch (const std::invalid_argument&) { bad_nan = true; }
        CHECK(bad_edge && bad_size && bad_nan);
        im::GradeParams invalid; invalid.gamma = 0.0f;
        float pixel[] = {0.2f,0.3f,0.4f,1.0f};
        CHECK(!im::apply_grade(pixel,1,invalid));
        float invalid_frame[] = {0.2f,0.3f,0.4f,1.f,
            std::numeric_limits<float>::quiet_NaN(),0.2f,0.3f,1.f};
        const float original_first = invalid_frame[0];
        CHECK(!im::apply_grade(invalid_frame,2,im::GradeParams{}));
        CHECK(invalid_frame[0] == original_first); // no partial mutation

    }
    {
        float pixels[] = {0.1f,0.2f,0.3f,1.f, 0.4f,0.5f,0.6f,1.f};
        float first[8], second[8];
        for (int i=0;i<8;++i) first[i]=second[i]=pixels[i];
        const auto grade = im::palette_warm_fade().grade;
        CHECK(im::apply_grade(first,2,grade));
        CHECK(im::apply_grade(second,2,grade));
        for (int i=0;i<8;++i) CHECK(first[i] == second[i]);
    }
    if (failures) return 1;
    std::cout << "All scene-linear colour grading tests passed.\n";
    return 0;
}
