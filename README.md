# fmts

[![CI](https://github.com/reflet-cpp/fmts/actions/workflows/ci.yml/badge.svg)](https://github.com/reflet-cpp/fmts/actions/workflows/ci.yml) [![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/reflet-cpp/fmts/badge)](https://scorecard.dev/viewer/?uri=github.com/reflet-cpp/fmts) [![License](https://img.shields.io/badge/License-Apache_2.0-blue.svg)](LICENSE)

Header-only C++20/23/26 library for reading and writing `.fmts` v1 MTSDF font atlas blobs with zero-allocation lookups and alignment-safe parsing.

## Quick start

```bash
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Headers

- `<fmts/fmts.hpp>` — `Header` (40 B), `GlyphMetric` (40 B), `Status`, and zero-allocation `View`.
- `<fmts/writer.hpp>` — `serialize()` helper with dimension and pixel-size validation.

## Binary format

1. `Header` (40 bytes, little-endian): magic `"FMTS"` (`0x53544D46`), version `1`, flags, `atlas_width`, `atlas_height`, `px_range`, `line_height_em`, `ascent_em`, `descent_em`, `cap_height_em`, `glyph_count`, `reserved`.
2. `GlyphMetric[glyph_count]` (40 bytes each): `code_point`, `uv[4]`, `bearing_x`, `bearing_y`, `width`, `height`, `advance`.
3. `uint8_t rgba8_pixels[atlas_width * atlas_height * 4]`.

Font atlases in `.fmts` format are compiled offline by `refletc` in `reflet-buildtools`.

## License

Apache License 2.0. See [LICENSE](LICENSE).
