#pragma once

/// @file fmts.hpp
/// @brief Zero-allocation `.fmts` v1 MTSDF font atlas reader (`View`) and binary format definitions.

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <type_traits>

namespace fmts {

  inline constexpr uint32_t kMagic = 0x53544D46u;  // "FMTS" little-endian
  inline constexpr uint16_t kVersion = 1u;

  /// @brief 40-byte binary header at offset 0 of a `.fmts` v1 atlas (little-endian).
  /// Layout:
  ///   1. Header (40 bytes)
  ///   2. GlyphMetric[glyph_count] (40 bytes * glyph_count)
  ///   3. uint8_t rgba8_pixels[atlas_width * atlas_height * 4]
  struct Header {
    uint32_t magic{kMagic};
    uint16_t version{kVersion};
    uint16_t flags{0};
    uint16_t atlas_width{0};
    uint16_t atlas_height{0};
    float px_range{4.0f};
    float line_height_em{1.25f};
    float ascent_em{0.8f};
    float descent_em{0.2f};
    float cap_height_em{0.7f};
    uint32_t glyph_count{0};
    uint32_t reserved{0};
  };
  static_assert(sizeof(Header) == 40);
  static_assert(std::is_trivially_copyable_v<Header>);

  /// @brief 40-byte per-glyph metric record inside a `.fmts` v1 atlas (little-endian).
  struct GlyphMetric {
    uint32_t code_point{0};
    float uv[4]{};
    float bearing_x{0.0f};
    float bearing_y{0.0f};
    float width{0.0f};
    float height{0.0f};
    float advance{0.0f};
  };
  static_assert(sizeof(GlyphMetric) == 40);
  static_assert(std::is_trivially_copyable_v<GlyphMetric>);

  /// @brief Validation status codes returned by `View::parse`.
  enum class Status : uint8_t {
    Ok,
    TooSmall,
    InvalidMagic,
    UnsupportedVersion,
    InvalidDimensions,
    TruncatedPayload,
  };

  namespace detail {

    [[nodiscard]] inline uint16_t byteswap16(uint16_t v) noexcept {
#if defined(__cpp_lib_byteswap) && __cpp_lib_byteswap >= 202110L
      return std::byteswap(v);
#else
      return static_cast<uint16_t>((v >> 8u) | (v << 8u));
#endif
    }

    [[nodiscard]] inline uint32_t byteswap32(uint32_t v) noexcept {
#if defined(__cpp_lib_byteswap) && __cpp_lib_byteswap >= 202110L
      return std::byteswap(v);
#else
      return ((v & 0x000000FFu) << 24u) | ((v & 0x0000FF00u) << 8u) | ((v & 0x00FF0000u) >> 8u) |
             ((v & 0xFF000000u) >> 24u);
#endif
    }

    [[nodiscard]] inline float byteswapFloat(float f) noexcept {
      return std::bit_cast<float>(byteswap32(std::bit_cast<uint32_t>(f)));
    }

    inline void swapHeaderEndianIfBig(Header& hdr) noexcept {
      if constexpr (std::endian::native == std::endian::big) {
        hdr.magic = byteswap32(hdr.magic);
        hdr.version = byteswap16(hdr.version);
        hdr.flags = byteswap16(hdr.flags);
        hdr.atlas_width = byteswap16(hdr.atlas_width);
        hdr.atlas_height = byteswap16(hdr.atlas_height);
        hdr.px_range = byteswapFloat(hdr.px_range);
        hdr.line_height_em = byteswapFloat(hdr.line_height_em);
        hdr.ascent_em = byteswapFloat(hdr.ascent_em);
        hdr.descent_em = byteswapFloat(hdr.descent_em);
        hdr.cap_height_em = byteswapFloat(hdr.cap_height_em);
        hdr.glyph_count = byteswap32(hdr.glyph_count);
        hdr.reserved = byteswap32(hdr.reserved);
      }
    }

    inline void swapGlyphEndianIfBig(GlyphMetric& glyph) noexcept {
      if constexpr (std::endian::native == std::endian::big) {
        glyph.code_point = byteswap32(glyph.code_point);
        for (float& c : glyph.uv) {
          c = byteswapFloat(c);
        }
        glyph.bearing_x = byteswapFloat(glyph.bearing_x);
        glyph.bearing_y = byteswapFloat(glyph.bearing_y);
        glyph.width = byteswapFloat(glyph.width);
        glyph.height = byteswapFloat(glyph.height);
        glyph.advance = byteswapFloat(glyph.advance);
      }
    }

    [[nodiscard]] inline Header readHeaderUnaligned(const uint8_t* ptr) noexcept {
      Header hdr{};
      std::memcpy(&hdr, ptr, sizeof(Header));
      swapHeaderEndianIfBig(hdr);
      return hdr;
    }

    [[nodiscard]] inline GlyphMetric readGlyphUnaligned(const uint8_t* ptr) noexcept {
      GlyphMetric glyph{};
      std::memcpy(&glyph, ptr, sizeof(GlyphMetric));
      swapGlyphEndianIfBig(glyph);
      return glyph;
    }

  }  // namespace detail

