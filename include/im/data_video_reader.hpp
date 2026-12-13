// Unrealistic Video Maker — PGM Y-plane reader.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License.
#pragma once
#include "im/data_video_packer.hpp"
#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>
namespace im::data_video {
inline bool pgm_token(std::istream& in, std::string& token, char* terminator = nullptr) {
    token.clear();
    char c = 0;
    while (in.get(c)) {
        if (c == '#') {
            std::string comment;
            std::getline(in, comment);
            continue;
        }
        if (!std::isspace(static_cast<unsigned char>(c))) {
            token.push_back(c);
            break;
        }
    }
    if (token.empty()) return false;
    while (in.get(c)) {
        if (std::isspace(static_cast<unsigned char>(c))) {
            if (terminator) *terminator = c;
            return true;
        }
        if (c == '#') {
            std::string comment;
            std::getline(in, comment);
            return true;
        }
        token.push_back(c);
    }
    return !token.empty();
}
inline bool pgm_unsigned(const std::string& token, unsigned long& value) {
    try {
        std::size_t consumed = 0;
        value = std::stoul(token, &consumed, 10);
        return consumed == token.size();
    } catch (...) {
        return false;
    }
}
inline bool read_pgm_y(const std::filesystem::path& path, std::vector<std::uint8_t>& pixels) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::string magic, width, height, max_value;
    char max_terminator = 0;
    if (!pgm_token(in, magic) || !pgm_token(in, width) ||
        !pgm_token(in, height) || !pgm_token(in, max_value, &max_terminator) ||
        magic != "P5") return false;

    unsigned long w = 0, h = 0, max = 0;
    if (!pgm_unsigned(width, w) || !pgm_unsigned(height, h) ||
        !pgm_unsigned(max_value, max) ||
        w != frame_width || h != frame_height || max != 255 ||
        max_terminator == 0) return false;

    // CRLF is one logical line ending. Consume the LF paired with the CR;
    // do not skip arbitrary whitespace because the first pixel may be 0x0A.
    if (max_terminator == '\r' && in.peek() == '\n') in.get();

    std::vector<std::uint8_t> decoded(std::size_t(frame_width) * frame_height);
    in.read(reinterpret_cast<char*>(decoded.data()), static_cast<std::streamsize>(decoded.size()));
    if (in.gcount() != static_cast<std::streamsize>(decoded.size())) return false;
    pixels.swap(decoded);
    return true;
}
inline std::vector<VertexSample> decode_frame(const std::vector<std::uint8_t>& y,
                                               std::uint32_t count,
                                               const PositionRange& range) {
    return unpack_frame(y, count, range);
}
} // namespace im::data_video
