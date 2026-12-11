#pragma once

#include "bloom_filter.h"
#include <iostream>
#include <fstream>
#include <optional>
#include <algorithm>
constexpr uint64_t SSTABLE_MAGIC = 0xDB4775248B80FB57ULL;

struct IndexEntry{
    std::string last_key;
    uint64_t offset;
    uint64_t size;
};

class SSTableBuilder{
private:
    std::string path_;
    std::ofstream file_;
    std::vector<std::pair<std::string,std::string>>entries_;

    size_t block_size_limit_; // taking 4KB

public:
    explicit SSTableBuilder(std::string path , size_t block_size = 4096):path_ (std::move(path)),block_size_limit_(block_size){
        file_.open(path_,std::ios::binary | std::ios::trunc);
        if (!file_.is_open()){
            throw std::runtime_error("Failed to open SSTable." + path_);
        }
    }

    // add key value pair 

    void Add(std::string key,std::string value){
        entries_.emplace_back(std::move(key),std::move(value));
    }

    // flushes all data , builds bloom gilter , index block and footer too

    void Finish(){
        if(entries_.empty()){
            file_.close();
            return;
        }

        std::vector<IndexEntry> index_block;
        BloomFilter filter(entries_.size(),10);

        // write data blocks 
        uint64_t current_offset = 0;
        std::string current_block;
        std::string last_key_in_block;

        for (const auto& [k,v]: entries_){
            filter.Add(k);

            // serialization

            uint32_t klen = k.size();
            uint32_t vlen = v.size();

            std::string record;
            record.append(reinterpret_cast<const char*>(&klen),sizeof(klen));
            record.append(reinterpret_cast<const char*>(&vlen),sizeof(vlen));

            record.append(k);
            record.append(v);

            current_block += record;
            last_key_in_block = k;

            if (current_block.size() >= block_size_limit_){
                file_.write(current_block.data(),current_block.size());
                index_block.push_back({last_key_in_block,current_offset,current_block.size()});

                current_offset += current_block.size();
                current_block.clear();
            }
        }

        // flush the tail block

        if (!current_block.empty()){
            file_.write(current_block.data(),current_block.size());
            index_block.push_back({last_key_in_block,current_offset,current_block.size()});
            current_offset +=current_block.size();
        }


        // write to bloom filter block 

        uint64_t bloom_offset = current_offset;
        const auto& filter_bytes = filter.RawBytes();
        uint32_t filter_size = filter_bytes.size();
        uint32_t num_hashes = filter.NumHashes();


        file_.write(reinterpret_cast<const char*>(&filter_size),sizeof(filter_size));
        file_.write(reinterpret_cast<const char*>(&num_hashes),sizeof(num_hashes));
        file_.write(reinterpret_cast<const char*>(filter_bytes.data()), filter_bytes.size());
        current_offset += sizeof(filter_size) + sizeof(num_hashes) + filter_bytes.size();

        ///write index block
        uint64_t index_offset = current_offset;
        uint32_t num_indices = index_block.size();

        file_.write(reinterpret_cast<const char*>(&num_indices),sizeof(num_indices));

        for(const auto& entry :index_block){
            uint32_t klen = entry.last_key.size();
            file_.write(reinterpret_cast<const char*>(&klen),sizeof(klen));
            file_.write(entry.last_key.data(),klen);
            file_.write(reinterpret_cast<const char*>(&entry.offset),sizeof(entry.offset));
            file_.write(reinterpret_cast<const char*>(&entry.size),sizeof(entry.size));
        }   

        // write the 24byte footer 

        uint64_t magic = SSTABLE_MAGIC;

        file_.write(reinterpret_cast<const char*>(&index_offset),sizeof(index_offset));
        file_.write(reinterpret_cast<const char*>(&bloom_offset),sizeof(bloom_offset));
        file_.write(reinterpret_cast<const char*>(&magic),sizeof(magic));


        file_.flush();
        file_.close();
    }
};

class SSTableReader{
private:
    std::string path_;
    uint64_t index_offset_=0;
    uint64_t bloom_offset_=0;
    std::vector<IndexEntry>index_block_;
    std::vector<uint8_t> bloom_bytes_;
    size_t bloom_hashes_=0;


    void LoadMetadata(){
        std::ifstream file(path_ , std::ios::binary | std::ios::ate);
        if(!file.is_open())return;


        // read the footer which is 24 bytes 
        uint64_t file_size = file.tellg();
        if (file_size < 64)return;

        file.seekg(file_size-24);

        uint64_t magic = 0;

        file.read(reinterpret_cast<char*>(&index_offset_),sizeof(index_offset_));
        file.read(reinterpret_cast<char*>(&bloom_offset_),sizeof(bloom_offset_));
        file.read(reinterpret_cast<char*>(&magic),sizeof(magic));

        if (magic != SSTABLE_MAGIC){
            throw std::runtime_error("Corrupted Footer!");
        }



        // Load Bllom filter 

        file.seekg(bloom_offset_);
        uint32_t filter_size = 0;
        uint32_t num_hashes = 0;

        file.read(reinterpret_cast<char*>(&filter_size),sizeof(filter_size));
        file.read(reinterpret_cast<char*>(&num_hashes),sizeof(num_hashes));

        bloom_bytes_.resize(filter_size); // just give the vector a fixed size
        bloom_hashes_ = num_hashes;

        file.read(reinterpret_cast<char*>(&bloom_bytes_),sizeof(bloom_bytes_));

        // Load the index block

        file.seekg(index_offset_);
        uint32_t num_indices = 0;
        file.read(reinterpret_cast<char*>(&num_indices),sizeof(num_indices));

        for (uint32_t i=0;i<num_indices;i++){
            uint32_t klen = 0;
            file.read(reinterpret_cast<char*>(&klen),sizeof(klen));
            std::string last_key(klen,'\0');
            file.read(&last_key[0],klen);


            uint64_t offset = 0 , size = 0;

            file.read(reinterpret_cast<char*>(&offset),sizeof(offset));
            file.read(reinterpret_cast<char*>(&size),sizeof(size));


            index_block_.push_back({last_key,offset,size});
        }
    }       

public:
    explicit SSTableReader(std::string path) : path_(std::move(path)){
        LoadMetadata();
    }

    std::optional<std::string> Get(const std::string& key){
        
        BloomFilter filter_view(1);

        auto it = std::lower_bound(index_block_.begin(),index_block_.end(),key,[](const IndexEntry& entry , const std::string target){
            return entry.last_key < target;
        });

        if (it == index_block_.end()){
            return std::nullopt;
        }

        std::ifstream file(path_,std::ios::binary);
        file.seekg(it->offset);

        std::string block_data(it->size,'\0');
        file.read(&block_data[0],it->size);

        const char* ptr = block_data.data();
        const char* end = ptr + block_data.size();

        while(ptr < end){
            uint32_t klen = *reinterpret_cast<const uint32_t*>(ptr);
            ptr += sizeof(uint32_t);

            uint32_t vlen = *reinterpret_cast<const uint32_t*>(ptr);
            ptr += sizeof(uint32_t);

            std::string curr_key(ptr,klen);
            ptr += klen;
            std::string curr_val(ptr,vlen);
            ptr += vlen;


            if (curr_key == key){
                return curr_val;
            }
            if (curr_key > key)break;
        }

        return std::nullopt;   // not found 
    }
};