// free_manga —— LZString decompressFromBase64（漫画柜章节解包用）
// 移植自 lz-string 1.5.0（MIT, https://github.com/pieroxy/lz-string）
// 仅实现 decompressFromBase64 及其依赖的 _decompress 核心；不含 compress 方向。
#pragma once

#include <string>

namespace manganana {

// 失败时返回空串（上游返回 ""，异常返回 null——统一为空）
std::string lzDecompressFromBase64(const std::string& input);

}  // namespace manganana
