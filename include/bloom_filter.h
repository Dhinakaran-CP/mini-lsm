#pragma once

#include <vector>
#include <string>
#include <cstdint>
#include <cmath>

class BloomFilter{
private: 
    std::vector<uint8_t> bits_;
    size_t num_bits_;
    size_t num_hashes_;


    static uint32_t MurmurHash3(const void* key, size_t len, uint32_t seed){
        const uint8_t* data = reinterpret_cast<const uint8_t*>(key);
        const int nblocks = len/4;
        uint32_t h1 = seed;

        const uint32_t c1 = 0xcc9e2d51; // constant - I
        const uint32_t c2 = 0x1b873593; //constant - II

        //process 4 byte blocks

        const uint32_t* blocks = reinterpret_cast<const uint32_t*>(data);

        for (int i=0;i<nblocks;i++){
            uint32_t k1 = blocks[i];
            k1 *= c1; // mix with first constant
            k1 = (k1 << 15) | (k1 >> 17);//rotation 
            k1 *= c2; 

            h1 ^= k1;
            h1 = (h1 << 13) | (h1 >> 19);
            h1 = h1 * 5 + 0xe6546b64;
        }

        // process the tail 

        const uint8_t* tail = data + (nblocks*4);
        uint32_t k1 = 0;

        switch(len & 3){ // get remainder when devided by 4
            case 3: k1 ^= tail[2] << 16; [[fallthrough]]
            case 2: k1 ^= tail[1] << 8; [[fallthrough]]
            case 1: k1 ^= tail[0];
                    k1 *= c1;
                    k1 = (k1 << 15) | (k1 >> 17);
                    k1 *= c2;
                    h1 ^= k1;
        }

        // final combination

        h1 ^= len;
        h1 ^= (h1 >> 16);
        h1 *= 0x85ebca6b;
        h1 ^= (h1 >> 13);
        h1 *= 0xc2b2ae35;
        h1 ^= (h1 >> 16);


        return h1;
    }

public:
    BloomFilter(size_t num_keys , size_t bits_per_key = 10){
        num_bits_ = std::max(num_keys*bits_per_key , static_cast<size_t>(64));
        
        // we have to choose the minimal number of hash functions 

        num_hashes_ = static_cast<size_t>(bits_per_key * 0.693);
        if (num_hashes_ < 1){
            num_hashes_ = 1;
        }
        if (num_hashes_ > 30){
            num_hashes_ = 30;
        }


        bits_.resize((num_bits_+7)/8.0); // ceil function

    }


    // 1. ADD . sets the k bits for the key 

    void Add(const std::string& key){
        uint32_t h1 = MurmurHash3(key.data(),key.size(),0xbc9f1d34);
        uint32_t h2 = MurmurHash3(key.data(),key.size(),0x31415926);
        for (size_t i=0;i<num_hashes_ ;i++){
            // using kirsch mitzenmacher formula 

            uint32_t bit_idx = (h1 + i*h2)%num_bits_;
            // set bit at bit_idx

            bits_[bit_idx/8] |= (1<<(bit_idx%8));
        }
    }


    // may contain method 

    bool MayContain(const std::string& key) const{
        uint32_t h1 = MurmurHash3(key.data(),key.size(),0xbc9f1d34);
        uint32_t h2 = MurmurHash3(key.data(),key.size(),0x31415926);
        

        for (size_t i=0;i<num_hashes_;i++){
            uint32_t bit_idx = (h1 + i*h2)%num_bits_;

            // if a single bit is 0 , the key CANNOT be present 

            if (!(bits_[bit_idx / 8] & (1 << bit_idx % 8))){
                return false;
            }
        }


        return true;
    }

    // move raw bytes for writing to SST on disk 

    const std::vector<uint8_t>& RawBytes() const {
        return bits_;
    }

    size_t NumHashes() const {
        return num_hashes_;
    }

    size_t NumBits() const {
        return num_bits_;
    }

};
