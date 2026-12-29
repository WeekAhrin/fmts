#include <fmts/fmts.hpp>
#include <fmts/writer.hpp>

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <type_traits>
#include <vector>

namespace {

  static_assert(sizeof(fmts::Header) == 40);
  static_assert(sizeof(fmts::GlyphMetric) == 40);
  static_assert(std::is_trivially_copyable_v<fmts::GlyphMetric>);
  static_assert(fmts::View::expectedByteSize(fmts::Header{.atlas_width = 4, .atlas_height = 2, .glyph_count = 3}) ==
                40u + 3u * 40u + 4u * 2u * 4u);

  constexpr float kEps = 1e-6f;

  TEST(FmtsFormat, RoundTripAndLookup) {
    fmts::Header hdr{};
    hdr.magic = 0u;    // Serializer must overwrite.
    hdr.version = 9u;  // Serializer must overwrite.
    hdr.flags = 0x0001u;
    hdr.atlas_width = 4u;
    hdr.atlas_height = 2u;
    hdr.px_range = 6.0f;
    hdr.line_height_em = 1.2f;
    hdr.ascent_em = 0.85f;
    hdr.descent_em = 0.25f;
    hdr.cap_height_em = 0.72f;
    hdr.glyph_count = 99u;  // Serializer must overwrite.

    const std::array<fmts::GlyphMetric, 3> glyphs = {{
        {32u, {0.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0.0f, 0.0f, 0.0f, 0.25f},
        {65u, {0.0f, 0.0f, 0.5f, 1.0f}, 0.02f, 0.7f, 0.6f, 0.7f, 0.65f},
        {90u, {0.5f, 0.0f, 1.0f, 1.0f}, 0.01f, 0.7f, 0.55f, 0.7f, 0.60f},
    }};

    std::vector<uint8_t> pixels(4u * 2u * 4u);
    for (std::size_t i = 0; i < pixels.size(); ++i) {
      pixels[i] = static_cast<uint8_t>(i * 7u + 3u);
    }

    const auto blob = fmts::serialize(hdr, glyphs, pixels);
    EXPECT_EQ(blob.size(), 40u + 3u * 40u + 32u);

    // Parse from an intentionally unaligned offset to verify memcpy safety.
    std::vector<uint8_t> unaligned(blob.size() + 3u, 0xAAu);
    std::memcpy(unaligned.data() + 3u, blob.data(), blob.size());
    const std::span<const uint8_t> unaligned_span(unaligned.data() + 3u, blob.size());

    fmts::Status status = fmts::Status::TooSmall;
    const auto view = fmts::View::parse(unaligned_span, &status);
    ASSERT_TRUE(view.has_value());
    EXPECT_EQ(status, fmts::Status::Ok);
    EXPECT_TRUE(view->isValid());
    EXPECT_EQ(view->header().magic, fmts::kMagic);
    EXPECT_EQ(view->header().version, fmts::kVersion);
    EXPECT_EQ(view->header().flags, 0x0001u);
    EXPECT_EQ(view->header().atlas_width, 4u);
    EXPECT_EQ(view->header().atlas_height, 2u);
    EXPECT_NEAR(view->header().px_range, 6.0f, kEps);
    EXPECT_NEAR(view->header().line_height_em, 1.2f, kEps);
    EXPECT_NEAR(view->header().ascent_em, 0.85f, kEps);
    EXPECT_NEAR(view->header().descent_em, 0.25f, kEps);
    EXPECT_NEAR(view->header().cap_height_em, 0.72f, kEps);
    EXPECT_EQ(view->glyphCount(), 3u);

    const auto g_a = view->findGlyph(65u);
    ASSERT_TRUE(g_a.has_value());
    EXPECT_EQ(g_a->code_point, 65u);
    EXPECT_NEAR(g_a->uv[2], 0.5f, kEps);
    EXPECT_NEAR(g_a->advance, 0.65f, kEps);

    const auto g_z = view->glyphAt(2u);
    ASSERT_TRUE(g_z.has_value());
    EXPECT_EQ(g_z->code_point, 90u);
    EXPECT_FALSE(view->glyphAt(3u).has_value());
    EXPECT_FALSE(view->findGlyph(66u).has_value());

    const auto out_pixels = view->rgba8Pixels();
    ASSERT_EQ(out_pixels.size(), pixels.size());
    EXPECT_EQ(std::memcmp(out_pixels.data(), pixels.data(), pixels.size()), 0);
  }

  TEST(FmtsFormat, UnsortedGlyphFallback) {
    fmts::Header hdr{};
    hdr.atlas_width = 1u;
    hdr.atlas_height = 1u;
    const std::array<fmts::GlyphMetric, 2> glyphs = {{
        {90u, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f},
        {65u, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.6f},
    }};
    const std::array<uint8_t, 4> pixels = {1, 2, 3, 4};

    const auto blob = fmts::serialize(hdr, glyphs, pixels);
    const auto view = fmts::View::parse(blob);
    ASSERT_TRUE(view.has_value());
    const auto g = view->findGlyph(65u);
    ASSERT_TRUE(g.has_value());
    EXPECT_NEAR(g->advance, 0.6f, kEps);
    EXPECT_FALSE(view->findGlyph(70u).has_value());
  }

}  // namespace
