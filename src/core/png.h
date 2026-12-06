#pragma once
// Small PNG decoder for the game's icons: non-interlaced, any colour type, bit depth 1..8,
// PLTE + tRNS. Output is ARGB8888.
#include <cstddef>
#include <cstdint>
#include <vector>

namespace bn {

bool decodePng(const uint8_t* data, size_t len, int& w, int& h, std::vector<uint32_t>& argb);

} // namespace bn
