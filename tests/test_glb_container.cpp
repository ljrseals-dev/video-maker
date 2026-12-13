// Strict GLB 2.0 container inspection contract tests.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.
#include "ue_integration/assets/glb_container.hpp"
#include <cstdint>
#include <iostream>
#include <vector>

using ue::integration::assets::GlbError;
using ue::integration::assets::inspect_glb;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::cerr << "FAIL: " #x " at " << __LINE__ << "\n"; ++failures; } } while (0)

static void put_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    out.push_back(static_cast<std::uint8_t>(value));
    out.push_back(static_cast<std::uint8_t>(value >> 8u));
    out.push_back(static_cast<std::uint8_t>(value >> 16u));
    out.push_back(static_cast<std::uint8_t>(value >> 24u));
}
static void chunk(std::vector<std::uint8_t>& out, const char* type,
                  const std::vector<std::uint8_t>& payload) {
    put_u32(out, static_cast<std::uint32_t>(payload.size()));
    const auto* p = reinterpret_cast<const std::uint8_t*>(type);
    out.insert(out.end(), p, p + 4);
    out.insert(out.end(), payload.begin(), payload.end());
}
static std::vector<std::uint8_t> make_glb(bool with_bin = false) {
    std::vector<std::uint8_t> out;
    put_u32(out, 0x46546C67u);
    put_u32(out, 2u);
    put_u32(out, 0u);
    chunk(out, "JSON", {'{',' ','}' ,' '});
    if (with_bin) chunk(out, "BIN\0", {1,2,3,4});
    const std::uint32_t size = static_cast<std::uint32_t>(out.size());
    out[8] = static_cast<std::uint8_t>(size);
    out[9] = static_cast<std::uint8_t>(size >> 8u);
    out[10] = static_cast<std::uint8_t>(size >> 16u);
    out[11] = static_cast<std::uint8_t>(size >> 24u);
    return out;
}

int main() {
    auto valid = make_glb(true);
    auto parsed = inspect_glb(valid);
    CHECK(static_cast<bool>(parsed));
    CHECK(parsed.document.json == "{ } ");
    CHECK(parsed.document.has_binary);
    CHECK(parsed.document.binary.size() == 4u);
    CHECK(static_cast<unsigned char>(parsed.document.binary[0]) == 1u);

    auto json_only = inspect_glb(make_glb(false));
    CHECK(static_cast<bool>(json_only));
    CHECK(!json_only.document.has_binary);

    auto bad_magic = valid;
    bad_magic[0] = 0;
    CHECK(inspect_glb(bad_magic).error == GlbError::InvalidMagic);

    auto bad_version = valid;
    bad_version[4] = 1;
    CHECK(inspect_glb(bad_version).error == GlbError::UnsupportedVersion);

    auto bad_length = valid;
    bad_length[8]--;
    CHECK(inspect_glb(bad_length).error == GlbError::DeclaredLengthMismatch);

    std::vector<std::uint8_t> too_small(12u, 0u);
    CHECK(inspect_glb(too_small).error == GlbError::FileTooSmall);

    auto truncated = make_glb(false);
    truncated.pop_back();
    const std::uint32_t truncated_size = static_cast<std::uint32_t>(truncated.size());
    truncated[8] = static_cast<std::uint8_t>(truncated_size);
    truncated[9] = static_cast<std::uint8_t>(truncated_size >> 8u);
    truncated[10] = static_cast<std::uint8_t>(truncated_size >> 16u);
    truncated[11] = static_cast<std::uint8_t>(truncated_size >> 24u);
    CHECK(inspect_glb(truncated).error == GlbError::TruncatedChunkPayload);

    auto misaligned = make_glb(false);
    misaligned[12] = 3u;
    CHECK(inspect_glb(misaligned).error == GlbError::MisalignedChunkLength);

    auto duplicate_json = make_glb(false);
    chunk(duplicate_json, "JSON", {'{',' ','}' ,' '});
    const std::uint32_t duplicate_size = static_cast<std::uint32_t>(duplicate_json.size());
    duplicate_json[8] = static_cast<std::uint8_t>(duplicate_size);
    duplicate_json[9] = static_cast<std::uint8_t>(duplicate_size >> 8u);
    duplicate_json[10] = static_cast<std::uint8_t>(duplicate_size >> 16u);
    duplicate_json[11] = static_cast<std::uint8_t>(duplicate_size >> 24u);
    CHECK(inspect_glb(duplicate_json).error == GlbError::DuplicateJsonChunk);

    auto bin_first = make_glb(false);
    bin_first[16] = 'B'; bin_first[17] = 'I'; bin_first[18] = 'N'; bin_first[19] = 0;
    CHECK(inspect_glb(bin_first).error == GlbError::JsonChunkNotFirst);

    auto trailing_header = make_glb(false);
    trailing_header.insert(trailing_header.end(), {1,2,3,4});
    const std::uint32_t trailing_size = static_cast<std::uint32_t>(trailing_header.size());
    trailing_header[8] = static_cast<std::uint8_t>(trailing_size);
    trailing_header[9] = static_cast<std::uint8_t>(trailing_size >> 8u);
    trailing_header[10] = static_cast<std::uint8_t>(trailing_size >> 16u);
    trailing_header[11] = static_cast<std::uint8_t>(trailing_size >> 24u);
    CHECK(inspect_glb(trailing_header).error == GlbError::TruncatedChunkHeader);

    if (failures) return 1;
    std::cout << "GLB container inspection contract passed\n";
    return 0;
}
