// .cube LUT parser and framebuffer application contract tests
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.

#include "im/cube_lut.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>

static int failures=0;
#define CHECK(x) do{if(!(x)){std::cerr<<"FAIL: " #x " at "<<__LINE__<<"\n";++failures;}}while(0)
static bool near(float a,float b,float e=1e-5f){return std::fabs(a-b)<=e;}

int main(){
    {
        std::istringstream src(
            "# identity cube\nTITLE \"identity test\"\nLUT_3D_SIZE 2\n"
            "DOMAIN_MIN 0 0 0\nDOMAIN_MAX 1 1 1\n"
            "0 0 0\n1 0 0\n0 1 0\n1 1 0\n"
            "0 0 1\n1 0 1\n0 1 1\n1 1 1\n");
        auto lut=im::load_cube_lut(src);
        auto c=lut.sample({0.25f,0.5f,0.75f});
        CHECK(near(c.r,.25f)&&near(c.g,.5f)&&near(c.b,.75f));
    }
    {
        std::istringstream src(
            "LUT_3D_SIZE 2\nDOMAIN_MIN -1 -1 -1\nDOMAIN_MAX 1 1 1\n"
            "0 0 0\n1 0 0\n0 1 0\n1 1 0\n"
            "0 0 1\n1 0 1\n0 1 1\n1 1 1\n");
        auto lut=im::load_cube_lut(src);
        auto c=lut.sample({0.f,0.f,0.f});
        CHECK(near(c.r,.5f)&&near(c.g,.5f)&&near(c.b,.5f));
    }
    {
        std::istringstream src(
            "LUT_3D_SIZE 2\n"
            "0 0 0\n1 0 0\n0 1 0\n1 1 0\n"
            "0 0 1\n1 0 1\n0 1 1\n1 1 1\n");
        auto lut=im::load_cube_lut(src);
        ue::integration::Framebuffer fb(2,1);
        auto view=fb.full_view();
        float* row=view.row(0);
        row[0]=.2f;row[1]=.4f;row[2]=.6f;row[3]=.3f;
        row[4]=.8f;row[5]=.1f;row[6]=.5f;row[7]=.9f;
        CHECK(im::apply_cube_lut(view,lut));
        CHECK(near(row[0],.2f)&&near(row[1],.4f)&&near(row[2],.6f));
        CHECK(near(row[3],.3f)&&near(row[7],.9f));
        float* bad=view.row(0);
        bad[0]=.2f; bad[1]=.4f; bad[2]=.6f;
        bad[4]=std::numeric_limits<float>::quiet_NaN();
        const float preserved=bad[0];
        CHECK(!im::apply_cube_lut(view,lut));
        CHECK(bad[0]==preserved); // whole frame preflight prevents partial writes

    }
    {
        const std::string valid=
            "LUT_3D_SIZE 2\n"
            "0 0 0\n1 0 0\n0 1 0\n1 1 0\n"
            "0 0 1\n1 0 1\n0 1 1\n1 1 1\n";
        bool missing=false, short_data=false, one_d=false, nonfinite=false, oversized=false;
        try{std::istringstream s("0 0 0\n");(void)im::load_cube_lut(s);}catch(const std::runtime_error&){missing=true;}
        try{std::istringstream s("LUT_3D_SIZE 2\n0 0 0\n");(void)im::load_cube_lut(s);}catch(const std::runtime_error&){short_data=true;}
        try{std::istringstream s("LUT_1D_SIZE 2\n");(void)im::load_cube_lut(s);}catch(const std::runtime_error&){one_d=true;}
        try{std::istringstream s("LUT_3D_SIZE 2\nnan 0 0\n");(void)im::load_cube_lut(s);}catch(const std::runtime_error&){nonfinite=true;}
        try{std::istringstream s("LUT_3D_SIZE 130\n");(void)im::load_cube_lut(s);}catch(const std::runtime_error&){oversized=true;}
        CHECK(missing&&short_data&&one_d&&nonfinite&&oversized);
        std::istringstream ok(valid);CHECK(im::load_cube_lut(ok).valid());
    }
    if(failures)return 1;
    std::cout<<"All .cube LUT contract tests passed\n";
    return 0;
}
