#include "sstable.h"
#include <cassert>
#include <iostream>
#include <filesystem>


int main(){
    std::string sst_path = "test_table.sst";

    // clena the old file if exists 
    if (std::filesystem::exists(sst_path)){
        std::filesystem::remove(sst_path);
    }


    std::cout << "======Building SST with 1000 keys(sorted)=====\n";
    {
        SSTableBuilder builder(sst_path,512); // small 512 block to test indexxig 

        // insert in sorted order 

        for (int i=0;i<1000;i++){
            //key_0000,key_0001 which is naturally sorted 

            char key_buf[32];
            snprintf(key_buf,sizeof(key_buf),"key_%04d",i); // create the key with atleast 4 digits and add 0 at beginning if needed 
            std::string key = key_buf;
            std::string val = "val_" + std::to_string(i);


            builder.Add(key,val);

        }


        builder.Finish();
    }


    std::cout << "------Reading SStable via index blocks and footer----\n";

    SSTableReader reader(sst_path);


    for (int i = 0; i < 1000; ++i) {
        char key_buf[32];
        snprintf(key_buf, sizeof(key_buf), "key_%04d", i);
        std::string key = key_buf;
        std::string expected_val = "val_" + std::to_string(i);

        auto res = reader.Get(key);
        assert(res.has_value());
        assert(res.value() == expected_val);
    }

    std::cout << "All 1000 keys successfully read  from disk!\n";

    // verify non - existing keys 

    assert(!reader.Get("key_9001").has_value());
    assert(!reader.Get("keys_9009").has_value());

    std::cout << "Non-existence keys correctly return nullopt!\n";

    // clean 

    std::filesystem::remove(sst_path);
    std::cout << "SSTable verified with both existing and non-existent keys.\n";


    return 0;

}