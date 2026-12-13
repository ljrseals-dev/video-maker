#pragma once
// Strict, allocation-free GLB 2.0 container inspection.
// Author: Lewis James Seals Jr. (@ljrseals-dev)
// MIT License. See repository LICENSE.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ue::integration::assets {

enum class GlbError : std::uint8_t {
    None,
    FileTooSmall,
    InvalidMagic,
    UnsupportedVersion,
    DeclaredLengthMismatch,
    MissingJsonChunk,
    JsonChunkNotFirst,
    EmptyJsonChunk,
    MisalignedChunkLength,
    TruncatedChunkHeader,
    TruncatedChunkPayload,
    DuplicateJsonChunk,
    DuplicateBinChunk
};

struct GlbDocumentView {
    // Non-owning views into the caller-owned byte vector. The vector must
    // remain alive and unmodified for the lifetime of this result.
    std::string_view json;
    std::string_view binary;
    bool has_binary = false;
};

struct GlbParseResult {
    GlbError error = GlbError::None;
    GlbDocumentView document;
    constexpr explicit operator bool() const noexcept { return error == GlbError::None; }
};

namespace detail {
constexpr std::uint32_t glb_magic = 0x46546C67u; // "glTF"
constexpr std::uint32_t json_chunk = 0x4E4F534Au; // "JSON"
constexpr std::uint32_t bin_chunk = 0x004E4942u;  // "BIN\0"

inline std::uint32_t read_u32_le(const std::vector<std::uint8_t>& bytes,
                                 std::size_t offset) noexcept {
    return static_cast<std::uint32_t>(bytes[offset]) |
           (static_cast<std::uint32_t>(bytes[offset + 1]) << 8u) |
           (static_cast<std::uint32_t>(bytes[offset + 2]) << 16u) |
           (static_cast<std::uint32_t>(bytes[offset + 3]) << 24u);
}
} // namespace detail

// Validates the GLB 2.0 envelope and exposes JSON/BIN chunks without copying.
// This deliberately does not parse glTF JSON, resolve external URIs, decode
// accessors, or construct scene objects; those belong to later import stages.
inline GlbParseResult inspect_glb(const std::vector<std::uint8_t>& bytes) noexcept {
    using namespace detail;
    if (bytes.size() < 20u) return {GlbError::FileTooSmall, {}};
    if (read_u32_le(bytes, 0) != glb_magic) return {GlbError::InvalidMagic, {}};
    if (read_u32_le(bytes, 4) != 2u) return {GlbError::UnsupportedVersion, {}};

    const std::uint32_t declared = read_u32_le(bytes, 8);
    if (declared != bytes.size()) return {GlbError::DeclaredLengthMismatch, {}};

    std::size_t offset = 12u;
    bool seen_json = false;
    bool seen_bin = false;
    GlbDocumentView document{};

    while (offset < bytes.size()) {
        if (bytes.size() - offset < 8u)
            return {GlbError::TruncatedChunkHeader, {}};

        const std::uint32_t chunk_length = read_u32_le(bytes, offset);
        const std::uint32_t chunk_type = read_u32_le(bytes, offset + 4u);
        offset += 8u;

        if ((chunk_length & 3u) != 0u)
            return {GlbError::MisalignedChunkLength, {}};
        if (static_cast<std::size_t>(chunk_length) > bytes.size() - offset)
            return {GlbError::TruncatedChunkPayload, {}};

        const auto* payload = reinterpret_cast<const char*>(bytes.data() + offset);
        const std::string_view view(payload, static_cast<std::size_t>(chunk_length));

        if (chunk_type == json_chunk) {
            if (seen_json) return {GlbError::DuplicateJsonChunk, {}};
            if (offset != 20u) return {GlbError::JsonChunkNotFirst, {}};
            if (view.empty()) return {GlbError::EmptyJsonChunk, {}};
            document.json = view;
            seen_json = true;
        } else if (chunk_type == bin_chunk) {
            if (seen_bin) return {GlbError::DuplicateBinChunk, {}};
            if (!seen_json) return {GlbError::JsonChunkNotFirst, {}};
            document.binary = view;
            document.has_binary = true;
            seen_bin = true;
        }

        offset += static_cast<std::size_t>(chunk_length);
    }

    if (!seen_json) return {GlbError::MissingJsonChunk, {}};
    return {GlbError::None, document};
}

inline const char* glb_error_message(GlbError error) noexcept {
    switch (error) {
    case GlbError::None: return "no error";
    case GlbError::FileTooSmall: return "GLB is smaller than the minimum header and JSON chunk";
    case GlbError::InvalidMagic: return "invalid GLB magic";
    case GlbError::UnsupportedVersion: return "unsupported GLB version";
    case GlbError::DeclaredLengthMismatch: return "declared GLB length does not match input size";
    case GlbError::MissingJsonChunk: return "required JSON chunk is missing";
    case GlbError::JsonChunkNotFirst: return "JSON chunk must be the first chunk";
    case GlbError::EmptyJsonChunk: return "JSON chunk is empty";
    case GlbError::MisalignedChunkLength: return "GLB chunk length is not four-byte aligned";
    case GlbError::TruncatedChunkHeader: return "truncated GLB chunk header";
    case GlbError::TruncatedChunkPayload: return "truncated GLB chunk payload";
    case GlbError::DuplicateJsonChunk: return "duplicate GLB JSON chunk";
    case GlbError::DuplicateBinChunk: return "duplicate GLB BIN chunk";
    }
    return "unknown GLB error";
}

} // namespace ue::integration::assets
