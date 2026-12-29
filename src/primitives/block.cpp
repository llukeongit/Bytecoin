// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-present The Bitcoin Core developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <primitives/block.h>

#include <hash.h>
#include <protocol.h>
#include <streams.h>

#include <openssl/evp.h>
#include <tinyformat.h>

#include <memory>
#include <sstream>
#include <stdexcept>

uint256 CBlockHeader::GetHash() const
{
    return (HashWriter{} << *this).GetHash();
}

uint256 CBlockHeader::GetPoWHash() const
{
    DataStream stream{SER_NETWORK, PROTOCOL_VERSION};
    stream << *this;

    uint256 result;
    unsigned int digest_size{0};
    const int ok{EVP_Digest(stream.data().data(), stream.size(), result.data(), &digest_size, EVP_blake2s256(), nullptr)};
    if (ok != 1 || digest_size != result.size()) {
        throw std::runtime_error("BLAKE2s-256 digest computation failed");
    }
    return result;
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
