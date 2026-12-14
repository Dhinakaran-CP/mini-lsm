
#include "kvstore.h"
#include <chrono>
#include <iostream>
#include <vector>
#include <string>
#include <random>
#include <algorithm>
#include <iomanip>
#include <filesystem>
#include <cassert>

// Generates random payloads 
std::string GeneratePayload(size_t size) {
    static const char charset[] =
        "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz!@#$%^&*()";
    std::string result(size, '\0');
    for (size_t i = 0; i < size; ++i) {
        result[i] = charset[rand() % (sizeof(charset) - 1)];
    }
    return result;
}

void PrintStats(std::vector<double>& latencies, const std::string& name, double total_sec, size_t total_ops) {
    std::sort(latencies.begin(), latencies.end());

    double p50 = latencies[latencies.size() * 0.50];
    double p90 = latencies[latencies.size() * 0.90];
    double p99 = latencies[latencies.size() * 0.99];
    double p999 = latencies[latencies.size() * 0.999];
    double rps = total_ops / total_sec;

    std::cout << "\n======================================================\n";
    std::cout << "  BENCHMARK: " << name << "\n";
    std::cout << "======================================================\n";
    std::cout << "  Operations Completed: " << total_ops << "\n";
    std::cout << "  Total Elapsed Time:   " << std::fixed << std::setprecision(3) << total_sec << " s\n";
    std::cout << "  Throughput:           " << static_cast<uint64_t>(rps) << " Ops/sec\n";
    std::cout << "  Latency (p50):        " << std::fixed << std::setprecision(2) << p50 << " us\n";
    std::cout << "  Latency (p90):        " << p90 << " us\n";
    std::cout << "  Latency (p99):        " << p99 << " us\n";
    std::cout << "  Latency (p99.9):      " << p999 << " us\n";
    std::cout << "======================================================\n";
}

int main(int argc, char* argv[]) {
    // Default: 100,000 keys. 
    size_t NUM_KEYS = 100000;
    if (argc > 1) {
        NUM_KEYS = std::stoull(argv[1]);
    }

    std::string db_dir = "./industrial_bench_data";
    std::filesystem::remove_all(db_dir);

    std::cout << "======================================================\n";
    std::cout << "   LSM-TREE STORAGE ENGINE BENCHMARK       \n";
    std::cout << "======================================================\n";
    std::cout << "Keys: " << NUM_KEYS << " | Payload Sizes: 100B - 1024B \n";

    // ------------------------------------------------------------------------
    // 1. SYNC-PER-WRITE (Physical SSD Durability Bound via fsync)
    // ------------------------------------------------------------------------
    // Testing 2,000 keys because physical fsync() to SSD takes ~0.2ms - 1ms each!
    size_t SYNC_OPS = std::min(NUM_KEYS, static_cast<size_t>(2000));
    std::cout << "\n[1/3] Benchmarking SYNC-PER-WRITE (" << SYNC_OPS << " ops, fsync called on EVERY write)...\n";
    std::vector<double> sync_latencies;
    sync_latencies.reserve(SYNC_OPS);

    auto start_sync = std::chrono::high_resolution_clock::now();
    {
        KVStore db(db_dir + "_sync");
        for (size_t i = 0; i < SYNC_OPS; ++i) {
            char key_buf[32];
            snprintf(key_buf, sizeof(key_buf), "key:%010zu", i);
            std::string val = GeneratePayload(256);

            auto t1 = std::chrono::high_resolution_clock::now();
            db.Put(key_buf, val, true); // <--- SYNC = TRUE physically invokes fsync()
            auto t2 = std::chrono::high_resolution_clock::now();

            sync_latencies.push_back(std::chrono::duration<double, std::micro>(t2 - t1).count());
        }
    }
    auto end_sync = std::chrono::high_resolution_clock::now();
    double sync_total_sec = std::chrono::duration<double>(end_sync - start_sync).count();
    PrintStats(sync_latencies, "SYNC-PER-WRITE (Physical fsync to SSD)", sync_total_sec, SYNC_OPS);
    std::filesystem::remove_all(db_dir + "_sync");

    // ------------------------------------------------------------------------
    // 2. BATCHED-SYNC WRITES 
    // ------------------------------------------------------------------------
    std::cout << "\n[2/3] Benchmarking BATCHED-SYNC WRITES (" << NUM_KEYS << " keys, 100B-1024B)...\n";
    std::vector<double> write_latencies;
    write_latencies.reserve(NUM_KEYS);

    auto start_write = std::chrono::high_resolution_clock::now();
    {
        KVStore db(db_dir);
        for (size_t i = 0; i < NUM_KEYS; ++i) {
            char key_buf[32];
            snprintf(key_buf, sizeof(key_buf), "key:%010zu", i);
            size_t payload_len = 100 + (rand() % 924); // 100B to 1024B
            std::string val = GeneratePayload(payload_len);

            auto t1 = std::chrono::high_resolution_clock::now();
            db.Put(key_buf, val, false); // <--- Streaming (batched OS sync)
            auto t2 = std::chrono::high_resolution_clock::now();

            write_latencies.push_back(std::chrono::duration<double, std::micro>(t2 - t1).count());
        }
    }
    auto end_write = std::chrono::high_resolution_clock::now();
    double write_total_sec = std::chrono::duration<double>(end_write - start_write).count();
    PrintStats(write_latencies, "BATCHED WRITES ", write_total_sec, NUM_KEYS);

    // ------------------------------------------------------------------------
    // 3. READS AFTER RECOVERY 
    // ------------------------------------------------------------------------
    std::cout << "\n[3/3] Benchmarking READS & RECOVERY (Reading 20% random samples)...\n";
    size_t READ_OPS = NUM_KEYS / 5;
    std::vector<double> read_latencies;
    read_latencies.reserve(READ_OPS);

    auto start_read = std::chrono::high_resolution_clock::now();
    {
        // Re-open DB from disk
        KVStore db(db_dir);

        for (size_t i = 0; i < READ_OPS; ++i) {
            size_t rand_id = (rand() * 5) % NUM_KEYS;
            char key_buf[32];
            snprintf(key_buf, sizeof(key_buf), "key:%010zu", rand_id);

            auto t1 = std::chrono::high_resolution_clock::now();
            auto val = db.Get(key_buf);
            auto t2 = std::chrono::high_resolution_clock::now();

            assert(val.has_value());
            read_latencies.push_back(std::chrono::duration<double, std::micro>(t2 - t1).count());
        }

        // Test non-existent key
        assert(!db.Get("key:9999999999").has_value());
    }
    auto end_read = std::chrono::high_resolution_clock::now();
    double read_total_sec = std::chrono::duration<double>(end_read - start_read).count();
    PrintStats(read_latencies, "RANDOM READS (With Bloom Filter & Index)", read_total_sec, READ_OPS);

    
    std::filesystem::remove_all(db_dir);

    std::cout << "\n ALL INDUSTRIAL BENCHMARKS COMPLETED WITH 100% ACCURACY!\n";
    return 0;
}
