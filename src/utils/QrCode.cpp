#include "QrCode.h"

#include <QtGlobal>
#include <QByteArray>
#include <vector>

// 极简 QR Code 编码器实现（字节模式 / EC 等级 M / 版本 1..10）。
// 算法遵循 ISO/IEC 18004，结构与 Nayuki 参考实现一致。

namespace {

// ─── GF(256) 与 Reed-Solomon ────────────────────────────────────────────────

// x * y in GF(256)，既约多项式 0x11D
int gfMul(int x, int y)
{
    int z = 0;
    for (int i = 7; i >= 0; --i) {
        z = (z << 1) ^ ((z >> 7) * 0x11D);
        z ^= ((y >> i) & 1) * x;
    }
    return z & 0xFF;
}

// 生成 degree 次 RS 生成多项式（系数按降幂，长度 degree）
QByteArray rsDivisor(int degree)
{
    QByteArray result(degree, 0);
    result[degree - 1] = 1;              // 首项 x^0 系数（最高位）
    int root = 1;
    for (int i = 0; i < degree; ++i) {
        for (int j = 0; j < result.size(); ++j) {
            result[j] = static_cast<char>(gfMul(static_cast<quint8>(result[j]), root));
            if (j + 1 < result.size())
                result[j] = static_cast<char>(static_cast<quint8>(result[j]) ^ static_cast<quint8>(result[j + 1]));
        }
        root = gfMul(root, 0x02);
    }
    return result;
}

// 对 data 计算 RS 校验码（长度 = divisor.size()）
QByteArray rsRemainder(const QByteArray& data, const QByteArray& divisor)
{
    QByteArray result(divisor.size(), char(0));  // 长度 = degree，初值全 0（信息多项式 × x^deg 取余）
    for (int i = 0; i < data.size(); ++i) {
        int factor = static_cast<quint8>(data[i]) ^ static_cast<quint8>(result[0]);
        result.remove(0, 1);
        result.append(char(0));
        for (int j = 0; j < divisor.size(); ++j)
            result[j] = static_cast<char>(static_cast<quint8>(result[j]) ^ gfMul(static_cast<quint8>(divisor[j]), factor));
    }
    return result;
}

// ─── 版本相关表（EC 等级 M，下标 = 版本号，0 号占位）────────────────────────
// EC 等级 M，下标 = 版本号（0 号占位）。机器码（19 字符）落在版本 2；表覆盖 1..10 备用。
constexpr int ECC_PER_BLOCK_M[11]   = {0, 10, 16, 26, 18, 24, 16, 18, 22, 22, 26};
constexpr int NUM_BLOCKS_M[11]      = {0,  1,  1,  1,  2,  2,  4,  4,  4,  5,  5};

int numRawDataModules(int ver)
{
    int result = (16 * ver + 128) * ver + 64;
    if (ver >= 2) {
        int numAlign = ver / 7 + 2;
        result -= (25 * numAlign - 10) * numAlign - 55;
        if (ver >= 7)
            result -= 36;
    }
    return result;
}

int numDataCodewords(int ver)   // EC level M
{
    return numRawDataModules(ver) / 8 - ECC_PER_BLOCK_M[ver] * NUM_BLOCKS_M[ver];
}

int byteModeLenBits(int ver)
{
    return ver < 10 ? 8 : 16;
}

// ─── 位流 ────────────────────────────────────────────────────────────────────

void appendBits(std::vector<int>& bits, int val, int len)
{
    for (int i = len - 1; i >= 0; --i)
        bits.push_back((val >> i) & 1);
}

// ─── 二维码构建 ──────────────────────────────────────────────────────────────

class Builder {
public:
    Builder(int version)
        : version(version), size(version * 4 + 17),
          modules(size, std::vector<char>(size, 0)),
          isFunction(size, std::vector<char>(size, 0)) {}

