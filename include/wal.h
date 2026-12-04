#pragma once

#include "crc32.h"
#include "skiplist.h"
#include <string>
#include <vector>
#include <fstream>
#include <cstdint>
#include <iostream>
#include <stdexcept>

enum class RecordType : uint8_t {
    PUT = 1,
    DELETE = 2
};

// ============================================================================
// WAL WRITER: Appends binary records to disk and guarantees durability
// ============================================================================
class WALWriter {
private:
    std::ofstream file_;

public:
    explicit WALWriter(const std::string& path) {
        // Open in append-only binary mode
        file_.open(path, std::ios::binary | std::ios::app);
        if (!file_.is_open()) {
            throw std::runtime_error("Failed to open WAL file for writing: " + path);
        }
    }

    ~WALWriter() {
        if (file_.is_open()) {
            Sync();
            file_.close();
        }
    }

    void Append(RecordType type, const std::string& key, const std::string& value) {
        uint8_t record_type = static_cast<uint8_t>(type);
        uint32_t key_len = static_cast<uint32_t>(key.size());
        uint32_t val_len = static_cast<uint32_t>(value.size());

        // 1. Build Payload Buffer in RAM
        std::vector<uint8_t> payload;
        payload.reserve(1 + 4 + 4 + key_len + val_len);

        // Append Type (1 Byte)
        payload.push_back(record_type);

        // Append Key Length (4 Bytes, Little-Endian)
        const uint8_t* klen_ptr = reinterpret_cast<const uint8_t*>(&key_len);
        payload.insert(payload.end(), klen_ptr, klen_ptr + 4);

        // Append Value Length (4 Bytes, Little-Endian)
        const uint8_t* vlen_ptr = reinterpret_cast<const uint8_t*>(&val_len);
        payload.insert(payload.end(), vlen_ptr, vlen_ptr + 4);

        // Append Key bytes
        payload.insert(payload.end(), key.begin(), key.end());

        // Append Value bytes
        payload.insert(payload.end(), value.begin(), value.end());

        // 2. Compute CRC32 Checksum over the entire payload
        uint32_t checksum = crc::Checksum(payload.data(), payload.size());

        // 3. Write CRC32 (4 Bytes) to disk
        file_.write(reinterpret_cast<const char*>(&checksum), sizeof(checksum));

        // 4. Write Payload to disk right behind it
        file_.write(reinterpret_cast<const char*>(payload.data()), payload.size());
    }

    // Force OS Page Cache to flush to physical disk (Durability!)
    void Sync() {
        if (file_.is_open()) {
            file_.flush();
        }
    }
};

// ============================================================================
// WAL READER: Replays records from disk into SkipList and detects torn writes
// ============================================================================
class WALReader {
private:
    std::string path_;

public:
    explicit WALReader(std::string path) : path_(std::move(path)) {}

    // Replays all valid entries from disk into the provided SkipList
    bool Replay(SkipList& memtable) {
        std::ifstream file(path_, std::ios::binary);
        if (!file.is_open()) {
            return true;
        }

        while (file.peek() != EOF) {
            // 1. Read 4-byte CRC32
            uint32_t stored_crc = 0;
            file.read(reinterpret_cast<char*>(&stored_crc), sizeof(stored_crc));
            if (file.gcount() < static_cast<std::streamsize>(sizeof(stored_crc))) {
                break;
            }

            // 2. Read 1-byte RecordType
            uint8_t record_type = 0;
            file.read(reinterpret_cast<char*>(&record_type), sizeof(record_type));

            // 3. Read 4-byte Key Length
            uint32_t key_len = 0;
            file.read(reinterpret_cast<char*>(&key_len), sizeof(key_len));

            // 4. Read 4-byte Value Length
            uint32_t val_len = 0;
            file.read(reinterpret_cast<char*>(&val_len), sizeof(val_len));

            if (file.gcount() < static_cast<std::streamsize>(sizeof(val_len))) {
                std::cout << "[WAL] Torn write detected in fixed header! Halting replay.\n";
                break;
            }

            // 5. Read Key and Value bytes
            std::string key(key_len, '\0');
            file.read(&key[0], key_len);

            std::string val(val_len, '\0');
            file.read(&val[0], val_len);

            if (file.gcount() < static_cast<std::streamsize>(val_len)) {
                std::cout << "[WAL] Torn write detected in payload! Halting replay.\n";
                break;
            }

            // 6. Reconstruct Payload in RAM to verify CRC32
            std::vector<uint8_t> payload;
            payload.reserve(1 + 4 + 4 + key_len + val_len);

            payload.push_back(record_type);
            const uint8_t* klen_ptr = reinterpret_cast<const uint8_t*>(&key_len);
            payload.insert(payload.end(), klen_ptr, klen_ptr + 4);
            const uint8_t* vlen_ptr = reinterpret_cast<const uint8_t*>(&val_len);
            payload.insert(payload.end(), vlen_ptr, vlen_ptr + 4);
            payload.insert(payload.end(), key.begin(), key.end());
            payload.insert(payload.end(), val.begin(), val.end());

            uint32_t computed_crc = crc::Checksum(payload.data(), payload.size());

            // 7. Sanity Check
            if (stored_crc != computed_crc) {
                std::cout << "[WAL] CRC Mismatch! Data corruption or torn write detected. Halting.\n";
                break;
            }

            // 8. Replay into SkipList
            if (record_type == static_cast<uint8_t>(RecordType::PUT)) {
                memtable.Insert(key, val);
            } else if (record_type == static_cast<uint8_t>(RecordType::DELETE)) {
                memtable.Delete(key);
            }
        }

        return true;
    }
};
