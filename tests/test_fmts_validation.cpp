#include <fmts/fmts.hpp>
#include <fmts/writer.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <vector>

namespace {

  TEST(FmtsValidation, Rejections) {
    fmts::Header valid_hdr{};
    valid_hdr.atlas_width = 2u;
    valid_hdr.atlas_height = 2u;
    const std::vector<uint8_t> pixels(16u, 0xFFu);

    // Writer rejects invalid inputs.
    EXPECT_TRUE(fmts::serialize(fmts::Header{}, {}, {}).empty());
    EXPECT_TRUE(fmts::serialize(valid_hdr, {}, std::span<const uint8_t>(pixels.data(), 15u)).empty());

    const auto valid_blob = fmts::serialize(valid_hdr, {}, pixels);
    ASSERT_FALSE(valid_blob.empty());

    fmts::Status status = fmts::Status::Ok;

    // Too small.
    EXPECT_FALSE(fmts::View::parse(std::span<const uint8_t>(valid_blob.data(), 12u), &status).has_value());
    EXPECT_EQ(status, fmts::Status::TooSmall);

    // Invalid magic.
    auto bad_magic = valid_blob;
    bad_magic[0] ^= 0xFFu;
    EXPECT_FALSE(fmts::View::parse(bad_magic, &status).has_value());
    EXPECT_EQ(status, fmts::Status::InvalidMagic);

    // Unsupported version.
    auto bad_version = valid_blob;
    fmts::Header hdr{};
    std::memcpy(&hdr, bad_version.data(), sizeof(hdr));
    hdr.version = 2u;
    std::memcpy(bad_version.data(), &hdr, sizeof(hdr));
    EXPECT_FALSE(fmts::View::parse(bad_version, &status).has_value());
    EXPECT_EQ(status, fmts::Status::UnsupportedVersion);

    // Zero dimensions.
    auto bad_dims = valid_blob;
    std::memcpy(&hdr, bad_dims.data(), sizeof(hdr));
    hdr.atlas_width = 0u;
    std::memcpy(bad_dims.data(), &hdr, sizeof(hdr));
    EXPECT_FALSE(fmts::View::parse(bad_dims, &status).has_value());
    EXPECT_EQ(status, fmts::Status::InvalidDimensions);

    // Truncated payload.
    EXPECT_FALSE(
        fmts::View::parse(std::span<const uint8_t>(valid_blob.data(), valid_blob.size() - 1u), &status).has_value());
    EXPECT_EQ(status, fmts::Status::TruncatedPayload);

    // Huge glyph count overflow / truncation rejection.
    auto huge_count = valid_blob;
    std::memcpy(&hdr, huge_count.data(), sizeof(hdr));
    hdr.glyph_count = std::numeric_limits<uint32_t>::max();
    std::memcpy(huge_count.data(), &hdr, sizeof(hdr));
    EXPECT_FALSE(fmts::View::parse(huge_count, &status).has_value());
    EXPECT_EQ(status, fmts::Status::TruncatedPayload);
  }

}  // namespace