    void build(const std::vector<int>& dataBits, int chosenVersion)
    {
        // 数据位 → 数据码字（补到容量）
        int capacityBits = numDataCodewords(chosenVersion) * 8;
        std::vector<int> bits = dataBits;
        appendBits(bits, 0, qMin(4, capacityBits - static_cast<int>(bits.size()))); // 终止符
        appendBits(bits, 0, (8 - static_cast<int>(bits.size()) % 8) % 8);           // 补到字节边界
        for (int pad = 0xEC; static_cast<int>(bits.size()) < capacityBits; pad ^= 0xEC ^ 0x11)
            appendBits(bits, pad, 8);                                                // 填充码字

        QByteArray dataCodewords(bits.size() / 8, 0);
        for (size_t i = 0; i < bits.size(); ++i)
            dataCodewords[static_cast<int>(i / 8)] = static_cast<char>(static_cast<quint8>(dataCodewords[i / 8]) | (bits[i] << (7 - i % 8)));

        QByteArray all = addEccAndInterleave(dataCodewords, chosenVersion);

        drawFunctionPatterns();
        drawCodewords(all);

        // 选择惩罚分最小的掩码
        int bestMask = 0;
        long long minPenalty = (1LL << 62);
        for (int m = 0; m < 8; ++m) {
            applyMask(m);
            drawFormatBits(m);
            long long p = penalty();
            if (p < minPenalty) { minPenalty = p; bestMask = m; }
            applyMask(m); // 还原
        }
        applyMask(bestMask);
        drawFormatBits(bestMask);
    }

    const std::vector<std::vector<char>>& matrix() const { return modules; }
    int side() const { return size; }

private:
    int version;
    int size;
    std::vector<std::vector<char>> modules;
    std::vector<std::vector<char>> isFunction;

    static bool getBit(int x, int i) { return ((x >> i) & 1) != 0; }

    void setFunctionModule(int x, int y, bool isDark)
    {
        if (x < 0 || x >= size || y < 0 || y >= size) return;
        modules[y][x] = isDark ? 1 : 0;
        isFunction[y][x] = 1;
    }

    // 分块 + RS 纠错 + 交织
    QByteArray addEccAndInterleave(const QByteArray& data, int ver)
    {
        int numBlocks = NUM_BLOCKS_M[ver];
        int blockEccLen = ECC_PER_BLOCK_M[ver];
        int rawCodewords = numRawDataModules(ver) / 8;
        int numShortBlocks = numBlocks - rawCodewords % numBlocks;
        int shortBlockLen = rawCodewords / numBlocks;

        std::vector<QByteArray> blocks;
        QByteArray rsDiv = rsDivisor(blockEccLen);
        int k = 0;
        for (int i = 0; i < numBlocks; ++i) {
            int datLen = shortBlockLen - blockEccLen + (i < numShortBlocks ? 0 : 1);
            QByteArray dat = data.mid(k, datLen);
            k += datLen;
            QByteArray block(shortBlockLen + 1, 0);
            for (int t = 0; t < dat.size(); ++t) block[t] = dat[t];
            QByteArray ecc = rsRemainder(dat, rsDiv);
            for (int t = 0; t < ecc.size(); ++t)
                block[block.size() - blockEccLen + t] = ecc[t];
            blocks.push_back(block);
        }

        QByteArray result(rawCodewords, 0);
        int out = 0;
        for (int i = 0; i < blocks[0].size(); ++i) {
            for (int j = 0; j < numBlocks; ++j) {
                if (i != shortBlockLen - blockEccLen || j >= numShortBlocks)
                    result[out++] = blocks[j][i];
            }
        }
        return result;
    }

    QList<int> alignmentPositions()
    {
        QList<int> result;
        if (version == 1) return result;
        int numAlign = version / 7 + 2;
        int step = (version * 4 + numAlign * 2 + 1) / (numAlign * 2 - 2) * 2;
        result.append(6);
        QList<int> tail;
        int pos = size - 7;
        for (int i = 0; i < numAlign - 1; ++i) {
            tail.prepend(pos);
            pos -= step;
        }
        result.append(tail);
        return result;
    }

    void drawFinderPattern(int x, int y)
    {
        for (int dy = -4; dy <= 4; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                int dist = qMax(qAbs(dx), qAbs(dy));
                int xx = x + dx, yy = y + dy;
                if (0 <= xx && xx < size && 0 <= yy && yy < size)
                    setFunctionModule(xx, yy, dist != 2 && dist != 4);
            }
        }
    }

