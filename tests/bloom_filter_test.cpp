#include "bloom_filter.h"
#include <cassert>
#include <iostream>
#include <vector>

int main() {
    
    BloomFilter filter(1000, 10); // 1000 keys, 10 bits per key

    std::vector<std::string> inserted_keys;
    for (int i = 0; i < 1000; ++i) {
        std::string key = "key_" + std::to_string(i);
        inserted_keys.push_back(key);
        filter.Add(key);
    }

    std::cout << "Verifying ZERO False Negatives\n";
    // Every single inserted key MUST be reported as present!
    for (const auto& key : inserted_keys) {
        assert(filter.MayContain(key));
    }
    std::cout << " All 1,000 inserted keys matched 100% (Zero false negatives)!\n";

    std::cout << "Testing False Positive Rate with 10,000 Unseen Keys\n";
    int false_positives = 0;
    int total_queries = 10000;

    for (int i = 10000; i < 10000 + total_queries; ++i) {
        std::string unseen_key = "unseen_key_" + std::to_string(i);
        if (filter.MayContain(unseen_key)) {
            false_positives++;
        }
    }

    double fp_rate = (static_cast<double>(false_positives) / total_queries) * 100.0;
    std::cout << "Total Unseen Keys Tested: " << total_queries << "\n";
    std::cout << "False Positives: " << false_positives << "\n";
    std::cout << "False Positive Rate: " << fp_rate << "%\n";

    
    assert(fp_rate < 2.0);

    std::cout << "\nBLOOM FILTER PASSED WITH (FP rate < 2%)!\n";
    return 0;
}
