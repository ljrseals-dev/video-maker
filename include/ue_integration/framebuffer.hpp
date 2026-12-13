#pragma once
// Unified rendering contract for Unrealistic Video Maker.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.
#include "im/color_metadata.hpp"
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <utility>
#include <vector>

namespace ue::integration {
inline std::size_t checked_multiply(std::size_t a, std::size_t b, const char* what) {
    if (b && a > std::numeric_limits<std::size_t>::max() / b)
        throw std::overflow_error(what);
    return a * b;
}
enum class PixelFormat : std::uint8_t { RGBA32F };
constexpr std::size_t bytes_per_pixel(PixelFormat f) noexcept {
    return f == PixelFormat::RGBA32F ? 4u * sizeof(float) : 0u;
}
struct FramebufferView {
    float* data = nullptr;
    std::uint32_t width = 0, height = 0, origin_x = 0, origin_y = 0;
    std::uint32_t frame_width = 0, frame_height = 0;
    std::size_t byte_stride = 0, storage_bytes = 0;
    PixelFormat format = PixelFormat::RGBA32F;
    bool valid() const noexcept {
        const std::size_t bpp = bytes_per_pixel(format);
        if (!data || !width || !height || !frame_width || !frame_height || !bpp) return false;
        if (origin_x > frame_width || origin_y > frame_height ||
            width > frame_width-origin_x || height > frame_height-origin_y) return false;
        if (frame_width > std::numeric_limits<std::size_t>::max()/bpp ||
            width > std::numeric_limits<std::size_t>::max()/bpp) return false;
        if (byte_stride < static_cast<std::size_t>(frame_width)*bpp) return false;
        const std::size_t row_bytes = static_cast<std::size_t>(width)*bpp;
        const std::size_t rows = static_cast<std::size_t>(height-1);
        if (rows && byte_stride > (std::numeric_limits<std::size_t>::max()-row_bytes)/rows) return false;
        return storage_bytes >= rows*byte_stride+row_bytes;
    }
    float* row(std::uint32_t y) const {
        if (!valid() || y >= height) throw std::out_of_range("FramebufferView row outside view");
        auto* bytes = reinterpret_cast<std::uint8_t*>(data);
        return reinterpret_cast<float*>(bytes + static_cast<std::size_t>(y)*byte_stride);
    }
};
class Framebuffer {
public:
    Framebuffer(std::uint32_t w, std::uint32_t h,
                im::ColorMetadata metadata = im::ColorMetadata::ACEScg_Linear())
        : width_(w), height_(h), metadata_(std::move(metadata)) {
        if (!w || !h) throw std::invalid_argument("Framebuffer dimensions must be positive");
        const auto pixels = checked_multiply(static_cast<std::size_t>(w), h, "Pixel count overflow");
        const auto samples = checked_multiply(pixels, 4u, "Sample count overflow");
        (void)checked_multiply(samples, sizeof(float), "Framebuffer byte size overflow");
        if (samples > pixels_.max_size()) throw std::length_error("Framebuffer exceeds vector maximum size");
        pixels_.resize(samples, 0.0f);
    }
    FramebufferView full_view() {
        const auto stride = checked_multiply(width_, bytes_per_pixel(PixelFormat::RGBA32F), "Stride overflow");
        const auto bytes = checked_multiply(pixels_.size(), sizeof(float), "Storage size overflow");
        return {pixels_.data(), width_, height_, 0, 0, width_, height_, stride, bytes, PixelFormat::RGBA32F};
    }
    FramebufferView tile_view(std::uint32_t x, std::uint32_t y,
                              std::uint32_t w, std::uint32_t h) {
        if (!w || !h || x > width_ || y > height_ || w > width_-x || h > height_-y)
            throw std::out_of_range("Tile bounds exceed framebuffer dimensions");
        const auto pixel_offset = checked_multiply(y, width_, "Tile row offset overflow") + x;
        const auto sample_offset = checked_multiply(pixel_offset, 4u, "Tile sample offset overflow");
        const auto byte_offset = checked_multiply(sample_offset, sizeof(float), "Tile byte offset overflow");
        const auto total_bytes = checked_multiply(pixels_.size(), sizeof(float), "Storage size overflow");
        if (byte_offset > total_bytes) throw std::out_of_range("Tile origin exceeds storage");
        const auto stride = checked_multiply(width_, bytes_per_pixel(PixelFormat::RGBA32F), "Stride overflow");
        auto* base = reinterpret_cast<std::uint8_t*>(pixels_.data());
        FramebufferView v{reinterpret_cast<float*>(base+byte_offset), w, h, x, y, width_, height_,
                          stride, total_bytes-byte_offset, PixelFormat::RGBA32F};
        if (!v.valid()) throw std::logic_error("Constructed tile view is invalid");
        return v;
    }
    std::uint32_t width() const noexcept { return width_; }
    std::uint32_t height() const noexcept { return height_; }
    const im::ColorMetadata& metadata() const noexcept { return metadata_; }
    const std::vector<float>& pixels() const noexcept { return pixels_; }
private:
    std::uint32_t width_, height_;
    im::ColorMetadata metadata_;
    std::vector<float> pixels_;
};
} // namespace ue::integration