  /// @brief Non-owning, zero-allocation view over a `.fmts` v1 binary buffer.
  class View {
   public:
    constexpr View() noexcept = default;

    /// @brief Computes the exact expected byte size for a `.fmts` v1 blob described by `hdr`.
    [[nodiscard]] static constexpr uint64_t expectedByteSize(const Header& hdr) noexcept {
      const uint64_t glyph_bytes = static_cast<uint64_t>(hdr.glyph_count) * sizeof(GlyphMetric);
      const uint64_t pixel_bytes =
          static_cast<uint64_t>(hdr.atlas_width) * static_cast<uint64_t>(hdr.atlas_height) * 4u;
      return static_cast<uint64_t>(sizeof(Header)) + glyph_bytes + pixel_bytes;
    }

    /// @brief Validates and wraps a `.fmts` v1 buffer without allocating.
    [[nodiscard]] static std::optional<View> parse(std::span<const uint8_t> data,
                                                   Status* out_status = nullptr) noexcept {
      auto fail = [out_status](Status s) noexcept -> std::optional<View> {
        if (out_status != nullptr) {
          *out_status = s;
        }
        return std::nullopt;
      };

      if (data.size() < sizeof(Header)) {
        return fail(Status::TooSmall);
      }

      const Header hdr = detail::readHeaderUnaligned(data.data());
      if (hdr.magic != kMagic) {
        return fail(Status::InvalidMagic);
      }
      if (hdr.version != kVersion) {
        return fail(Status::UnsupportedVersion);
      }
      if (hdr.atlas_width == 0u || hdr.atlas_height == 0u) {
        return fail(Status::InvalidDimensions);
      }

      const uint64_t expected = expectedByteSize(hdr);
      if (expected > data.size()) {
        return fail(Status::TruncatedPayload);
      }

      bool sorted = true;
      uint32_t prev_cp = 0u;
      const uint8_t* glyph_base = data.data() + sizeof(Header);
      for (uint32_t i = 0u; i < hdr.glyph_count; ++i) {
        const GlyphMetric g =
            detail::readGlyphUnaligned(glyph_base + static_cast<std::size_t>(i) * sizeof(GlyphMetric));
        if (i > 0u && g.code_point <= prev_cp) {
          sorted = false;
          break;
        }
        prev_cp = g.code_point;
      }

      View view;
      view.data_ = data.subspan(0, static_cast<std::size_t>(expected));
      view.header_ = hdr;
      view.glyphs_sorted_ = sorted;
      view.valid_ = true;
      if (out_status != nullptr) {
        *out_status = Status::Ok;
      }
      return view;
    }

    [[nodiscard]] constexpr bool isValid() const noexcept {
      return valid_;
    }

    [[nodiscard]] constexpr const Header& header() const noexcept {
      return header_;
    }

    [[nodiscard]] constexpr uint32_t glyphCount() const noexcept {
      return valid_ ? header_.glyph_count : 0u;
    }

    /// @brief Returns a value copy of glyph record `index` using `std::memcpy` for unaligned safety.
    [[nodiscard]] std::optional<GlyphMetric> glyphAt(uint32_t index) const noexcept {
      if (!valid_ || index >= header_.glyph_count) {
        return std::nullopt;
      }
      const std::size_t byte_off = sizeof(Header) + static_cast<std::size_t>(index) * sizeof(GlyphMetric);
      return detail::readGlyphUnaligned(data_.data() + byte_off);
    }

    /// @brief Finds the glyph metric for `code_point` (binary search when sorted, linear fallback otherwise).
    [[nodiscard]] std::optional<GlyphMetric> findGlyph(uint32_t code_point) const noexcept {
      if (!valid_ || header_.glyph_count == 0u) {
        return std::nullopt;
      }
      if (glyphs_sorted_) {
        uint32_t lo = 0u;
        uint32_t hi = header_.glyph_count;
        while (lo < hi) {
          const uint32_t mid = lo + (hi - lo) / 2u;
          const auto g = glyphAt(mid);
          if (!g.has_value()) {
            return std::nullopt;
          }
          if (g->code_point == code_point) {
            return g;
          }
          if (g->code_point < code_point) {
            lo = mid + 1u;
          } else {
            hi = mid;
          }
        }
        return std::nullopt;
      }
      for (uint32_t i = 0u; i < header_.glyph_count; ++i) {
        const auto g = glyphAt(i);
        if (g.has_value() && g->code_point == code_point) {
          return g;
        }
      }
      return std::nullopt;
    }

    /// @brief Returns the raw RGBA8 atlas pixel span.
    [[nodiscard]] std::span<const uint8_t> rgba8Pixels() const noexcept {
      if (!valid_) {
        return {};
      }
      const std::size_t pixel_off =
          sizeof(Header) + static_cast<std::size_t>(header_.glyph_count) * sizeof(GlyphMetric);
      const std::size_t pixel_bytes =
          static_cast<std::size_t>(header_.atlas_width) * static_cast<std::size_t>(header_.atlas_height) * 4u;
      return data_.subspan(pixel_off, pixel_bytes);
    }

   private:
    std::span<const uint8_t> data_{};
    Header header_{};
    bool glyphs_sorted_{false};
    bool valid_{false};
  };

}  // namespace fmts
