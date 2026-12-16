#include "ue_integration/production_manifest.hpp"

#include <cassert>
#include <string>

int main() {
  ue::production::Manifest manifest;
  manifest.project_id = "campaign-001";
  manifest.producer = "aetherion-studio";
  manifest.producer_version = "0.3.0";
  manifest.model_id = "inclusionAI/Ming-Image-0.2-Design";
  manifest.model_revision = "0123456789abcdef";
  manifest.artifact.artifact_id = "hero-frame";
  manifest.artifact.media_type = "image";
  manifest.artifact.relative_path = "images/hero.png";
  manifest.artifact.sha256 = std::string(64, 'a');
  manifest.artifact.width = 1024;
  manifest.artifact.height = 1024;
  manifest.artifact.color_space = "sRGB";
  manifest.artifact.transfer_function = "sRGB";
  assert(ue::production::valid(manifest));

  manifest.artifact.relative_path = "../outside.png";
  assert(!ue::production::valid(manifest));
  manifest.artifact.relative_path = "images/hero.png";
  manifest.artifact.sha256 = "not-a-digest";
  assert(!ue::production::valid(manifest));
  manifest.artifact.sha256 = std::string(64, 'b');
  manifest.artifact.media_type = "video";
  assert(!ue::production::valid(manifest));
  manifest.artifact.frame_rate = {24, 1};
  assert(ue::production::valid(manifest));
  manifest.artifact.frame_rate.denominator = 0;
  assert(!ue::production::valid(manifest));
  return 0;
}
