# BLAKE2s-256 proof of work

**Status:** Implemented in block-header validation and the built-in block-generation RPC. This changes consensus: blocks are checked using BLAKE2s-256, while block identifiers remain the existing double-SHA256 hash.

## Proof definition

The proof input is the canonical network serialization of the complete 80-byte block header:

`nVersion || hashPrevBlock || hashMerkleRoot || nTime || nBits || nNonce`

All fields use the existing Bitcoin serialization rules and byte order. The proof digest is:

`pow_hash = BLAKE2s-256(serialized_header)`

There is no additional prefix, salt, nonce transformation, scratchpad, or second hash. The digest is interpreted as the existing 256-bit little-endian `uint256` value and checked against the compact target in `nBits` using the existing proof-of-work limit and target validation.

## Block identifier versus proof hash

- **Block identifier:** `CBlockHeader::GetHash()`, unchanged; continues to use the existing double-SHA256 `HashWriter` construction.
- **Proof-of-work hash:** `CBlockHeader::GetPoWHash()`, BLAKE2s-256 over the serialized header.

This separation preserves block IDs, previous-block references, transaction merkle roots, and peer-to-peer block inventory while changing only the digest used to prove work. Nodes independently recompute the proof from the header.

## Chain parameters

The existing chain parameters retain the selected Bitcoin-style schedule:

| Parameter | Value |
|---|---:|
| Target block interval | 600 seconds (10 minutes) |
| Initial subsidy | 50 coins |
| Halving interval | 210,000 blocks |
| Difficulty retarget interval | 2,016 blocks |
| Target timespan | 1,209,600 seconds (14 days) |
| Retarget clamp | ¼× to 4× |
| Proof digest | BLAKE2s-256 (256 bits) |
| Maximum block weight | 64,000,000 weight units |
| Maximum serialized block size | 64,000,000 bytes |
| Maximum block sigops cost | 1,280,000 |

BLAKE2s-256 is a fast cryptographic hash, not a memory-hard algorithm. It does not provide meaningful ASIC resistance; CPU and GPU miners can both implement it, and specialised hardware may have an advantage.

## Network compatibility warning

This is a consensus-breaking change. Blocks mined under the previous SHA256d proof rule will not generally satisfy the BLAKE2s-256 rule. The existing genesis block and chain history have not been regenerated in this change. A deployable independent network therefore still needs a newly mined BLAKE2s-valid genesis block, updated network identifiers/seeds as appropriate, and a clean-chain testnet before launch.

## Implementation notes

The block-header proof method computes BLAKE2s-256 directly in the project code, without an external crypto-library dependency. Full-node header validation and the built-in block-generation RPC use `GetPoWHash()`. Block indexing and externally visible block identifiers continue to use `GetHash()`. A fixed 80-byte header test vector checks the digest and confirms that the block identifier remains distinct.

Before deployment, build on all supported platforms and run the full test suite, including known BLAKE2s test vectors, proof target boundary tests, block-header validation, mining RPC tests, and cross-platform serialization checks.


## Throughput profile

The consensus block budget is raised to 64,000,000 weight units, with a
64,000,000-byte serialized block limit and a 1,280,000 sigops-cost limit.
The intended engineering target is approximately 100 simple transactions per
second averaged across a 600-second block interval. This is a capacity target,
not a guaranteed throughput figure: actual throughput depends on transaction
weight, script complexity, hardware, bandwidth, and block propagation.

The P2P incoming-message limit is raised to 64,000,000 bytes so peers can
transport blocks at the new maximum. Operators should expect substantially
higher bandwidth and memory requirements than Bitcoin's original block limits.
A large block can take longer to validate and propagate, increasing stale-block
risk and potentially favouring well-connected nodes.

Transaction IDs, witness IDs, signatures, script validation, and transaction
merkle-root construction remain independent of the block proof digest. The
BLAKE2s-256 proof is computed over the block header; transactions are not
re-hashed with the PoW algorithm.

## Node-operated mining-share RPC (initial implementation)

The node exposes two authenticated JSON-RPC methods:

- `getminingsharejob(miner, share_difficulty=1000)` creates a block template
  and returns its serialized block, job ID, network target, share target, and
  120-second expiry. A miner searches by changing the header nonce only.
- `submitminingshare(job_id, miner, block_hex)` checks that the submitted
  block belongs to the issued job, that its transactions and fixed header
  fields are unchanged, that the job is current, and that its BLAKE2s-256
  proof meets the assigned share target. Duplicate proofs are rejected.
  A proof meeting the full network target is passed to normal block
  validation and P2P propagation.

Share difficulty is an integer divisor of the network target. For example,
difficulty 1000 makes a share target approximately 1000 times easier than the
network target. Miner labels are bound to jobs but are not credentials; use
the node's normal RPC authentication and never expose an unauthenticated RPC
endpoint to the internet.

This is an initial RPC share-accounting layer, not a production pool payout
system. Accepted share counts and duplicate tracking are in memory and reset
when the node restarts; there is no durable ledger, payout scheduler, per-miner
wallet address, PPS/PPLNS accounting, independent Stratum transport, or
rate-limiting policy yet. The returned template is nonce-only, so miners cannot
roll coinbase extranonce or rebuild the merkle root to extend the search space.
The node operator must treat these limitations as material before using it
for real pooled mining. Shares are never blocks and never transaction
confirmations.

Fast mempool acceptance is also not final settlement. A wallet may display a
transaction as locally accepted or observed by peers before it is included
in a block, but this status must be labelled unconfirmed and must not be
presented as irreversible confirmation.
