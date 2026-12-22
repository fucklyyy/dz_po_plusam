#include "RLE.h"
#include <stdexcept>
#include <cstddef>

using namespace std;

vector<uint8_t> rle_compress(const vector<uint8_t>& input) {
    vector<uint8_t> output;
    size_t i = 0;

    while (i < input.size()) {
        uint8_t symbol = input[i];
        int count = 1;
        ++i;

        while (i < input.size() && input[i] == symbol && count < 255) {
            ++count;
            ++i;
        }

        output.push_back(static_cast<uint8_t>(count));
        output.push_back(symbol);
    }

    return output;
}

vector<uint8_t> rle_decompress(const vector<uint8_t>& input) {
    vector<uint8_t> output;

    if (input.size() % 2 != 0) {
        throw invalid_argument("Неполная пара RLE");
    }

    for (size_t i = 0; i < input.size(); i += 2) {
        int count = input[i];
        uint8_t symbol = input[i + 1];

        if (count == 0) {
            throw invalid_argument("Длина серии равна нулю");
        }

        for (int j = 0; j < count; ++j) {
            output.push_back(symbol);
        }
    }

    return output;
}
