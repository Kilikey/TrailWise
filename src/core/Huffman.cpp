#include "core/Huffman.h"

#include <cstdint>

#include "core/Heap.h"
#include "core/Vector.h"

namespace ds {
namespace {

struct Node {
    int left = -1;
    int right = -1;
    int sym = -1;
    long long freq = 0;
};

struct HItem {
    long long freq;
    int idx;
};

struct HCmp {
    bool operator()(const HItem& a, const HItem& b) const {
        if (a.freq != b.freq) return a.freq < b.freq;  // 小频率优先（小顶堆）
        return a.idx < b.idx;
    }
};

class BitWriter {
public:
    void put(int bit) {
        cur_ = static_cast<unsigned char>((cur_ << 1) | (bit ? 1 : 0));
        ++bits_;
        if (bits_ == 8) {
            out_.push_back(static_cast<char>(cur_));
            cur_ = 0;
            bits_ = 0;
        }
    }
    void putByte(int v) {
        for (int i = 7; i >= 0; --i) put((v >> i) & 1);
    }
    void flush() {
        if (bits_ > 0) {
            cur_ = static_cast<unsigned char>(cur_ << (8 - bits_));
            out_.push_back(static_cast<char>(cur_));
            cur_ = 0;
            bits_ = 0;
        }
    }
    const std::string& bytes() const { return out_; }

private:
    std::string out_;
    unsigned char cur_ = 0;
    int bits_ = 0;
};

class BitReader {
public:
    explicit BitReader(const std::string& s) : s_(s) {}
    int get() {
        if (bitsLeft_ == 0) {
            if (pos_ >= s_.size()) return -1;
            cur_ = static_cast<unsigned char>(s_[pos_++]);
            bitsLeft_ = 8;
        }
        const int b = (cur_ >> (bitsLeft_ - 1)) & 1;
        --bitsLeft_;
        return b;
    }
    int getByte() {
        int v = 0;
        for (int i = 0; i < 8; ++i) {
            const int b = get();
            if (b < 0) return -1;
            v = (v << 1) | b;
        }
        return v;
    }

private:
    const std::string& s_;
    std::size_t pos_ = 0;
    unsigned char cur_ = 0;
    int bitsLeft_ = 0;
};

// 日记/中文 UTF-8 语料统计的字节频率（每个字节至少 1，保证任意字节都可编码）。
// 静态表省掉每篇日记重复存 Huffman 树的 ~80–100 字节开销；自适应树作为备选。
const int kStaticFreq[256] = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 25, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    149, 61, 100, 24, 65, 59, 66, 43, 83, 70, 39, 43, 153, 82, 59, 57,
    52, 33, 41, 23, 41, 26, 29, 78, 49, 38, 72, 70, 86, 69, 14, 41,
    29, 50, 31, 24, 61, 85, 45, 34, 41, 30, 28, 28, 27, 66, 62, 46,
    63, 42, 22, 18, 33, 22, 25, 37, 120, 67, 107, 58, 105, 52, 64, 55,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 77, 168, 553, 320, 185, 173, 162, 1, 1, 1, 1, 84,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
};

void buildTree(const int freq[256], Vector<Node>& nodes, int& root) {
    Heap<HItem, HCmp> heap;
    for (int s = 0; s < 256; ++s) {
        if (freq[s] <= 0) continue;
        Node n;
        n.sym = s;
        n.freq = freq[s];
        nodes.push_back(n);
        heap.push({n.freq, static_cast<int>(nodes.size()) - 1});
    }
    root = -1;
    if (heap.empty()) return;
    while (heap.size() > 1) {
        const HItem a = heap.pop();
        const HItem b = heap.pop();
        Node p;
        p.left = a.idx;
        p.right = b.idx;
        p.freq = a.freq + b.freq;
        nodes.push_back(p);
        heap.push({p.freq, static_cast<int>(nodes.size()) - 1});
    }
    root = heap.pop().idx;
}

void makeCodes(const Vector<Node>& nodes, int root, std::string code[256]) {
    auto gen = [&nodes, &code](auto&& self, int idx, const std::string& prefix) -> void {
        const Node& n = nodes[static_cast<std::size_t>(idx)];
        if (n.sym >= 0) {
            code[n.sym] = prefix.empty() ? std::string("0") : prefix;
            return;
        }
        self(self, n.left, prefix + "0");
        self(self, n.right, prefix + "1");
    };
    if (root >= 0) gen(gen, root, std::string());
}

void writeTree(const Vector<Node>& nodes, int idx, BitWriter& bw) {
    const Node& n = nodes[static_cast<std::size_t>(idx)];
    if (n.sym >= 0) {
        bw.put(1);
        bw.putByte(n.sym);
    } else {
        bw.put(0);
        writeTree(nodes, n.left, bw);
        writeTree(nodes, n.right, bw);
    }
}

int readTree(BitReader& br, Vector<Node>& nodes) {
    const int b = br.get();
    if (b < 0) return -1;
    if (b == 1) {
        const int sym = br.getByte();
        if (sym < 0) return -1;
        Node n;
        n.sym = sym;
        nodes.push_back(n);
        return static_cast<int>(nodes.size()) - 1;
    }
    const int l = readTree(br, nodes);
    if (l < 0) return -1;
    const int r = readTree(br, nodes);
    if (r < 0) return -1;
    Node n;
    n.left = l;
    n.right = r;
    nodes.push_back(n);
    return static_cast<int>(nodes.size()) - 1;
}

void encodeData(const std::string& raw, const std::string code[256], BitWriter& bw) {
    for (unsigned char c : raw) {
        for (char bit : code[c]) bw.put(bit == '1' ? 1 : 0);
    }
}

std::string decodeData(BitReader& br, const Vector<Node>& nodes, int root, std::uint32_t n) {
    std::string out;
    out.resize(static_cast<std::size_t>(n));
    std::size_t pos = 0;
    int cur = root;
    while (pos < static_cast<std::size_t>(n)) {
        if (cur < 0) return std::string();
        const Node& nd = nodes[static_cast<std::size_t>(cur)];
        if (nd.sym >= 0) {
            out[pos++] = static_cast<char>(nd.sym);
            cur = root;
            continue;
        }
        const int b = br.get();
        if (b < 0) return std::string();
        cur = b ? nd.right : nd.left;
    }
    return out;
}

std::string makePacked(unsigned char mode, std::uint32_t n, const std::string& payload) {
    std::string packed;
    packed.reserve(5 + payload.size());
    packed.push_back(static_cast<char>(mode));
    for (int i = 0; i < 4; ++i) packed.push_back(static_cast<char>((n >> (8 * i)) & 0xFF));
    packed += payload;
    return packed;
}

std::string compressAdaptive(const std::string& raw) {
    int freq[256] = {0};
    for (unsigned char c : raw) ++freq[c];
    Vector<Node> nodes;
    int root = -1;
    buildTree(freq, nodes, root);
    std::string codes[256];
    makeCodes(nodes, root, codes);
    BitWriter bw;
    writeTree(nodes, root, bw);
    encodeData(raw, codes, bw);
    bw.flush();
    return bw.bytes();
}

std::string compressStatic(const std::string& raw) {
    Vector<Node> nodes;
    int root = -1;
    buildTree(kStaticFreq, nodes, root);
    std::string codes[256];
    makeCodes(nodes, root, codes);
    BitWriter bw;
    encodeData(raw, codes, bw);
    bw.flush();
    return bw.bytes();
}

}  // namespace

