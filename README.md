# Mini-LSM: High-Performance Log-Structured Merge-Tree Engine

![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)
![Throughput](https://img.shields.io/badge/Write%20Throughput-260k%2B%20Ops%2Fsec-brightgreen.svg)
![Read Latency](https://img.shields.io/badge/Read%20p50-0.89%20μs-cyan.svg)
![Durability](https://img.shields.io/badge/Durability-WAL%20%2B%20CRC32-orange.svg)
![License](https://img.shields.io/badge/License-MIT-purple.svg)

An embedded, crash-resilient, log-structured merge-tree (LSM-Tree) key-value storage engine engineered from first principles in **Modern C++20**. 

Designed to eliminate random disk I/O bottlenecks by converting all updates into high-speed sequential disk streams, modeled after the core architectures of **Google LevelDB** and **Meta RocksDB**.

---

## 🏛️ Architecture Overview

Mini-LSM bridges the physical gap between high-speed volatile RAM and persistent SSD storage using a 4-tier pipeline:

### Write Path

```mermaid
flowchart TD
    A([User Application: Put / Delete]) --> B

    subgraph DUR[" Durability "]
        B["<b>1. Write-Ahead Log</b><br/>Append-only binary log<br/>CRC32 (IEEE 802.3) guard<br/>fsync()"]
    end

    B --> C

    subgraph MEM[" RAM "]
        C["<b>2. MemTable</b><br/>Probabilistic SkipList<br/>O(log N) insert / search"]
    end

    C -->|MemTable full| D

    subgraph DISK[" Disk "]
        D["<b>3. SSTable, Level 0</b><br/>Direct flush of MemTable<br/>Immutable, sorted"]
        E["<b>4. Leveled Compactor</b><br/>Multi-stream K-way merge<br/>Purge old keys and tombstones"]
        F["<b>SSTables, Level 1+</b><br/>Non-overlapping key ranges"]
    end

    D -->|Compaction triggered| E
    E --> F
```

### Read Path

```mermaid
flowchart TD
    A([User Application: Get]) --> B{"<b>1. Active MemTable</b><br/>SkipList lookup"}
    B -->|Found| R([Return value])
    B -->|Not found| C{"<b>2. Bloom Filter</b><br/>10 bits/key, K=7<br/>under 1.5% false positives"}
    C -->|Definitely absent| N([Return NotFound, no disk I/O])
    C -->|May contain| D["<b>3. SSTable lookup</b><br/>Read 24-byte footer<br/>Binary search index block<br/>Read one 4KB data block"]
    D -->|Found| R
    D -->|Not found| N
```

---

## 📊 Industrial Benchmark Results

Stress-tested on an x86-64 Linux environment (NVMe SSD storage, GCC `-O3` optimization) across **100,000 keys** with realistic payloads (**100 Bytes to 1024 Bytes**):

| Benchmark Workload | Operations | Throughput | p50 Latency | p90 Latency | p99 Latency | p99.9 Latency | Description |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :--- |
| **Batched Sequential Writes** | 100,000 | **260,076 Ops/sec** | **1.45 μs** | 2.87 μs | **6.19 μs** | 9.76 μs | High-throughput streaming via WAL and SkipList |
| **Sync-Per-Write (`fsync`)** | 2,000 | **193,116 Ops/sec** | **3.00 μs** | 4.61 μs | **7.42 μs** | 19.68 μs | Physical SSD hardware flush durability bound |
| **Random Reads (SSTable/RAM)** | 20,000 | **120,307 Ops/sec** | **0.89 μs** | 1.50 μs | **2.40 μs** | 5.27 μs | Sub-microsecond reads mediated by Bloom filters & Index blocks |

---

## 🛠️ Core Engineering Highlights

### 1. Probabilistic SkipList (William Pugh, 1990)
* Implemented as the primary in-memory **MemTable** with $p = 0.5$ geometric coin-flip distribution and `MAX_LEVEL = 16`.
* Eliminates the multi-threaded lock contention and rebalancing rotation overhead of Red-Black Trees (`std::map`).
* Uses a shared sentinel **`NIL` node** ($+\infty$) to eliminate edge-case null-pointer checks in tight search loops.
* Maintains an `update[]` predecessor vector for $\mathcal{O}(\log N)$ localized pointer splicing during insertion and deletion.

### 2. Crash Durability & Binary Wire Framing (WAL)
* Guarantees total crash recovery via sequential append-only logging before updating memory.
* **13-Byte Fixed Binary Header:**
  ```
  [ CRC32 (4B) | RecordType (1B) | KeyLen (4B) | ValLen (4B) | KeyBytes | ValBytes ]
  ```
* Detects torn writes and partial buffer drops caused by unexpected power loss using compile-time **IEEE 802.3 CRC32** calculation with the reflected polynomial `0xEDB88320`.

### 3.  Bloom Filter
* Shields disk subsystems from unnecessary I/O on non-existent keys (eliminating read amplification).
* Utilizes the **Kirsch-Mitzenmacher optimization** to simulate $K=7$ hash functions using dual-seed **MurmurHash3** calculations:
  $$g_i(x) = (h_1(x) + i \cdot h_2(x)) \pmod M$$
* Packed into raw `uint8_t` bit arrays achieving a guaranteed $0\%$ false negative rate and an empirical $\le 1.1\%$ false positive rate.

### 4. Immutable SSTable Format & Block Indexing
* Flushed MemTables are written as immutable **Sorted String Tables (SSTables)**.
* Divided into **4KB Data Blocks**, an embedded **Bloom Filter Block**, and an **Index Block** (Table of Contents).
* Reads evaluate the fixed **24-byte Footer** from the end of the file (`IndexOffset (8B) | BloomOffset (8B) | MagicNumber (8B)`), binary-searching disk blocks without loading full files into RAM.

### 5. Leveled Compaction & Garbage Collection
* Merges overlapping Level 0 SSTables into consolidated, non-overlapping Level 1 SSTables.
* Employs multi-way sorted stream iteration to deduplicate historical writes and purge `[DELETED]` tombstones from disk.

---

## 🚀 Building & Running

### Prerequisites
* Modern C++ Compiler supporting **C++20** (GCC $\ge 11$, Clang $\ge 13$)
* Linux environment (Ubuntu 22.04+ recommended)

### 1. Run Component Verification Tests
```bash
# SkipList Unit Tests
g++ -std=c++20 -Iinclude tests/skiplist_test.cpp -o skiplist_test && ./skiplist_test

# CRC32 Mathematical Verification
g++ -std=c++20 -Iinclude tests/crc32_test.cpp -o crc32_test && ./crc32_test

# Write-Ahead Log Crash Recovery Test
g++ -std=c++20 -Iinclude tests/wal_test.cpp -o wal_test && ./wal_test

# Bloom Filter Empirical Rate Test
g++ -std=c++20 -Iinclude tests/bloom_filter_test.cpp -o bloom_filter_test && ./bloom_filter_test

# SSTable Persistence & Indexing Test
g++ -std=c++20 -Iinclude tests/sstable_test.cpp -o sstable_test && ./sstable_test

# Leveled Compaction Test
g++ -std=c++20 -Iinclude tests/compaction_test.cpp -o compaction_test && ./compaction_test
```

### 2. Run Benchmarks

#### Fast Smoke Benchmark (Sanity Check):
```bash
g++ -std=c++20 -O3 -Iinclude src/kvstore.cpp tests/benchmark.cpp -o benchmark && ./benchmark
```

#### Full Industrial Stress Benchmark (Latency Percentiles):
```bash
g++ -std=c++20 -O3 -Iinclude src/kvstore.cpp tests/benchmark_industrial.cpp -o benchmark_industrial && ./benchmark_industrial 100000
```

---

## 📚 References & Literature

1. **William Pugh (1990):** *Skip Lists: A Probabilistic Alternative to Balanced Trees.* Communications of the ACM.
2. **Burton H. Bloom (1970):** *Space/Time Trade-offs in Hash Coding with Allowable Errors.* Communications of the ACM.
3. **C. Mohan et al. (1992):** *ARIES: A Transaction Recovery Method Supporting Fine-Granularity Locking and Partial Rollbacks Using Write-Ahead Logging.* ACM Transactions on Database Systems.
4. **Kirsch & Mitzenmacher (2006):** *Less Hashing, Same Performance: Building a Better Bloom Filter.* European Symposium on Algorithms.
5. **O'Neil et al. (1996):** *The Log-Structured Merge-Tree (LSM-Tree).* Acta Informatica.

---

## 📄 License

Released under the MIT License.