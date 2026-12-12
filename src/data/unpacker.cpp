// free_manga —— Dean Edwards packer 解包实现
// 正向解析（不用正则回溯）：定位 function(p,a,c,k,e,d){ → 括号配对 → 解析调用实参
// → 按 encode(c,base) 生成 token，整词替换还原 payload。
#include "data/unpacker.hpp"

#include <cctype>
#include <string>
#include <vector>

namespace manganana {
namespace {

const char* kPackerHead = "function(p,a,c,k,e,d){";

char digitChar(int v) {
    if (v < 10) return static_cast<char>('0' + v);
    if (v < 36) return static_cast<char>('a' + (v - 10));
    return static_cast<char>('A' + (v - 36));  // (c%base)>35 → String.fromCharCode(c+29)
}

std::string encodeToken(int c, int base) {
    int r = c % base;
    std::string head = (c < base) ? std::string() : encodeToken(c / base, base);
    return head + digitChar(r);
}

bool isWord(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}

// 从 openPos（'{'）找配对 '}'；跳过字符串字面量与注释
size_t matchBrace(const std::string& s, size_t openPos) {
    int depth = 0;
    size_t i = openPos;
    while (i < s.size()) {
        char c = s[i];
        if (c == '\'' || c == '"' || c == '`') {
            char q = c;
            ++i;
            while (i < s.size()) {
                if (s[i] == '\\') { i += 2; continue; }
                if (s[i] == q) { ++i; break; }
                ++i;
            }
            continue;
        }
        if (c == '/' && i + 1 < s.size()) {
            if (s[i + 1] == '/') {
                while (i < s.size() && s[i] != '\n') ++i;
                continue;
            }
            if (s[i + 1] == '*') {
                size_t e = s.find("*/", i + 2);
                i = (e == std::string::npos) ? s.size() : e + 2;
                continue;
            }
        }
        if (c == '{') {
            ++depth;
        } else if (c == '}') {
            --depth;
            if (depth == 0) return i;
        }
        ++i;
    }
    return std::string::npos;
}

size_t skipWs(const std::string& s, size_t i) {
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    return i;
}

// 解析字符串字面量；content 为原始内部文本（含转义序列）；返回闭合引号之后的位置
size_t parseStrLit(const std::string& s, size_t pos, size_t& contentStart, size_t& contentEnd) {
    if (pos >= s.size() || (s[pos] != '\'' && s[pos] != '"')) return std::string::npos;
    char q = s[pos];
    size_t i = pos + 1;
    contentStart = i;
    while (i < s.size()) {
        if (s[i] == '\\') { i += 2; continue; }
        if (s[i] == q) break;
        ++i;
    }
    if (i >= s.size()) return std::string::npos;
    contentEnd = i;
    return i + 1;
}

bool parseInt(const std::string& s, size_t& pos, int& out) {
    pos = skipWs(s, pos);
    size_t start = pos;
    while (pos < s.size() && std::isdigit(static_cast<unsigned char>(s[pos]))) ++pos;
    if (pos == start) return false;
    out = std::stoi(s.substr(start, pos - start));
    return true;
}

// 整词替换（等价 JS p.replace(new RegExp('\\b'+token+'\\b','g'), k)）
std::string replaceWholeWord(const std::string& s, const std::string& token, const std::string& repl) {
    if (token.empty()) return s;
    std::string out;
    out.reserve(s.size());
    size_t i = 0;
    while (i < s.size()) {
        if (s.compare(i, token.size(), token) == 0) {
            bool leftOk = (i == 0) || !isWord(s[i - 1]);
            size_t after = i + token.size();
            bool rightOk = (after >= s.size()) || !isWord(s[after]);
            if (leftOk && rightOk) {
                out += repl;
                i = after;
                continue;
            }
        }
        out += s[i++];
    }
    return out;
}

}  // namespace

std::string packerUnpack(const std::string& packed) {
    size_t head = packed.find(kPackerHead);
    if (head == std::string::npos) return packed;  // 未打包
    size_t braceOpen = head + std::string(kPackerHead).size() - 1;
    size_t braceClose = matchBrace(packed, braceOpen);
    if (braceClose == std::string::npos) return packed;

    size_t pos = skipWs(packed, braceClose + 1);
    if (pos >= packed.size() || packed[pos] != '(') return packed;  // 不是 IIFE 调用
    ++pos;

    // 实参 1：payload 字符串
    size_t cs, ce;
    pos = parseStrLit(packed, pos, cs, ce);
    if (pos == std::string::npos) return packed;
    std::string payload = packed.substr(cs, ce - cs);

    if (pos >= packed.size() || packed[pos] != ',') return packed;
    ++pos;
    int base = 0, count = 0;
    if (!parseInt(packed, pos, base) || base < 2) return packed;
    if (pos >= packed.size() || packed[pos] != ',') return packed;
    ++pos;
    if (!parseInt(packed, pos, count) || count <= 0) return packed;
    if (pos >= packed.size() || packed[pos] != ',') return packed;
    ++pos;

    // 实参 3：keys 字符串 + .split('分隔符')
    pos = parseStrLit(packed, pos, cs, ce);
    if (pos == std::string::npos) return packed;
    std::string keysRaw = packed.substr(cs, ce - cs);
    pos = skipWs(packed, pos);
    if (packed.compare(pos, 7, ".split(") != 0) return packed;
    pos += 7;
    size_t dcs, dce;
    pos = parseStrLit(packed, pos, dcs, dce);
    if (pos == std::string::npos) return packed;
    std::string delim = packed.substr(dcs, dce - dcs);
    pos = skipWs(packed, pos);
    if (pos >= packed.size() || packed[pos] != ')') return packed;
    ++pos;
    if (pos >= packed.size() || packed[pos] != ',') return packed;
    ++pos;
    int startArg = 0;
    if (!parseInt(packed, pos, startArg)) return packed;
    (void)startArg;  // 上游传的是 e 初值，替换循环不依赖
    if (pos >= packed.size() || packed[pos] != ',') return packed;
    ++pos;
    // 实参 5：encode（{} / (…) / 裸词），跳到调用闭合 ')'
    pos = skipWs(packed, pos);
    if (pos >= packed.size()) return packed;
    if (packed[pos] == '{') {
        size_t e = matchBrace(packed, pos);
        if (e == std::string::npos) return packed;
        pos = e + 1;
    } else if (packed[pos] == '(') {
        int depth = 0;
        while (pos < packed.size()) {
            if (packed[pos] == '(') ++depth;
            else if (packed[pos] == ')') { --depth; if (depth == 0) break; }
            ++pos;
        }
        ++pos;
    } else {
        while (pos < packed.size() && isWord(packed[pos])) ++pos;
    }

    // 拆 keys
    std::vector<std::string> keys;
    {
        size_t i = 0;
        while (true) {
            size_t bar = (delim.empty()) ? std::string::npos : keysRaw.find(delim, i);
            if (bar == std::string::npos) { keys.push_back(keysRaw.substr(i)); break; }
            keys.push_back(keysRaw.substr(i, bar - i));
            i = bar + delim.size();
        }
    }

    // 替换：c 从 count-1 到 0（与上游 while(c--) 一致）
    std::string out = payload;
    for (int c = count - 1; c >= 0; --c) {
        if (c >= (int)keys.size()) continue;
        const std::string& k = keys[static_cast<size_t>(c)];
        if (k.empty()) continue;  // 上游 if(k[c])
        out = replaceWholeWord(out, encodeToken(c, base), k);
    }
    return out;
}

}  // namespace manganana
