#pragma once

#include <cctype>
#include <cstdint>
#include <string>

namespace ue::production {

struct Rational {
  std::uint32_t numerator = 0;
  std::uint32_t denominator = 1;
};

struct Artifact {
  std::string artifact_id;
  std::string media_type;       // image, image_sequence, video, audio
  std::string relative_path;    // path relative to the manifest directory
  std::string sha256;           // lowercase or uppercase hexadecimal
  std::uint32_t width = 0;      // zero for non-visual media
  std::uint32_t height = 0;
  Rational frame_rate{};        // required for image_sequence and video
  std::string color_space;      // explicit declaration; never guessed
  std::string transfer_function;
};

struct Manifest {
  std::uint32_t schema_version = 1;
  std::string project_id;
  std::string producer;         // e.g. "aetherion-studio"
  std::string producer_version;
  std::string model_id;          // empty for non-model-produced assets
  std::string model_revision;    // immutable upstream revision when applicable
  std::string prompt_sha256;     // hash only; prompt text may remain private
  std::string seed;              // string supports backend-specific seed widths
  Artifact artifact;
};

inline bool is_hex_digest(const std::string& value) {
  if (value.size() != 64) return false;
  for (unsigned char ch : value) {
    if (!std::isxdigit(ch)) return false;
  }
  return true;
}

inline bool safe_relative_path(const std::string& value) {
  if (value.empty() || value.front() == '/' || value.front() == '\\')
    return false;
  if (value.find(':') != std::string::npos ||
      value.find('\\') != std::string::npos)
    return false;
  std::size_t start = 0;
  while (start <= value.size()) {
    const auto end = value.find('/', start);
    const auto part = value.substr(start, end == std::string::npos
        ? std::string::npos : end - start);
    if (part.empty() || part == "." || part == "..") return false;
    if (end == std::string::npos) break;
    start = end + 1;
  }
  return true;
}

inline bool valid(const Manifest& manifest) {
  const auto& a = manifest.artifact;
  if (manifest.schema_version != 1 || manifest.project_id.empty() ||
      manifest.producer.empty() || manifest.producer_version.empty() ||
      a.artifact_id.empty() || !safe_relative_path(a.relative_path) ||
      !is_hex_digest(a.sha256))
    return false;
  if (a.media_type != "image" && a.media_type != "image_sequence" &&
      a.media_type != "video" && a.media_type != "audio")
    return false;
  const bool visual = a.media_type == "image" ||
                      a.media_type == "image_sequence" ||
                      a.media_type == "video";
  if (visual && (a.width == 0 || a.height == 0 || a.color_space.empty() ||
                 a.transfer_function.empty()))
    return false;
  if ((a.media_type == "image_sequence" || a.media_type == "video") &&
      (a.frame_rate.numerator == 0 || a.frame_rate.denominator == 0))
    return false;
  if (!manifest.prompt_sha256.empty() &&
      !is_hex_digest(manifest.prompt_sha256))
    return false;
  if (!manifest.model_id.empty() && manifest.model_revision.empty())
    return false;
  return true;
}

}  // namespace ue::production
