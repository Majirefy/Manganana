// LZString decompressFromBase64 —— 忠实移植 lz-string 1.5.0（MIT）_decompress
// 上游调用：_decompress(input.length, 32, i => base64Index(input[i]))
// 差异适配：JS 字符串是 UTF-16 code unit；本移植输出 UTF-8（漫画柜 keys 含中文）。
//   → charAt(0) 语义用 firstCharUtf8() 复刻（按 code point 而非字节）。
#include "data/lzstring.hpp"

#include <cstring>
#include <string>
#include <vector>

namespace manganana {
namespace {

const char* keyStrBase64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int base64Index(char c) {
    const char* p = static_cast<const char*>(std::memchr(keyStrBase64, c, 64));
    return p ? static_cast<int>(p - keyStrBase64) : -1;
}

// String.fromCharCode(code) → UTF-8（code ≤ 65535，BMP；代理区按原值编码，实际数据不出现）
std::string chr(int code) {
    std::string out;
    unsigned cp = static_cast<unsigned>(code);
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
    return out;
}

// JS s.charAt(0) 的 UTF-8 等价：返回首 code point 的 UTF-8 字节序列
std::string firstChar(const std::string& s) {
    if (s.empty()) return "";
    unsigned char b = static_cast<unsigned char>(s[0]);
    size_t n = 1;
    if (b >= 0xF0) n = 4;
    else if (b >= 0xE0) n = 3;
    else if (b >= 0xC0) n = 2;
    if (n > s.size()) n = 1;
    return s.substr(0, n);
}

}  // namespace

std::string lzDecompressFromBase64(const std::string& input) {
    const int resetValue = 32;
    const int length = static_cast<int>(input.size());

    auto getNext = [&](int idx) -> int {
        if (idx < 0 || idx >= length) return 0;  // JS undefined → 按位与后为 0
        int v = base64Index(input[static_cast<size_t>(idx)]);
        return v < 0 ? 0 : v;
    };

    struct Data { int val; int position; int index; };
    Data data = {getNext(0), resetValue, 1};

    // 上游 while(power!=maxpower) 读位模式（LSB first）
    auto readBits = [&](int count) -> int {
        int bits = 0, power = 1, maxpower = 1 << count;
        while (power != maxpower) {
            int resb = data.val & data.position;
            data.position >>= 1;
            if (data.position == 0) {
                data.position = resetValue;
                data.val = getNext(data.index++);
            }
            bits |= (resb > 0 ? 1 : 0) * power;
            power <<= 1;
        }
        return bits;
    };

    std::vector<std::string> dictionary(4);  // 上游 dictionary[0..2]=0,1,2（永不被读取）
    int enlargeIn = 4;
    int dictSize = 4;
    int numBits = 3;

    int bits = readBits(2);
    std::string c;
    switch (bits) {
        case 0: c = chr(readBits(8)); break;
        case 1: c = chr(readBits(16)); break;
        default: return "";  // case 2 → 上游 return ""
    }
    dictionary[3] = c;
    std::string w = c;
    std::string result = c;

    while (true) {
        if (data.index > length) return "";

        int cb = readBits(numBits);
        switch (cb) {
            case 0:
                if (dictSize + 1 > static_cast<int>(dictionary.size())) dictionary.resize(dictSize + 1);
                dictionary[dictSize++] = chr(readBits(8));
                cb = dictSize - 1;
                enlargeIn--;
                break;
            case 1:
                if (dictSize + 1 > static_cast<int>(dictionary.size())) dictionary.resize(dictSize + 1);
                dictionary[dictSize++] = chr(readBits(16));
                cb = dictSize - 1;
                enlargeIn--;
                break;
            case 2:
                return result;
        }

        if (enlargeIn == 0) {
            enlargeIn = 1 << numBits;
            numBits++;
        }

        std::string entry;
        if (cb >= 0 && cb < static_cast<int>(dictionary.size()) && !dictionary[static_cast<size_t>(cb)].empty()) {
            entry = dictionary[static_cast<size_t>(cb)];
        } else if (cb == dictSize) {
            entry = w + firstChar(w);
        } else {
            return "";  // 上游 return null
        }
        result += entry;

        // 上游: dictionary[dictSize++] = w + entry.charAt(0)
        if (dictSize + 1 > static_cast<int>(dictionary.size())) dictionary.resize(dictSize + 1);
        dictionary[dictSize++] = w + firstChar(entry);
        enlargeIn--;

        w = entry;

        if (enlargeIn == 0) {
            enlargeIn = 1 << numBits;
            numBits++;
        }
    }
}

}  // namespace manganana
