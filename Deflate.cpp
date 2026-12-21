#include "Deflate.h"
#include <cstddef>
#include <map>
#include <string>
#include <algorithm>
#include <stdexcept>

namespace deflate_detail
{

    using Bytes = std::vector<uint8_t>;
    using Codes = std::map<uint8_t, std::string>;
    using std::size_t;

    const size_t WINDOW_SIZE = 4096;
    const size_t MAX_MATCH = 255;

    struct Token {
        uint16_t offset;
        uint16_t length;
        uint8_t next;
    };

    void writeNumber(Bytes& output, uint64_t number, int bytes)
    {
        for (int i = 0; i < bytes; ++i)
        {
            output.push_back(static_cast<uint8_t>(number & 0xFF));
            number >>= 8;
        }
    }

    uint64_t readNumber(const Bytes& input, size_t& pos, int bytes)
    {
        if (pos > input.size() || input.size() - pos < static_cast<size_t>(bytes))
        {
            throw std::runtime_error("Incomplete data");
        }

        uint64_t number = 0;
        for (int i = 0; i < bytes; ++i)
        {
            number |= static_cast<uint64_t>(input[pos++]) << (8 * i);
        }
        return number;
    }

    std::vector<Token> lz77Compress(const Bytes& data)
    {
        std::vector<Token> tokens;
        size_t pos = 0;

        while (pos < data.size())
        {
            size_t bestLength = 0;
            size_t bestOffset = 0;
            size_t windowStart = pos > WINDOW_SIZE ? pos - WINDOW_SIZE : 0;
            size_t limit = std::min(MAX_MATCH, data.size() - pos - 1);

            for (size_t i = windowStart; i < pos && bestLength < limit; ++i)
            {
                size_t length = 0;
                while (length < limit && data[i + length] == data[pos + length])
                {
                    ++length;
                }
                if (length > bestLength)
                {
                    bestLength = length;
                    bestOffset = pos - i;
                }
            }

            Token token;
            token.offset = static_cast<uint16_t>(bestOffset);
            token.length = static_cast<uint16_t>(bestLength);
            token.next = data[pos + bestLength];
            tokens.push_back(token);

            pos += bestLength + 1;
        }
        return tokens;
    }

    Bytes lz77Decompress(const std::vector<Token>& tokens)
    {
        Bytes result;

        for (const Token& token : tokens)
        {
            if (token.offset > result.size() || token.offset > WINDOW_SIZE ||
                token.length > MAX_MATCH ||
                ((token.offset == 0) != (token.length == 0)))
            {
                throw std::runtime_error("Invalid LZ77 token");
            }

            size_t start = result.size() - token.offset;
            for (size_t i = 0; i < token.length; ++i)
            {
                result.push_back(result[start + i]);
            }
            result.push_back(token.next);
        }
        return result;
    }

    Bytes tokensToBytes(const std::vector<Token>& tokens)
    {
        Bytes output;
        for (const Token& token : tokens)
        {
            writeNumber(output, token.offset, 2);
            writeNumber(output, token.length, 2);
            output.push_back(token.next);
        }
        return output;
    }

    std::vector<Token> bytesToTokens(const Bytes& data)
    {
        if (data.size() % 5 != 0)
        {
            throw std::runtime_error("Invalid token data");
        }

        std::vector<Token> tokens;
        size_t pos = 0;
        while (pos < data.size())
        {
            Token token;
            token.offset = static_cast<uint16_t>(readNumber(data, pos, 2));
            token.length = static_cast<uint16_t>(readNumber(data, pos, 2));
            token.next = data[pos++];
            tokens.push_back(token);
        }
        return tokens;
    }

    Codes buildCodes(const Bytes& data)
    {
        std::map<uint8_t, size_t> frequency;
        std::vector<Bytes> nodes;
        std::vector<size_t> weights;
        Codes codes;

        for (uint8_t symbol : data)
        {
            if (frequency[symbol] == 0)
            {
                nodes.push_back({ symbol });
            }
            ++frequency[symbol];
        }
        for (const Bytes& node : nodes)
        {
            weights.push_back(frequency[node[0]]);
        }

        if (nodes.size() == 1)
        {
            codes[nodes[0][0]] = "0";
            return codes;
        }

        while (nodes.size() > 1)
        {
            size_t min1 = 0;
            size_t min2 = 1;
            if (weights[min2] < weights[min1])
            {
                std::swap(min1, min2);
            }
            for (size_t i = 2; i < weights.size(); ++i)
            {
                if (weights[i] < weights[min1])
                {
                    min2 = min1;
                    min1 = i;
                }
                else if (weights[i] < weights[min2])
                {
                    min2 = i;
                }
            }

            for (uint8_t symbol : nodes[min1])
            {
                codes[symbol] = "0" + codes[symbol];
            }
            for (uint8_t symbol : nodes[min2])
            {
                codes[symbol] = "1" + codes[symbol];
            }

            Bytes newNode = nodes[min1];
            newNode.insert(newNode.end(), nodes[min2].begin(), nodes[min2].end());
            size_t newWeight = weights[min1] + weights[min2];

            size_t high = std::max(min1, min2);
            size_t low = std::min(min1, min2);
            nodes.erase(nodes.begin() + high);
            weights.erase(weights.begin() + high);
            nodes.erase(nodes.begin() + low);
            weights.erase(weights.begin() + low);

            nodes.push_back(newNode);
            weights.push_back(newWeight);
        }
        return codes;
    }

