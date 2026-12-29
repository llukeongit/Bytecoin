// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-present The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <primitives/block.h>

#include <hash.h>
#include <protocol.h>
#include <streams.h>


#include <tinyformat.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <memory>
#include <sstream>
#include <span>


namespace {
constexpr std::array<uint32_t, 8> BLAKE2S_IV{
    0x6A09E667, 0xBB67AE85, 0x3C6EF372, 0xA54FF53A,
    0x510E527F, 0x9B05688C, 0x1F83D9AB, 0x5BE0CD19,
};
constexpr uint8_t BLAKE2S_SIGMA[10][16]{
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,15 },
    {14,10, 4, 8, 9,15,13, 6, 1,12, 0, 2,11, 7, 5, 3 },
    {11, 8,12, 0, 5, 2,15,13,10,14, 3, 6, 7, 1, 9, 4 },
    { 7, 9,  3, 1,13,12,11,14, 2, 6, 5,10, 4, 0,15, 8 },
    { 9, 0,  5, 7, 2, 4,10,15,14, 1,11,12, 6, 8, 3,13 },
    { 2,12,  6,10, 0,11,  8, 3, 4,13, 7, 5,15,14, 1, 9 },
    {12, 5,  1,15,14,13, 4,10, 0, 7, 6, 3, 9, 2, 8,11 },
    {13,11,  7,14,12, 1, 3, 9, 5, 0,15, 4, 8, 6, 2,10 },
    { 6,15,14, 9,11, 3, 0, 8,12, 2,13, 7, 1, 4,10, 5 },
    {10, 2,  8, 4, 7, 6, 1, 5,15,11, 9,14, 3,12,13, 0 },
};

uint32_t LoadLE32(const uint8_t* p)
{
    return uint32_t{p[0]} | (uint32_t{p[1]} << 8) | (uint32_t{p[2]} << 16) | (uint32_t{p[3]} << 24);
}

void Blake2sG(std::array<uint32_t, 16>& v, int a, int b, int c, int d, uint32_t x, uint32_t y)
{
    v[a] = v[a] + v[b] + x;
    v[d] = std::rotr(v[d] ^ v[a], 16);
    v[c] += v[d];
    v[b] = std::rotr(v[b] ^ v[c], 12);
    v[a] = v[a] + v[b] + y;
    v[d] = std::rotr(v[d] ^ v[a], 8);
    v[c] += v[d];
    v[b] = std::rotr(v[b] ^ v[c], 7);
}

uint256 Blake2s256(std::span<const uint8_t> input)
{
    auto h = BLAKE2S_IV;
    h[0] ^= 0x01010020; // fanout=1, depth=1, digest length=32, key length=0
    uint64_t count{0};

    for (size_t offset = 0; offset < input.size(); offset += 64) {
        std::array<uint8_t, 64> block{};
        const size_t length{std::min<size_t>(64, input.size() - offset)};
        std::memcpy(block.data(), input.data() + offset, length);
        count += length;

        std::array<uint32_t, 16> m{};
        for (size_t i = 0; i < m.size(); ++i) m[i] = LoadLE32(block.data() + i * 4);

        std::array<uint32_t, 16> v{};
        std::copy(h.begin(), h.end(), v.begin());
        std::copy(BLAKE2S_IV.begin(), BLAKE2S_IV.end(), v.begin() + 8);
        v[12] ^= static_cast<uint32_t>(count);
        v[13] ^= static_cast<uint32_t>(count >> 32);
        if (offset + length == input.size()) v[14] = ~v[14];

        for (int round = 0; round < 10; ++round) {
            const auto* s = BLAKE2S_SIGMA[round];
            Blake2sG(v, 0, 4, 8,12, m[s[0]], m[s[1]]);
            Blake2sG(v, 1, 5, 9,13, m[s[2]], m[s[3]]);
            Blake2sG(v, 2, 6,10,14, m[s[4]], m[s[5]]);
            Blake2sG(v, 3, 7,11,15, m[s[6]], m[s[7]]);
            Blake2sG(v, 0, 5,10,15, m[s[8]], m[s[9]]);
            Blake2sG(v, 1, 6,11,12, m[s[10]], m[s[11]]);
            Blake2sG(v, 2, 7, 8,13, m[s[12]], m[s[13]]);
            Blake2sG(v, 3, 4, 9,14, m[s[14]], m[s[15]]);
        }
        for (size_t i = 0; i < h.size(); ++i) h[i] ^= v[i] ^ v[i + 8];
    }

    uint256 result;
    for (size_t i = 0; i < h.size(); ++i) {
        result.data()[i * 4] = h[i] & 0xff;
        result.data()[i * 4 + 1] = (h[i] >> 8) & 0xff;
        result.data()[i * 4 + 2] = (h[i] >> 16) & 0xff;
        result.data()[i * 4 + 3] = (h[i] >> 24) & 0xff;
    }
    return result;
}
} // namespace

uint256 CBlockHeader::GetHash() const
{
    return (HashWriter{} << *this).GetHash();
}

uint256 CBlockHeader::GetPoWHash() const
{
    DataStream stream{SER_NETWORK, PROTOCOL_VERSION};
    stream << *this;
    return Blake2s256(std::span<const uint8_t>{reinterpret_cast<const uint8_t*>(stream.data().data()), stream.size()});
}

std::string CBlock::ToString() const
{
    std::stringstream s;
    s << strprintf("CBlock(hash=%s, ver=0x%08x, hashPrevBlock=%s, hashMerkleRoot=%s, nTime=%u, nBits=%08x, nNonce=%u, vtx=%u)\n",
        GetHash().ToString(),
        nVersion,
        hashPrevBlock.ToString(),
        hashMerkleRoot.ToString(),
        nTime, nBits, nNonce,
        vtx.size());
    for (const auto& tx : vtx) {
        s << "  " << tx->ToString() << "\n";
    }
    return s.str();
}
