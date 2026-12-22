#pragma once

#include <cstdint>
#include <vector>

std::vector<uint8_t> huffman_compress(const std::vector<uint8_t>& input);
std::vector<uint8_t> huffman_decompress(const std::vector<uint8_t>& input);