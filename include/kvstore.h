#pragma once 

#include "skiplist.h"
#include "wal.h"
#include "sstable.h"
#include "compaction.h"

#include <string>
#include <vector>
#include <optional>
#include <filesystem>
#include <iostream>


class KVStore{
private:
    std::string db_dir_;
    std::string wal_path_;

    SkipList memtable_;

    std::unique_ptr<WALWriter> wal_writer_;

    size_t memtable_size_bytes_ = 0;
    const size_t MEMTABLE_THRESHOLD_BYTES = 1024*1024; // 1MB
    uint64_t next_sst_id_ = 1;

    std::vector<std::string>sstable_files_; // keep track of path of sst from newest to oldest 

    void FlushMemTable();

public:

    explicit KVStore(std::string db_dir_);
    ~KVStore();

    KVStore(const KVStore&) = delete;
    KVStore& operator=(const KVStore&) = delete;

    void Put(const std::string& key , const std::string& value,bool sync = false);
    std::optional<std::string>Get(const std::string& key);
    bool Delete(const std::string& key);

    void ForceFlush(){
        FlushMemTable();
    }

};