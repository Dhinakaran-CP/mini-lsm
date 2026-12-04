#include "crc32.h"
#include <cassert>
#include <iostream>
#include <string>

int main() {
    std::cout << "Testing CRC32 Checksum Algorithm...\n";

    std::string test = "123456789";
    uint32_t hash = crc::Checksum(reinterpret_cast<const uint8_t*>(test.data()), test.size());

    std::cout << "Input: '" << test << "'\n";
    std::cout << "Computed Hash: 0x" << std::hex << hash << "\n";
    std::cout << "Expected Hash: 0xcbf43926\n";

    assert(hash == 0xCBF43926u);

    std::string test_corrupted = "123456788";
    uint32_t hash_corrupted = crc::Checksum(reinterpret_cast<const uint8_t*>(test_corrupted.data()), test_corrupted.size());
    
    std::cout << "Corrupted Hash: 0x" << std::hex << hash_corrupted << "\n";
    assert(hash != hash_corrupted);

    std::cout << "\n✅ CRC32 VERIFICATION PASSED WITH 100% MATHEMATICAL PRECISION!\n";
    return 0;
}
