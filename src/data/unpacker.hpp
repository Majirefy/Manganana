// free_manga —— Dean Edwards P.A.C.K.E.R. 解包（漫画柜章节页 imgCode）
// 算法与 node 参考实现 tools/ref_unpack.mjs 一致（已对真实话页端到端验证）。
#pragma once

#include <string>

namespace manganana {

// 非 packed（找不到尾部 }('…',base,count,'…'.split('|'),start,encode)）时原样返回
std::string packerUnpack(const std::string& packed);

}  // namespace manganana