std::string huffmanCompress(const std::string& raw) {
    if (raw.empty()) return std::string();
    const std::uint32_t n = static_cast<std::uint32_t>(raw.size());
    const std::string adaptive = compressAdaptive(raw);
    const std::string stat = compressStatic(raw);
    const std::string aPacked = makePacked(0, n, adaptive);
    const std::string sPacked = makePacked(1, n, stat);
    const std::string rPacked = makePacked(2, n, raw);
    const std::string* best = &aPacked;
    if (sPacked.size() < best->size()) best = &sPacked;
    if (rPacked.size() < best->size()) best = &rPacked;
    return *best;
}

std::string huffmanDecompress(const std::string& packed) {
    if (packed.empty() || packed.size() < 5) return std::string();
    const unsigned char mode = static_cast<unsigned char>(packed[0]);
    std::uint32_t n = 0;
    for (int i = 0; i < 4; ++i) {
        n |= static_cast<std::uint32_t>(static_cast<unsigned char>(packed[static_cast<std::size_t>(1 + i)]))
             << (8 * i);
    }
    const std::string payload = packed.substr(5);
    if (mode == 2) {
        if (payload.size() < n) return std::string();
        return payload.substr(0, n);
    }
    BitReader br(payload);
    Vector<Node> nodes;
    int root = -1;
    if (mode == 0) {
        root = readTree(br, nodes);
    } else if (mode == 1) {
        buildTree(kStaticFreq, nodes, root);
    } else {
        return std::string();
    }
    if (root < 0) return std::string();
    return decodeData(br, nodes, root, n);
}

std::string base64Encode(const std::string& raw) {
    static const char* kTab =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((raw.size() + 2) / 3 * 4);
    std::size_t i = 0;
    while (i + 3 <= raw.size()) {
        const unsigned int v =
            (static_cast<unsigned char>(raw[i]) << 16) |
            (static_cast<unsigned char>(raw[i + 1]) << 8) |
            static_cast<unsigned char>(raw[i + 2]);
        out.push_back(kTab[(v >> 18) & 63]);
        out.push_back(kTab[(v >> 12) & 63]);
        out.push_back(kTab[(v >> 6) & 63]);
        out.push_back(kTab[v & 63]);
        i += 3;
    }
    const std::size_t rem = raw.size() - i;
    if (rem == 1) {
        const unsigned int v = static_cast<unsigned int>(static_cast<unsigned char>(raw[i])) << 16;
        out.push_back(kTab[(v >> 18) & 63]);
        out.push_back(kTab[(v >> 12) & 63]);
        out.push_back('=');
        out.push_back('=');
    } else if (rem == 2) {
        const unsigned int v = (static_cast<unsigned int>(static_cast<unsigned char>(raw[i])) << 16) |
                               (static_cast<unsigned int>(static_cast<unsigned char>(raw[i + 1])) << 8);
        out.push_back(kTab[(v >> 18) & 63]);
        out.push_back(kTab[(v >> 12) & 63]);
        out.push_back(kTab[(v >> 6) & 63]);
        out.push_back('=');
    }
    return out;
}

std::string base64Decode(const std::string& b64) {
    int tab[256];
    for (int i = 0; i < 256; ++i) tab[i] = -1;
    const char* chars =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for (int i = 0; i < 64; ++i) tab[static_cast<unsigned char>(chars[i])] = i;
    std::string out;
    out.reserve(b64.size() / 4 * 3);
    int acc = 0;
    int bits = 0;
    for (unsigned char c : b64) {
        if (c == '=') break;
        const int v = tab[c];
        if (v < 0) continue;
        acc = (acc << 6) | v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out.push_back(static_cast<char>((acc >> bits) & 0xFF));
        }
    }
    return out;
}

}  // namespace ds