    Bytes huffmanEncode(const Bytes& data)
    {
        Codes codes = buildCodes(data);
        Bytes output;

        writeNumber(output, data.size(), 8);
        writeNumber(output, codes.size(), 2);

        for (const auto& entry : codes)
        {
            output.push_back(entry.first);
            writeNumber(output, entry.second.size(), 2);
            for (char bit : entry.second)
            {
                output.push_back(static_cast<uint8_t>(bit));
            }
        }

        uint8_t byte = 0;
        int bitCount = 0;
        for (uint8_t symbol : data)
        {
            for (char bit : codes.at(symbol))
            {
                byte = static_cast<uint8_t>((byte << 1) | (bit - '0'));
                ++bitCount;
                if (bitCount == 8)
                {
                    output.push_back(byte);
                    byte = 0;
                    bitCount = 0;
                }
            }
        }
        if (bitCount > 0)
        {
            output.push_back(static_cast<uint8_t>(byte << (8 - bitCount)));
        }
        return output;
    }

    Bytes huffmanDecode(const Bytes& input)
    {
        size_t pos = 0;
        uint64_t originalSize = readNumber(input, pos, 8);
        uint64_t uniqueCount = readNumber(input, pos, 2);

        if (uniqueCount == 0 || uniqueCount > 256 ||
            originalSize == 0 || originalSize % 5 != 0)
        {
            throw std::runtime_error("Invalid header");
        }

        std::map<std::string, uint8_t> reverseCodes;
        bool used[256] = {};
        size_t maxLength = 0;
        for (size_t i = 0; i < uniqueCount; ++i)
        {
            uint8_t symbol = static_cast<uint8_t>(readNumber(input, pos, 1));
            size_t length = static_cast<size_t>(readNumber(input, pos, 2));
            if (used[symbol] || length == 0 || length > 255 ||
                length > input.size() - pos)
            {
                throw std::runtime_error("Invalid code table");
            }
            used[symbol] = true;

            std::string code;
            for (size_t j = 0; j < length; ++j)
            {
                char bit = static_cast<char>(input[pos++]);
                if (bit != '0' && bit != '1')
                {
                    throw std::runtime_error("Invalid bit");
                }
                code += bit;
            }

            for (const auto& entry : reverseCodes)
            {
                if (code.compare(0, entry.first.size(), entry.first) == 0 ||
                    entry.first.compare(0, code.size(), code) == 0)
                {
                    throw std::runtime_error("Invalid prefix code");
                }
            }
            reverseCodes[code] = symbol;
            maxLength = std::max(maxLength, length);
        }

        Bytes result;
        std::string code;

        while (pos < input.size())
        {
            uint8_t byte = input[pos++];
            for (int i = 7; i >= 0; --i)
            {
                code += ((byte >> i) & 1) ? '1' : '0';
                auto found = reverseCodes.find(code);
                if (found != reverseCodes.end())
                {
                    result.push_back(found->second);
                    code.clear();
                    if (result.size() == originalSize)
                    {
                        return result;
                    }
                }
                else if (code.size() >= maxLength)
                {
                    throw std::runtime_error("Invalid bit stream");
                }
            }
        }
        throw std::runtime_error("Incomplete bit stream");
    }

}

std::vector<uint8_t> deflate_compress(const std::vector<uint8_t>& input)
{
    if (input.empty())
    {
        return {};
    }

    auto tokens = deflate_detail::lz77Compress(input);
    auto bytes = deflate_detail::tokensToBytes(tokens);
    return deflate_detail::huffmanEncode(bytes);
}

std::vector<uint8_t> deflate_decompress(const std::vector<uint8_t>& input) {
    if (input.empty()) {
        return {};
    }

    auto bytes = deflate_detail::huffmanDecode(input);
    auto tokens = deflate_detail::bytesToTokens(bytes);
    return deflate_detail::lz77Decompress(tokens);
}