    void drawAlignmentPattern(int x, int y)
    {
        for (int dy = -2; dy <= 2; ++dy)
            for (int dx = -2; dx <= 2; ++dx)
                setFunctionModule(x + dx, y + dy, qMax(qAbs(dx), qAbs(dy)) != 1);
    }

    void drawFormatBits(int msk)
    {
        const int eclFormatBits = 0; // EC level M => 00
        int data = (eclFormatBits << 3) | msk;
        int rem = data;
        for (int i = 0; i < 10; ++i)
            rem = (rem << 1) ^ ((rem >> 9) * 0x537);
        int bits = ((data << 10) | rem) ^ 0x5412;

        // 第一份拷贝
        for (int i = 0; i <= 5; ++i)  setFunctionModule(8, i, getBit(bits, i));
        setFunctionModule(8, 7, getBit(bits, 6));
        setFunctionModule(8, 8, getBit(bits, 7));
        setFunctionModule(7, 8, getBit(bits, 8));
        for (int i = 9; i < 15; ++i)  setFunctionModule(14 - i, 8, getBit(bits, i));

        // 第二份拷贝
        for (int i = 0; i < 8; ++i)   setFunctionModule(size - 1 - i, 8, getBit(bits, i));
        for (int i = 8; i < 15; ++i)  setFunctionModule(8, size - 15 + i, getBit(bits, i));
        setFunctionModule(8, size - 8, true); // 固定深色模块
    }

    void drawVersion()
    {
        if (version < 7) return;
        int rem = version;
        for (int i = 0; i < 12; ++i)
            rem = (rem << 1) ^ ((rem >> 11) * 0x1F25);
        int bits = (version << 12) | rem;
        for (int i = 0; i < 18; ++i) {
            bool bit = getBit(bits, i);
            int a = size - 11 + i % 3;
            int b = i / 3;
            setFunctionModule(a, b, bit);
            setFunctionModule(b, a, bit);
        }
    }

