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

Most widely available trie implementations come with a list of constraints that limit where you can actually deploy them. Some libraries restrict keys to 7-bit ASCII (`[0..127]`); none of those are included here. A far more common and frustrating restriction is **maximum key length**—**HOT**, for example, caps keys at **255 bytes**.

More fundamentally, nearly every trie library assumes keys are C-style, human-readable strings: null-terminated and free of embedded zero (`\0`) bytes. Reserving a byte value as an end-of-key **sentinel** (the classic `$` terminator in trie literature) dramatically simplifies node layout and leaf detection. Without a dedicated sentinel byte, supporting arbitrary binary keys with embedded nulls either makes the node representation substantially more complex or introduces extra length checks that hurt traversal speed.

In this benchmark, **only `L2-Adaptive` supports arbitrary binary keys** (explicit length, allowing embedded null bytes); the remaining four implementations operate strictly on null-terminated strings.

---

## Benchmark Setup and Datasets

### Test Environment

* **CPU:** 11th Gen Intel Core i5-1135G7 @ 2.40 GHz (Tiger Lake — 4 cores / 8 threads, 8 MB L3 cache, AVX2 / AVX-512 support)
* **Compiler:** GCC (`-O3` optimization; single-threaded execution)
* **Memory Measurement:** Resident Set Size (RSS) sampled via `ps(1)` after loading the full dataset (subtracting baseline process overhead). For blind tries (**HOT** and **QP**), the heap footprint of the externally allocated key strings is included alongside the trie's own allocations.

### Methodology

Each benchmark run measures three metrics across the same sequence of unique keys. For both speed tests (`insert` and `lookup`), each benchmark was executed 3 times and the best result was recorded.

1. **Insert (`µs/op`):** Wall-clock time to insert all keys from an empty state (including external key allocation for blind tries), divided by key count.
2. **Lookup (`µs/op`):** Wall-clock time to perform positive point lookups across all inserted keys, divided by key count. Special care was taken to shuffle the key order between insertion and lookup. Without shuffling, blind tries (which do not store keys internally) would access external key records sequentially in memory, artificially boosting cache locality and skewing the results. While the same shuffled order was used across all implementations, it has virtually no effect on key-storing tries.
3. **Memory (`bytes/key`):** Net resident memory footprint divided by key count.

### Datasets

To see how each design handles varying key lengths, prefix densities, and character distributions, I evaluated all five tries across three string collections:

* **`pkd` (Synthetic English-like text):** A corpus of English-like strings generated via *Dissociated Press* (Markov-chain text synthesis) trained on selected works by Philip K. Dick. This produces natural word-boundary patterns and moderate shared prefixes without being tied to a fixed dictionary.
* **`enw` (English Wikipedia titles):** Real-world article titles from English Wikipedia, characterized by mixed capitalization, punctuation, spaces, and heavy prefix clustering around common prefixes, dates, and naming conventions.
* **`zcom255` (Filesystem hierarchy):** Deep, slash-delimited directory and file paths with long shared prefixes and skewed branching. Because **HOT** enforces a strict 255-byte key limit, paths exceeding 255 bytes were truncated to fit so all five implementations could run on the exact same input set.

---

## Results

Lower numbers are better across all metrics.

### 1. `pkd` — Dissociated Press English-Like Text

| Trie | Insert (µs/op) | Lookup (µs/op) | Memory (bytes/key) |
| :--- | ---: | ---: | ---: |
| **Judy-SL** | 0.5263 | 0.4708 | 44.43 |
| **HOT** | 0.5949 | 0.3253 | 46.91 |
| **QP** | 0.7696 | 0.7090 | 64.93 |
| **L2-Ref** | 0.5132 | 0.6782 | 48.76 |
| **L2-Adaptive** | 0.3935 | 0.3679 | 21.82 |

![pkd Benchmark Results](plots/pkd_insert_lookup_mem.png)

### 2. `altnames` — The Names in the alternateNames File on GeoNames

| Trie | Insert (µs/op) | Lookup (µs/op) | Memory (bytes/key) |
| :--- | ---: | ---: | ---: |
| **Judy-SL** | 0.6842 | 0.6908 | 45.8786 |
| **HOT** | 0.7202 | 0.4591 | 55.2034 |
| **QP** | 0.9764 | .9780 | 71.4705 |
| **L2-Ref** | 0.7636 | 1.0356 | 57.8034 |
| **L2-Adaptive** | 0.5182 | 0.5358 | 25.9868 |

