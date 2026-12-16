// F13 无损压缩：自适应 Huffman（UTF-8 字节级）+ Base64；仅用自研 Vector / Heap
#pragma once

#include <string>

namespace ds {

// 对任意字节串做 Huffman 压缩；空串返回空串。
// 载荷格式：[4 字节小端原始长度][前序编码的 Huffman 树][数据位流，末字节补 0]
std::string huffmanCompress(const std::string& raw);

// huffmanCompress 的逆过程；格式非法时返回空串。
std::string huffmanDecompress(const std::string& packed);

// 标准 Base64（带 '=' 填充）；用于把压缩后的二进制写入 CSV 的 comp 字段。
std::string base64Encode(const std::string& raw);
std::string base64Decode(const std::string& b64);

}  // namespace ds
