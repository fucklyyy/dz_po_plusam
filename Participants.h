#pragma once
#include <vector>
#include <cstdint>
#include <string>
#include "Arithmetic.h"

#include "Haffman.h"
#include "Deflate.h"
#include "RLE.h"

struct Algorithm {
    std::string name;
    std::vector<uint8_t> (*compress)(const std::vector<uint8_t>&);
    std::vector<uint8_t> (*decompress)(const std::vector<uint8_t>&);
};

inline std::vector<Algorithm> GetAlgorithms() {
    return {
        {"Arithmetic", arithmetic_compress, arithmetic_decompress},
        {"Haffman", haffman_compress, haffman_decompress},
        {"DEFLATE", deflate_compress, deflate_decompress},
        {"RLE", rle_compress, rle_decompress},
    };
}