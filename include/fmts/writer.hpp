#pragma once

/// @file writer.hpp
/// @brief Cold-path `.fmts` v1 binary serializer.

#include <fmts/fmts.hpp>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <vector>

namespace fmts {

  /// @brief Serializes a `.fmts` v1 font atlas blob.
  /// Validates that `atlas_width`/`atlas_height` are non-zero and `rgba8_pixels.size()` equals
  /// `atlas_width * atlas_height * 4`. Sets `magic`, `version`, and `glyph_count` automatically.
  /// @return Serialized bytes, or an empty vector if validation fails.
  [[nodiscard]] inline std::vector<uint8_t> serialize(const Header& hdr,
                                                      std::span<const GlyphMetric> glyphs,
                                                      std::span<const uint8_t> rgba8_pixels) {
    if (hdr.atlas_width == 0u || hdr.atlas_height == 0u) {
      return {};
    }
    if (glyphs.size() > std::numeric_limits<uint32_t>::max()) {
      return {};
    }
    const uint64_t expected_pixels =
        static_cast<uint64_t>(hdr.atlas_width) * static_cast<uint64_t>(hdr.atlas_height) * 4u;
    if (rgba8_pixels.size() != expected_pixels) {
      return {};
    }

    Header out_hdr = hdr;
    out_hdr.magic = kMagic;
    out_hdr.version = kVersion;
    out_hdr.glyph_count = static_cast<uint32_t>(glyphs.size());

    const uint64_t total_size = View::expectedByteSize(out_hdr);
    if (total_size > static_cast<uint64_t>(std::numeric_limits<std::size_t>::max())) {
      return {};
    }

    std::vector<uint8_t> out(static_cast<std::size_t>(total_size), 0u);

    Header wire_hdr = out_hdr;
    detail::swapHeaderEndianIfBig(wire_hdr);
    std::memcpy(out.data(), &wire_hdr, sizeof(Header));

    std::size_t cursor = sizeof(Header);
    for (const GlyphMetric& g : glyphs) {
      GlyphMetric wire_g = g;
      detail::swapGlyphEndianIfBig(wire_g);
      std::memcpy(out.data() + cursor, &wire_g, sizeof(GlyphMetric));
      cursor += sizeof(GlyphMetric);
    }

    if (!rgba8_pixels.empty()) {
      std::memcpy(out.data() + cursor, rgba8_pixels.data(), rgba8_pixels.size());
    }

    return out;
  }

}  // namespace fmts
