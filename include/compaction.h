#pragma once

#include "sstable.h"
#include <iostream>
#include <map>
#include <vector>
#include <filesystem>

class SSTableIterator{
private:
    std::string path_;
    std::ifstream file_;

    uint64_t current_pos_ = 0;
    uint64_t data_end_offset_ = 0;

    std::pair<std::string,std::string> current_entry_;
    bool is_valid_ = false;

public:
    explicit SSTableIterator(std::string path) : path_(std::move(path)){
        file_.open(path_,std::ios::binary);
        if (!file_.is_open())return;

        // read the footer to know where data block end
        file_.seekg(0,std::ios::end);
        uint64_t file_size = file_.tellg();
        if (file_size < 24) {
            // error 
            return;
        }


        file_.seekg(file_size-24);
        uint64_t index_offset = 0;
        uint64_t bloom_offset = 0;

        // since footer format is inde , bloom , magic = 24 bytes 

        file_.read(reinterpret_cast<char*>(&index_offset),sizeof(index_offset));
        file_.read(reinterpret_cast<char*>(&bloom_offset),sizeof(bloom_offset));

        // data block end right where the bloom filter block starts 
        data_end_offset_ = bloom_offset;
        // position file at very start of DB 0

        file_.seekg(std::ios::beg);
        current_pos_ = 0;

        Next(); // load the next entry 
    }

    bool valid() const {
        return is_valid_;
    }

    const std::pair<std::string,std::string>&Entry() const {
        return current_entry_;
    }

    void Next(){
        if (!file_.is_open() || current_pos_ >= data_end_offset_){
            is_valid_   = false;
            return;
        }

        uint32_t klen = 0, vlen = 0;
        file_.read(reinterpret_cast<char*>(&klen),sizeof(klen));
        file_.read(reinterpret_cast<char*>(&vlen),sizeof(vlen));

        if (file_.gcount() < static_cast<std::streamsize>(sizeof(vlen))){
            is_valid_ = false;
            return;
        }

        std::string key(klen,'\0');
        file_.read(&key[0],klen);

        std::string value(vlen,'\0');
        file_.read(&value[0],vlen);

        current_entry_ = {std::move(key),std::move(value)};
        current_pos_ += sizeof(klen) + sizeof(vlen) + klen + vlen;

        is_valid_ = true;
    }   
};


// Compaction : merges multiple overlapping sst into llevel files 

class Compactor{
public:
    static void CompactFiles(const std::vector<std::string>& input_paths , const std::string& output_path){
        if (input_paths.empty())return;

        std::map<std::string,std::string> merged_data;

        for (const auto& path:input_paths){
            SSTableIterator iter(path);
            while(iter.valid()){
                const auto& [k,v] = iter.Entry();

                if (v == "[DELETED]"){
                    merged_data.erase(k);
                }
                else{
                    merged_data[k] = v;
                }

                iter.Next();
            }
        }

        SSTableBuilder builder(output_path,4096);

        for (const auto& [k,v] : merged_data){
            builder.Add(k,v);
        }
        builder.Finish(); // it will add index block  , bloom filter block 

        // delete the old uncompacted input files 
        for (const auto& path:input_paths){
            std::filesystem::remove(path);
        }
    }
};