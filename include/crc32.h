#pragma once

#include <cstdint>
#include <cstddef>
#include <array>

namespace crc {

constexpr uint32_t POLYNOMIAL = 0xEDB88320u;

constexpr std::array<uint32_t, 256> GenerateCRCTable() {
    std::array<uint32_t, 256> table{};
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t entry = i;
        for (int bit = 0; bit < 8; ++bit) {
            if (entry & 1) {
                entry = (entry >> 1) ^ POLYNOMIAL;
            } else {
                entry >>= 1;
            }
        }
        table[i] = entry;
    }
    return table;
}

inline constexpr auto CRC_TABLE = GenerateCRCTable();

inline uint32_t Checksum(const uint8_t* data, size_t length) {
    uint32_t crc = 0xFFFFFFFFu;

    for (size_t i = 0; i < length; ++i) {
        uint8_t table_index = static_cast<uint8_t>((crc ^ data[i]) & 0xFFu);
        crc = (crc >> 8) ^ CRC_TABLE[table_index];
    }

    return crc ^ 0xFFFFFFFFu;
}

} // namespace crc
