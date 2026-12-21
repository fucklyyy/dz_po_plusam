#pragma once

#include <vector>
#include <cstdint>

std::vector<uint8_t> deflate_compress(const std::vector<uint8_t>& input);

std::vector<uint8_t> deflate_decompress(const std::vector<uint8_t>& input);