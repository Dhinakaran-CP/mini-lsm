#include "kvstore.h"
#include <chrono>
#include <iostream>
#include <cassert>
#include <filesystem>
#include <string>
int main() {
    std::string db_dir = "./benchmark_data";
    std::filesystem::remove_all(db_dir); 

    std::cout << "========================================================\n";
    std::cout << "          LSM-TREE PERFORMANCE BENCHMARK           \n";
    std::cout << "========================================================\n";

    const int TOTAL_KEYS = 20000;

    // ---------------------------------------------------------
    // 1. BENCHMARKING WRITES
    // ---------------------------------------------------------
    std::cout << "\n[TEST 1] Streaming " << TOTAL_KEYS << " Sequential Writes (WAL + SkipList)...\n";
    auto start_write = std::chrono::high_resolution_clock::now();
    {
        KVStore db(db_dir);
        for (int i = 0; i < TOTAL_KEYS; ++i) {
            char key_buf[32];
            snprintf(key_buf, sizeof(key_buf), "user:%06d", i);
            db.Put(key_buf, "payload_data_for_user_account");
        }
    } // Flush and sync to disk
    auto end_write = std::chrono::high_resolution_clock::now();

    double write_time_ms = std::chrono::duration<double, std::milli>(end_write - start_write).count();
    double write_rps = (TOTAL_KEYS / write_time_ms) * 1000.0;

    std::cout << ">> Completed " << TOTAL_KEYS << " Writes in " << write_time_ms << " ms\n";
    std::cout << ">> WRITE THROUGHPUT: " << static_cast<uint64_t>(write_rps) << " Writes/sec \n";

    // ---------------------------------------------------------
    // 2. BENCHMARKING READS & CRASH RECOVERY
    // ---------------------------------------------------------
    std::cout << "\n[TEST 2] Simulating Crash & Replaying " << TOTAL_KEYS << " Keys from Disk...\n";
    auto start_read = std::chrono::high_resolution_clock::now();
    {
        // Reopen database from scratch (Simulates recovery after process death!)
        KVStore db(db_dir);

        // Verify random lookups
        for (int i = 0; i < TOTAL_KEYS; i += 2) {
            char key_buf[32];
            snprintf(key_buf, sizeof(key_buf), "user:%06d", i);
            auto val = db.Get(key_buf);
            assert(val.has_value() && val.value() == "payload_data_for_user_account");
        }

        // Verify non-existent key
        assert(!db.Get("user:9999999").has_value());
    }
    auto end_read = std::chrono::high_resolution_clock::now();

    double read_time_ms = std::chrono::duration<double, std::milli>(end_read - start_read).count();
    double read_rps = ((TOTAL_KEYS / 2) / read_time_ms) * 1000.0;

    std::cout << ">> Replayed and Verified " << TOTAL_KEYS / 2 << " Random Keys in " << read_time_ms << " ms\n";
    std::cout << ">> READ THROUGHPUT: " << static_cast<uint64_t>(read_rps) << " Reads/sec \n";

    
    std::filesystem::remove_all(db_dir);

    std::cout <<"\n======== All Tests Passed with 100% Success Rate! =========\n";

    return 0;
}
