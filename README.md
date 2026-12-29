# String Trie Benchmarks: JudySL, HOT, QP, L2-Ref, and L2-Adaptive

This repository contains the benchmark harness, plotting scripts, raw measurements, and charts for my comparison of in-memory string-to-pointer trie implementations. 

*Full write-up on WordPress: [String Associative Tables, V](https://dsxxi.home.blog/2026/12/29/string-associative-tables-v/)*

---

## Introduction

Tries are one of the best ways to organize string collections in memory. When you need an ordered, general-purpose structure capable of range scans and prefix queries—rather than just point lookups—few alternatives beat a well-engineered trie.

Because real-world string libraries are sparse, I'm narrowing the focus today to **string-to-pointer associative arrays** and measuring three core metrics: **insert latency**, **lookup latency**, and **resident memory footprint**. Memory is especially critical here: at scale, string collections hit RAM bottlenecks long before they become CPU-bound, and tries are uniquely suited to exploit redundancy by collapsing shared prefixes.

### Two Different Breeds of Tries

In this benchmark, I compare implementations across two fundamentally different architectures:

* **Prefix-stripping (key-recording) tries:** Structures like **JudySL** that slice and store key prefixes directly inside internal nodes, reconstructing strings from the tree itself.
* **Blind (non-key-recording) tries:** Structures like **HOT** and **QP** that store only discriminating bits or partial paths—not the full keys—and rely on pointers back to external records to resolve collisions and verify matches.

Blind tries are built to index existing records that already live elsewhere in memory for the lifetime of the index. However, since my goal is a self-contained associative container, **I allocate and store the keys alongside blind tries and include that overhead in both their insert time and memory usage**.

This is standard practice across string-index benchmarks, though it's worth noting the caveat upfront: it tests blind tries as standalone maps rather than as secondary indexes over pre-allocated data—not quite the zero-copy setup their authors originally designed them for.

---

## The Contenders

For this benchmark, I tested five implementations spanning classic word-mapped tries, SIMD-accelerated compound nodes, and compact popcount trees: **JudySL**, **HOT**, **QP**, **L2-Ref**, and **L2-Adaptive**.

### JudySL (Key-Recording)
Created by Doug Baskins at HP, JudySL has been around for decades and serves as the de facto reference point for adaptive, cache-conscious trie layouts. Interestingly, it is somewhat of an accidental string index: Baskins built it by layering string handling on top of **JudyL**, his word-to-word associative array, breaking strings into machine-word chunks and chaining JudyL nodes. Because it wasn't architected from the ground up around variable-length strings, that word-aligned layering imposes structural trade-offs—even though its internal compression (linear, bitmap, and uncompressed nodes) remains remarkably space-efficient.

### HOT — Height Optimized Trie (Blind)
Devised by Robert Binna et al., HOT is a modern trie built explicitly to solve one of the hardest problems in radix trees: **low fanout** (long chains of single-child nodes that waste memory and cause pointer-chasing cache misses). HOT dynamically merges vertical paths into compound nodes up to a fixed fanout limit (typically 32 entries), extracting only the discriminating bits needed to route lookups. This layout keeps tree height shallow and allows nodes to be searched in parallel using **SIMD instructions** (AVX2/SSE).

### QP-Trie — Quad-Bit Popcount Patricia Trie (Blind)
A QP-trie is a compact radix trie that branches on 4-bit nibbles (radix-16) rather than full bytes, packing sparse child pointers tightly using a 16-bit bitmap and hardware `popcount` instructions to compute array offsets in constant time.

For this test, I used **Tony Finch's `fn` variant**—the specific implementation he recommends as his fastest and most balanced design. Given how remarkably small and simple the codebase is, I went in without high expectations; I included it primarily because it shows up frequently in recent string-index benchmarks and wanted to see how its minimalist design holds up under real workloads.

*(Note: Both **HOT** and **QP** are blind tries—neither stores the full key inside the tree itself, so external key storage is accounted for in their insert and memory numbers.)*

### L2-Ref (Key-Recording)
`L2-Ref` is a clean, textbook radix trie implementation that serves as our straightforward baseline. It stores key strings internally, performs prefix stripping and path compression, packs short suffixes directly in place of child pointers, and organizes internal nodes as sorted arrays to keep memory overhead predictable and compact.

### L2-Adaptive (Key-Recording)
`L2-Adaptive` is closest in spirit to JudySL: it stores keys internally, strips shared prefixes, and dynamically switches between multiple internal node representations depending on node density to balance traversal speed against memory footprint. Unlike JudySL, however, it was designed from the ground up specifically as a string index rather than layered over a word-to-word integer map.

---

## On Limitations

Most widely available trie implementations come with a list of constraints that—pun intended—limit where you can actually deploy them. Some libraries restrict keys to 7-bit ASCII (`[0..127]`); none of those are included here. A far more common and frustrating restriction is **maximum key length**—**HOT**, for example, caps keys at **255 bytes**.

More fundamentally, nearly every trie library assumes keys are C-style, human-readable strings: null-terminated and free of embedded zero (`\0`) bytes. Reserving a byte value as an end-of-key **sentinel** (the classic `$` terminator in trie literature) dramatically simplifies node layout and leaf detection. Without a dedicated sentinel byte, supporting arbitrary binary keys with embedded nulls either makes the node representation substantially more complex or introduces extra length checks that hurt traversal speed.

In this benchmark, **only `L2-Adaptive` supports arbitrary binary keys** (explicit length, allowing embedded null bytes); the remaining four implementations operate strictly on null-terminated strings.
