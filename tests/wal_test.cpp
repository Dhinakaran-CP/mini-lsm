#include "wal.h"
#include "skiplist.h"
#include <cassert>
#include <iostream>
#include <filesystem>

int main() {
    std::string wal_path = "test_wal.log";

    // Clean up any old test file
    if (std::filesystem::exists(wal_path)) {
        std::filesystem::remove(wal_path);
    }

    std::cout << "--- 1. Writing Operations to WAL on Disk ---\n";
    {
        WALWriter writer(wal_path);
        writer.Append(RecordType::PUT, "user:101", "Alice");
        writer.Append(RecordType::PUT, "user:102", "Bob");
        writer.Append(RecordType::PUT, "user:103", "Charlie");
        // Delete user:102
        writer.Append(RecordType::DELETE, "user:102", "");
        writer.Sync();
    } // Writer closes here. Simulates that process crashed / exited!

    std::cout << "--- 2. Simulating Database Restart (Empty RAM) ---\n";
    SkipList recovered_memtable;

    // Initially, RAM is completely empty
    std::string val;
    assert(!recovered_memtable.Search("user:101", val));

    std::cout << "--- 3. Replaying WAL into Empty MemTable ---\n";
    WALReader reader(wal_path);
    assert(reader.Replay(recovered_memtable));

    std::cout << "--- 4. Verifying State After Crash Recovery ---\n";
    // user:101 must exist with "Alice"
    assert(recovered_memtable.Search("user:101", val) && val == "Alice");

    // user:103 must exist with "Charlie"
    assert(recovered_memtable.Search("user:103", val) && val == "Charlie");

    // user:102 was deleted before crash, so it must NOT exist!
    assert(!recovered_memtable.Search("user:102", val));

    std::cout << "\nRecovered List State:\n";
    recovered_memtable.Print();

    // Clean up test file
    std::filesystem::remove(wal_path);

    std::cout << "\n CRASH RECOVERY AND WAL ENGINE PASSED WITH 100% SUCCESS!\n";
    return 0;
}