![enw Benchmark Results](plots/altnames_insert_lookup_mem.png)

### 3. `enw` — English Wikipedia Titles

| Trie | Insert (µs/op) | Lookup (µs/op) | Memory (bytes/key) |
| :--- | ---: | ---: | ---: |
| **Judy-SL** | 0.7165 | 0.7497 | 51.36 |
| **HOT** | 0.7474 | 0.4650 | 60.12 |
| **QP** | 0.9985 | 1.0170 | 73.79 |
| **L2-Ref** | 0.8442 | 1.1524 | 66.04 |
| **L2-Adaptive** | 0.5584 | 0.5963 | 32.13 |

![enw Benchmark Results](plots/enw_insert_lookup_mem.png)

### 4. `zcom255` — File Paths (Truncated to ≤ 255 Bytes)

| Trie | Insert (µs/op) | Lookup (µs/op) | Memory (bytes/key) |
| :--- | ---: | ---: | ---: |
| **Judy-SL** | 1.1650 | 1.3123 | 58.27 |
| **HOT** | 0.9309 | 0.7130 | 176.30 |
| **QP** | 1.4896 | 1.6015 | 192.58 |
| **L2-Ref** | 1.0417 | 1.4520 | 81.28 |
| **L2-Adaptive** | 0.7154 | 0.7560 | 36.94 |

![zcom255 Benchmark Results](plots/zcom255_insert_lookup_mem.png)

---

## Notes

**HOT and QP carry a constant overhead of about 37–40 and 54 bytes per key on all sets.** The large figures on paths aren't extra overhead. They are the full uncompressed key. The trie structure itself doesn't cost more on paths, but you pay the raw 137 bytes in full, and you don't get the prefix sharing the other structures profit from.

---

### On Tests Not Included

Several common operations were intentionally left out of this benchmark because comparing key-recording and blind tries on them quickly turns into an apples-to-oranges exercise:

* **Ordered Iteration (`next` / Range Scans):** Where supported, sequential traversal runs at tens of millions of keys per second across the board—but the two trie breeds do fundamentally different work. Blind tries (**HOT**, **QP**) simply yield pointers to existing external records, whereas key-recording tries (**Judy-SL**, **L2-Adaptive**, **L2-Ref**) must reconstruct each string into a caller-supplied buffer as they descend. Benchmarking traversal mostly measures buffer-copying overhead versus pointer dereferencing rather than the trie structure itself.
* **Negative Lookups (Misses):** In principle, blind tries take roughly the same time to miss as they do to hit, since they still descend to a leaf and compare against an external key to confirm a mismatch. Prefix-recording tries can reject non-existent keys slightly faster at the point of divergence—though on large, dense collections where lookups descend nearly to the fringe anyway, the practical difference is small.
* **Deletion:** **HOT** provides no retrieve-and-delete operation, meaning externally allocated values (and keys) cannot be freed during a delete without performing a lookup first. Including that extra lookup penalizes **HOT**, yet in practice a delete immediately following a search finds the entire path hot in CPU cache and executes very quickly.

---

### Conclusion

Before choosing any of these structures, be clear about the problem you are actually trying to solve. If your goal is to shrink the memory footprint of an everyday daemon like MPD (Music Player Daemon)—which holds large amounts of redundant, rarely touched file paths and tag strings—you need a prefix-stripping trie. A flashy index like HOT solves the wrong problem here: adding nearly 2 MB to the process image just for its compiled code makes a lean daemon worse before it stores a single key.

Architecturally, a blind trie that collapses regions of the routing tree into 32-way lookup tables only reaches its potential when discriminating bits sit far apart. When those gaps are wide enough, tree height shrinks by up to a factor of five (\(\log _{2}32\)) over a byte-continuation trie. Yet wide gaps between discriminating bits are the hallmark of a heavily redundant dataset—precisely where storing full, uncompressed external keys causes memory usage to balloon. What you win in lookup speed, you pay back in space.
At the end of the day, real-world performance is measured neither in nanoseconds nor in bytes, but in dollars.