    void drawFunctionPatterns()
    {
        // 时序图案
        for (int i = 0; i < size; ++i) {
            setFunctionModule(6, i, i % 2 == 0);
            setFunctionModule(i, 6, i % 2 == 0);
        }
        // 三个定位图案
        drawFinderPattern(3, 3);
        drawFinderPattern(size - 4, 3);
        drawFinderPattern(3, size - 4);
        // 校正图案
        QList<int> pos = alignmentPositions();
        int n = pos.size();
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                if (!((i == 0 && j == 0) || (i == 0 && j == n - 1) || (i == n - 1 && j == 0)))
                    drawAlignmentPattern(pos[i], pos[j]);
            }
        }
        // 预留格式区
        drawFormatBits(0);
        drawVersion();
    }

    void drawCodewords(const QByteArray& data)
    {
        int i = 0;
        for (int right = size - 1; right >= 1; right -= 2) {
            if (right == 6) right = 5;
            for (int vert = 0; vert < size; ++vert) {
                for (int j = 0; j < 2; ++j) {
                    int x = right - j;
                    bool upward = ((right + 1) & 2) == 0;
                    int y = upward ? size - 1 - vert : vert;
                    if (!isFunction[y][x] && i < data.size() * 8) {
                        modules[y][x] = getBit(static_cast<quint8>(data[i >> 3]), 7 - (i & 7)) ? 1 : 0;
                        ++i;
                    }
                }
            }
        }
    }

    void applyMask(int msk)
    {
        for (int i = 0; i < size; ++i) {        // row
            for (int j = 0; j < size; ++j) {    // col
                bool invert = false;
                switch (msk) {
                    case 0: invert = (i + j) % 2 == 0; break;
                    case 1: invert = i % 2 == 0; break;
                    case 2: invert = j % 3 == 0; break;
                    case 3: invert = (i + j) % 3 == 0; break;
                    case 4: invert = (i / 2 + j / 3) % 2 == 0; break;
                    case 5: invert = (i * j) % 2 + (i * j) % 3 == 0; break;
                    case 6: invert = ((i * j) % 2 + (i * j) % 3) % 2 == 0; break;
                    case 7: invert = ((i + j) % 2 + (i * j) % 3) % 2 == 0; break;
                    default: break;
                }
                if (invert && !isFunction[i][j])
                    modules[i][j] = modules[i][j] ? 0 : 1;
            }
        }
    }

    // ─── 掩码惩罚分（4 条规则）────────────────────────────────────────────
    long long penalty()
    {
        long long result = 0;
        const int sz = size;

        auto finderCount = [](const std::vector<int>& h) -> int {
            int n = h[1];
            bool core = n > 0 && h[2] == n && h[3] == n * 3 && h[4] == n && h[5] == n;
            return (core && h[0] >= n * 4 && h[6] >= n ? 1 : 0)
                 + (core && h[6] >= n * 4 && h[0] >= n ? 1 : 0);
        };
        auto addHist = [sz](int cur, std::vector<int>& h) {
            if (h[0] == 0) cur += sz;
            for (int i = static_cast<int>(h.size()) - 1; i > 0; --i) h[i] = h[i - 1];
            h[0] = cur;
        };
        auto terminate = [&](bool runColor, int runLen, std::vector<int>& h) -> int {
            if (runColor) { addHist(runLen, h); runLen = 0; }
            runLen += sz;
            addHist(runLen, h);
            return finderCount(h);
        };

        // 规则 1 + 3：行
        for (int y = 0; y < sz; ++y) {
            bool runColor = false; int run = 0; std::vector<int> hist(7, 0);
            for (int x = 0; x < sz; ++x) {
                if (modules[y][x] == (runColor ? 1 : 0)) {
                    ++run;
                    if (run == 5) result += 3; else if (run > 5) result += 1;
                } else {
                    addHist(run, hist);
                    if (!runColor) result += finderCount(hist) * 40;
                    runColor = modules[y][x] != 0;
                    run = 1;
                }
            }
            result += terminate(runColor, run, hist) * 40;
        }
        // 规则 1 + 3：列
        for (int x = 0; x < sz; ++x) {
            bool runColor = false; int run = 0; std::vector<int> hist(7, 0);
            for (int y = 0; y < sz; ++y) {
                if (modules[y][x] == (runColor ? 1 : 0)) {
                    ++run;
                    if (run == 5) result += 3; else if (run > 5) result += 1;
                } else {
                    addHist(run, hist);
                    if (!runColor) result += finderCount(hist) * 40;
                    runColor = modules[y][x] != 0;
                    run = 1;
                }
            }
            result += terminate(runColor, run, hist) * 40;
        }
        // 规则 2：2x2 同色块
        for (int y = 0; y < sz - 1; ++y) {
            for (int x = 0; x < sz - 1; ++x) {
                char c = modules[y][x];
                if (c == modules[y][x + 1] && c == modules[y + 1][x] && c == modules[y + 1][x + 1])
                    result += 3;
            }
        }
        // 规则 4：深色比例
        int dark = 0;
        for (int y = 0; y < sz; ++y)
            for (int x = 0; x < sz; ++x)
                if (modules[y][x]) ++dark;
        int total = sz * sz;
        int k = (qAbs(dark * 20 - total * 10) + total - 1) / total - 1;
        result += static_cast<long long>(k) * 10;
        return result;
    }
};

} // namespace

namespace QrCode {

QStringList encode(const QString& text)
{
    const QByteArray bytes = text.toUtf8();
    const int len = bytes.size();

    // 选择可容纳的最小版本（1..10）
    int chosen = -1;
    for (int ver = 1; ver <= 10; ++ver) {
        int neededBits = 4 + byteModeLenBits(ver) + len * 8;
        if (neededBits <= numDataCodewords(ver) * 8) { chosen = ver; break; }
    }
    if (chosen < 0)
        return QStringList(); // 文本过长

    // 数据位
    std::vector<int> bits;
    appendBits(bits, 4, 4);                       // 字节模式 0100
    appendBits(bits, len, byteModeLenBits(chosen));
    for (int i = 0; i < len; ++i)
        appendBits(bits, static_cast<quint8>(bytes[i]), 8);

    Builder b(chosen);
    b.build(bits, chosen);

    QStringList rows;
    const auto& m = b.matrix();
    int n = b.side();
    rows.reserve(n);
    for (int y = 0; y < n; ++y) {
        QString row;
        row.reserve(n);
        for (int x = 0; x < n; ++x)
            row.append(m[y][x] ? QLatin1Char('1') : QLatin1Char('0'));
        rows.append(row);
    }
    return rows;
}

} // namespace QrCode
