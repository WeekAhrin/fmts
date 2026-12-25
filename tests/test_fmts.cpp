#include <fmts/fmts.hpp>
#include <fmts/writer.hpp>

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <span>
#include <vector>

namespace {

  int g_failures = 0;

  void check(bool cond, const char* expr, int line) {
    if (!cond) {
      std::fprintf(stderr, "FAIL line %d: %s\n", line, expr);
      ++g_failures;
    }
  }

#define CHECK(expr) check((expr), #expr, __LINE__)

  static_assert(sizeof(fmts::Header) == 40);
  static_assert(sizeof(fmts::GlyphMetric) == 40);
  static_assert(std::is_trivially_copyable_v<fmts::GlyphMetric>);
  static_assert(fmts::View::expectedByteSize(fmts::Header{.atlas_width = 4, .atlas_height = 2, .glyph_count = 3}) ==
                40u + 3u * 40u + 4u * 2u * 4u);

  bool nearEqual(float a, float b) {
    return std::fabs(a - b) < 1e-6f;
  }

  void testRoundTripAndLookup() {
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
    CHECK(blob.size() == 40u + 3u * 40u + 32u);

    // Parse from an intentionally unaligned offset to verify memcpy safety.
    std::vector<uint8_t> unaligned(blob.size() + 3u, 0xAAu);
    std::memcpy(unaligned.data() + 3u, blob.data(), blob.size());
    const std::span<const uint8_t> unaligned_span(unaligned.data() + 3u, blob.size());

    fmts::Status status = fmts::Status::TooSmall;
    const auto view = fmts::View::parse(unaligned_span, &status);
    CHECK(view.has_value());
    CHECK(status == fmts::Status::Ok);
    CHECK(view->isValid());
    CHECK(view->header().magic == fmts::kMagic);
    CHECK(view->header().version == fmts::kVersion);
    CHECK(view->header().flags == 0x0001u);
    CHECK(view->header().atlas_width == 4u);
    CHECK(view->header().atlas_height == 2u);
    CHECK(nearEqual(view->header().px_range, 6.0f));
    CHECK(nearEqual(view->header().line_height_em, 1.2f));
    CHECK(nearEqual(view->header().ascent_em, 0.85f));
    CHECK(nearEqual(view->header().descent_em, 0.25f));
    CHECK(nearEqual(view->header().cap_height_em, 0.72f));
    CHECK(view->glyphCount() == 3u);

    const auto g_a = view->findGlyph(65u);
    CHECK(g_a.has_value());
    CHECK(g_a->code_point == 65u);
    CHECK(nearEqual(g_a->uv[2], 0.5f));
    CHECK(nearEqual(g_a->advance, 0.65f));

    const auto g_z = view->glyphAt(2u);
    CHECK(g_z.has_value() && g_z->code_point == 90u);
    CHECK(!view->glyphAt(3u).has_value());
    CHECK(!view->findGlyph(66u).has_value());

    const auto out_pixels = view->rgba8Pixels();
    CHECK(out_pixels.size() == pixels.size());
    CHECK(std::memcmp(out_pixels.data(), pixels.data(), pixels.size()) == 0);
  }

  void testUnsortedGlyphFallback() {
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
    CHECK(view.has_value());
    const auto g = view->findGlyph(65u);
    CHECK(g.has_value() && nearEqual(g->advance, 0.6f));
    CHECK(!view->findGlyph(70u).has_value());
  }

  void testRejections() {
    fmts::Header valid_hdr{};
    valid_hdr.atlas_width = 2u;
    valid_hdr.atlas_height = 2u;
    const std::vector<uint8_t> pixels(16u, 0xFFu);

    // Writer rejects invalid inputs.
    CHECK(fmts::serialize(fmts::Header{}, {}, {}).empty());
    CHECK(fmts::serialize(valid_hdr, {}, std::span<const uint8_t>(pixels.data(), 15u)).empty());

    const auto valid_blob = fmts::serialize(valid_hdr, {}, pixels);
    CHECK(!valid_blob.empty());

    fmts::Status status = fmts::Status::Ok;

    // Too small.
    CHECK(!fmts::View::parse(std::span<const uint8_t>(valid_blob.data(), 12u), &status).has_value());
    CHECK(status == fmts::Status::TooSmall);

    // Invalid magic.
    auto bad_magic = valid_blob;
    bad_magic[0] ^= 0xFFu;
    CHECK(!fmts::View::parse(bad_magic, &status).has_value());
    CHECK(status == fmts::Status::InvalidMagic);

    // Unsupported version.
    auto bad_version = valid_blob;
    fmts::Header hdr{};
    std::memcpy(&hdr, bad_version.data(), sizeof(hdr));
    hdr.version = 2u;
    std::memcpy(bad_version.data(), &hdr, sizeof(hdr));
    CHECK(!fmts::View::parse(bad_version, &status).has_value());
    CHECK(status == fmts::Status::UnsupportedVersion);

    // Zero dimensions.
    auto bad_dims = valid_blob;
    std::memcpy(&hdr, bad_dims.data(), sizeof(hdr));
    hdr.atlas_width = 0u;
    std::memcpy(bad_dims.data(), &hdr, sizeof(hdr));
    CHECK(!fmts::View::parse(bad_dims, &status).has_value());
    CHECK(status == fmts::Status::InvalidDimensions);

    // Truncated payload.
    CHECK(!fmts::View::parse(std::span<const uint8_t>(valid_blob.data(), valid_blob.size() - 1u), &status).has_value());
    CHECK(status == fmts::Status::TruncatedPayload);

    // Huge glyph count overflow / truncation rejection.
    auto huge_count = valid_blob;
    std::memcpy(&hdr, huge_count.data(), sizeof(hdr));
    hdr.glyph_count = std::numeric_limits<uint32_t>::max();
    std::memcpy(huge_count.data(), &hdr, sizeof(hdr));
    CHECK(!fmts::View::parse(huge_count, &status).has_value());
    CHECK(status == fmts::Status::TruncatedPayload);
  }

}  // namespace

int main() {
  testRoundTripAndLookup();
  testUnsortedGlyphFallback();
  testRejections();

  if (g_failures != 0) {
    std::fprintf(stderr, "fmts tests FAILED (%d failures)\n", g_failures);
    return 1;
  }
  std::printf("fmts tests PASSED\n");
  return 0;
}
