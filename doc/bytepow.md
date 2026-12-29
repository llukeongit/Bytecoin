# BytePoW consensus design

**Status:** Research specification. This document does not activate BytePoW or change block-validation rules.

BytePoW is the proposed proof-of-work algorithm for Bytecoin. Its design priority is CPU mining, with practical GPU implementations, while keeping scratchpad memory bounded.

## Agreed chain parameters

| Parameter | Value |
|---|---:|
| Target block interval | 600 seconds (10 minutes) |
| Scratchpad policy | Variable, deterministic, and bounded |
| Maximum scratchpad | 32 MiB per mining worker |
| Proof output | 256 bits |
| Reward schedule | Bitcoin-style halving |
| Initial subsidy | 50 coins, represented in the chain's base unit |
| Halving interval | 210,000 blocks |
| Difficulty retarget interval | 2,016 blocks |
| Target timespan | 1,209,600 seconds (14 days) |

The subsidy follows integer base-unit arithmetic: at each halving boundary it is divided by two, rounding down. It eventually reaches zero. Fees remain payable independently of the block subsidy.

The 2,016-block retarget uses the observed timespan between the first and last blocks in the period, bounded to one-quarter through four times the target timespan before calculating the next target. The target must never exceed the network's proof-of-work limit. Test networks may have explicitly configured exceptions, but those exceptions must be network-specific consensus parameters.

## Algorithm goals

1. CPU-first performance, including portable scalar code and optimised implementations for common CPU instruction sets.
2. GPU compatibility through independent miner backends; GPU support must not require changing consensus.
3. Deterministic output across CPU, GPU, operating systems, and compiler implementations.
4. A scratchpad no larger than 32 MiB per worker.
5. Bounded and predictable full-node verification cost.
6. No dependence on external services, wall-clock state beyond the block header, or nondeterministic hardware behaviour.

## Proposed construction (not yet normative)

The research direction is:

1. Derive a domain-separated seed from the complete serialized block header and a BytePoW version identifier.
2. Initialize a deterministic scratchpad whose size is selected by a consensus-defined function and never exceeds 32 MiB.
3. Execute a deterministic compute-and-memory mixing procedure using integer arithmetic, bitwise operations, and data-dependent scratchpad accesses.
4. Produce a 256-bit final proof digest.
5. Interpret the digest as an unsigned integer and accept the proof only when it is less than or equal to the target encoded by the block's compact difficulty field.

BLAKE3 is a candidate for seed derivation and final digest construction. Its use is not final until the complete algorithm has been specified and reviewed. BLAKE3 alone is not the memory-hard or ASIC-resistance mechanism.

## Required separation in the node

The implementation must distinguish:

- **Block identifier:** the stable hash used for block references, merkle ancestry, and peer-to-peer inventory.
- **Proof-of-work hash:** the BytePoW digest used only for proof validation and work calculation.

The node's proof checker must independently recompute the proof from the serialized header. Mining clients may optimise candidate generation, but they must not be trusted to validate their own proofs.

## Parameters still required before consensus implementation

This document intentionally does not invent the missing cryptographic details. The following must be fully specified before BytePoW can be enabled:

- Exact scratchpad-size function, including all permitted sizes and activation/version rules.
- Exact seed encoding, domain separator, endianness, and BLAKE3 mode/parameters.
- Exact scratchpad initialization and memory layout.
- Exact number and ordering of compute rounds and memory operations.
- Exact integer widths, overflow semantics, rotations, and operation-selection rules.
- Exact final digest encoding and target comparison.
- Canonical test vectors, including intermediate states and invalid-proof cases.
- Reference implementation and independent cryptographic/security review.

A phrase such as "randomised compute sequence" is not sufficient for consensus: every operation and its ordering must be completely deterministic and normative.

## Security and performance acceptance criteria

BytePoW must not be described as ASIC-proof. ASIC resistance is a relative economic property and requires ongoing hardware analysis.

Before mainnet activation, publish reproducible benchmarks for representative x86-64 and ARM64 CPUs, AMD and NVIDIA GPUs, and memory-constrained systems. Measure hashes per second, energy per hash, memory bandwidth, scratchpad footprint, and full-node verification cost. CPU priority must be demonstrated by these measurements rather than assumed from the algorithm's name or design.

The reference implementation and optimised implementations must pass identical test vectors. Consensus changes require tests for block acceptance, rejection, difficulty transitions, chainwork, genesis construction, and cross-platform determinism.

## Pool concentration

A full node cannot reliably identify the operator of a mining pool from block data. Pool-share throttling therefore belongs in pool job-dispatch software, not in BytePoW consensus. Any pool-side policy is external to this specification and cannot be enforced by ordinary nodes.

## Activation

BytePoW is not active merely because this document exists. Activation requires a separately reviewed implementation, network-specific genesis and chain parameters, testnet validation, and an explicit consensus activation plan. Until then, existing proof-of-work validation remains unchanged.
