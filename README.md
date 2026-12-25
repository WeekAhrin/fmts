# fmts

[![CI](https://github.com/reflet-cpp/fmts/actions/workflows/ci.yml/badge.svg)](https://github.com/reflet-cpp/fmts/actions/workflows/ci.yml) [![OpenSSF Scorecard](https://api.scorecard.dev/projects/github.com/reflet-cpp/fmts/badge)](https://scorecard.dev/viewer/?uri=github.com/reflet-cpp/fmts) [![License](https://img.shields.io/badge/License-Apache_2.0-blue.svg)](LICENSE)

Pure, engine-agnostic, standalone header-only C++20/23/26 library for reading and writing `.fmts` v1 MTSDF font atlas blobs.

- Zero heap allocations and zero exceptions in the reader (`View`).
- Compiles cleanly with `-fno-exceptions -fno-rtti` and `-Wall -Wextra -Wpedantic -Werror`.
- Alignment-safe unaligned reads via `std::memcpy` and portable little-endian wire layout.

## Headers

- `<fmts/fmts.hpp>` — `Header` (40B), `GlyphMetric` (40B), `Status`, and zero-allocation `View`.
- `<fmts/writer.hpp>` — Cold-path `serialize()` helper with dimension and pixel-size validation.

## Binary Format (v1, little-endian)

1. `Header` (40 bytes): magic `"FMTS"` (`0x53544D46`), version `1`, flags, `atlas_width`, `atlas_height`, `px_range`, `line_height_em`, `ascent_em`, `descent_em`, `cap_height_em`, `glyph_count`, `reserved`.
2. `GlyphMetric[glyph_count]` (40 bytes each): `code_point`, `uv[4]`, `bearing_x`, `bearing_y`, `width`, `height`, `advance`.
3. `uint8_t rgba8_pixels[atlas_width * atlas_height * 4]`.

## Build & Test

```bash
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## License

Apache License 2.0. See [LICENSE](LICENSE).
