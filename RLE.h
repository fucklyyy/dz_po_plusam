#pragma once

#include <cstdint>
#include <vector>

std::vector<uint8_t> rle_compress(const std::vector<uint8_t>& input);
std::vector<uint8_t> rle_decompress(const std::vector<uint8_t>& input);
