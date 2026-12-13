#include "compaction.h"
#include <cassert>
#include <iostream>
#include <filesystem>

int main(){
    std::string file1 = "test_l0_1.sst";
    std::string file2 = "test_l0_2.sst";
    std::string compacted_file = "test_l1_merged.sst";

    // clean up existing 

    std::filesystem::remove(file1);
    std::filesystem::remove(file2);
    std::filesystem::remove(compacted_file);
    

    std::cout << "-----1. Creating File (older SST) ------\n";
    {
        SSTableBuilder b1(file1,512);
        b1.Add("apple","v1");
        b1.Add("banana","v1");
        b1.Add("cherry","v1");
        b1.Finish();
    }

    std::cout << "-------2. Creating file2 (newer SST)----\n";

    {
        SSTableBuilder b2(file2,512);
        b2.Add("apple","v2");
        b2.Add("banana","[DELETED]"); // tombstone 
        b2.Add("date","v1"); 
        b2.Finish();
    }

    std::cout << "--- 3. Running Leveled Compaction (Merging File 1 + File 2) ---\n";
    Compactor::CompactFiles({file1, file2}, compacted_file);

    std::cout << "----4.Vrifying old files deleted ---\n";
    assert(!std::filesystem::exists(file1));
    assert(!std::filesystem::exists(file2));

    assert(std::filesystem::exists(compacted_file));

    std::cout << "Old overlapping files are  removed and new sst is created.\n";

    std::cout << "-------Verifying compacted output-----\n";
    SSTableReader reader(compacted_file);

    //apple was updated
    auto val_apple = reader.Get("apple");
    assert(val_apple.has_value() && val_apple.value() == "v2");

    // banana was deleted 

    auto val_banana = reader.Get("banana");
    assert(!val_banana.has_value());

    // no chnage in cherry 

    auto val_cherry = reader.Get("cherry");
    assert(val_cherry.has_value() && val_cherry.value() == "v1");
    

    // no change in date 

    auto val_date = reader.Get("date");
    assert(val_date.has_value() && val_date.value() == "v1");

    std::cout << "All keys merged , updated and tombstones removed with 100% accuracy!\n";


    // clean up 

    std::filesystem::remove(compacted_file);


    return 0;
}