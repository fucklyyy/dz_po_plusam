#include "Haffman.h"

#include <array>
#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include <algorithm>
#include <limits>

using namespace std;

namespace {

using Bytes = vector<uint8_t>;

void writeNumber(Bytes& output, uint64_t number) {
    for (int i = 0; i < 8; i++) {
        output.push_back(static_cast<uint8_t>(number & 255));
        number >>= 8;
    }
}

uint64_t readNumber(const Bytes& input, size_t& offset) {
    if (offset > input.size() || input.size() - offset < 8)
        throw runtime_error("Архив поврежден");

    uint64_t number = 0;

    for (int i = 0; i < 8; i++) {
        number |= uint64_t(input[offset]) << (i * 8);
        offset++;
    }

    return number;
}

void makeCodes(const array<uint64_t, 256>& frequency,
               map<unsigned char, string>& codes) {
    vector<string> a;
    vector<uint64_t> w;

    for (int i = 0; i < 256; i++) {
        if (frequency[i] > 0) {
            a.push_back(string(1, static_cast<char>(i)));
            w.push_back(frequency[i]);
        }
    }

    if (a.empty())
        return;

    if (a.size() == 1) {
        codes[static_cast<unsigned char>(a[0][0])] = "0";
        return;
    }

    while (a.size() > 1) {
        size_t min1 = 0;
        size_t min2 = 1;

        if (w[min2] < w[min1])
            swap(min1, min2);

        for (size_t i = 2; i < w.size(); i++) {
            if (w[i] < w[min1]) {
                min2 = min1;
                min1 = i;
            }
            else if (w[i] < w[min2]) {
                min2 = i;
            }
        }

        for (unsigned char c : a[min1])
            codes[c] = "0" + codes[c];

        for (unsigned char c : a[min2])
            codes[c] = "1" + codes[c];

        string newGroup = a[min1] + a[min2];

        if (UINT64_MAX - w[min1] < w[min2])
            throw runtime_error("Переполнение частоты");

        uint64_t newWeight = w[min1] + w[min2];

        if (min1 < min2) {
            a.erase(a.begin() + min2);
            w.erase(w.begin() + min2);
            a.erase(a.begin() + min1);
            w.erase(w.begin() + min1);
        }
        else {
            a.erase(a.begin() + min1);
            w.erase(w.begin() + min1);
            a.erase(a.begin() + min2);
            w.erase(w.begin() + min2);
        }

        a.push_back(newGroup);
        w.push_back(newWeight);
    }
}

void writeBit(Bytes& output, int bit, int& byte, int& bitCount) {
    byte = byte * 2 + bit;
    bitCount++;

    if (bitCount == 8) {
        output.push_back(static_cast<uint8_t>(byte));
        byte = 0;
        bitCount = 0;
    }
}

int readBit(const Bytes& input, size_t& offset, int& byte, int& bitCount) {
    if (bitCount == 0) {
        if (offset >= input.size())
            throw runtime_error("Архив закончился раньше времени");

        byte = input[offset++];
        bitCount = 8;
    }

    int bit = (byte >> (bitCount - 1)) & 1;
    bitCount--;

    return bit;
}

}

vector<uint8_t> haffman_compress(const vector<uint8_t>& input) {
    array<uint64_t, 256> frequency{};

    for (uint8_t c : input)
        frequency[c]++;

    map<unsigned char, string> codes;
    makeCodes(frequency, codes);

    Bytes output;

    output.insert(output.end(), {'H', 'U', 'F', '1'});
    writeNumber(output, static_cast<uint64_t>(input.size()));

    for (int i = 0; i < 256; i++)
        writeNumber(output, frequency[i]);

    int byte = 0;
    int bitCount = 0;

    for (uint8_t c : input) {
        for (char bit : codes[c])
            writeBit(output, bit - '0', byte, bitCount);
    }

    if (bitCount > 0) {
        byte <<= (8 - bitCount);
        output.push_back(static_cast<uint8_t>(byte));
    }

    return output;
}

vector<uint8_t> haffman_decompress(const vector<uint8_t>& input) {
    size_t offset = 0;

    if (input.size() < 4 ||
        input[0] != 'H' || input[1] != 'U' ||
        input[2] != 'F' || input[3] != '1') {
        throw runtime_error("Неверный формат архива");
    }

    offset = 4;

    uint64_t originalSize = readNumber(input, offset);
    array<uint64_t, 256> frequency{};
    uint64_t sum = 0;

    for (int i = 0; i < 256; i++) {
        frequency[i] = readNumber(input, offset);

        if (UINT64_MAX - sum < frequency[i])
            throw runtime_error("Повреждена таблица частот");

        sum += frequency[i];
    }

    if (sum != originalSize)
        throw runtime_error("Размер не совпадает с таблицей частот");

    Bytes output;

    if (originalSize > output.max_size())
        throw runtime_error("Слишком большой исходный файл");

    output.reserve(static_cast<size_t>(originalSize));

    if (originalSize == 0) {
        if (offset != input.size())
            throw runtime_error("В архиве есть лишние данные");

        return output;
    }

    map<unsigned char, string> codes;
    makeCodes(frequency, codes);

    map<string, unsigned char> reverseCodes;

    for (const auto& item : codes)
        reverseCodes[item.second] = item.first;

    int byte = 0;
    int bitCount = 0;
    string currentCode;
    array<uint64_t, 256> decoded{};

    while (output.size() < originalSize) {
        currentCode += char('0' + readBit(input, offset, byte, bitCount));

        auto found = reverseCodes.find(currentCode);

        if (found != reverseCodes.end()) {
            uint8_t c = found->second;
            output.push_back(c);
            decoded[c]++;
            currentCode.clear();
        }
        else {
            bool possible = false;

            for (const auto& item : reverseCodes) {
                if (item.first.compare(0, currentCode.size(), currentCode) == 0) {
                    possible = true;
                    break;
                }
            }

            if (!possible)
                throw runtime_error("Неверная последовательность битов");
        }
    }

    if (!currentCode.empty())
        throw runtime_error("Неполный код в конце архива");

    if (decoded != frequency)
        throw runtime_error("Проверка распаковки не пройдена");

    if (bitCount > 0) {
        int remainingBits = bitCount;
        uint8_t mask = static_cast<uint8_t>((1u << remainingBits) - 1);

        if ((byte & mask) != 0)
            throw runtime_error("Неверное заполнение последнего байта");

        if (offset != input.size())
            throw runtime_error("В архиве есть лишние данные");
    }
    else if (offset != input.size()) {
        throw runtime_error("В архиве есть лишние данные");
    }

    return output;
}
