// 标准 SHA-256（F15 口令散列：sha256(salt + password)）
#pragma once

#include <string>

namespace ds {

// 返回 64 位小写十六进制摘要
std::string sha256Hex(const std::string& data);

}  // namespace ds
