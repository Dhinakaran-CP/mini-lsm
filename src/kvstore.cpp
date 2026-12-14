#include "kvstore.h"

KVStore::KVStore(std::string db_dir) : db_dir_(std::move(db_dir)){
    if (!std::filesystem::exists(db_dir_)){
        std::filesystem::create_directories(db_dir_);
    }

    wal_path_ = db_dir_ + "/wal.log";

    // crash recovery 
    // reload existing wal into Memtable(skiplist)  if it exist 

    if (std::filesystem::exists(wal_path_)){
        WALReader reader(wal_path_);
        reader.Replay(memtable_);
    }

    // if not  exist , then create new 

    wal_writer_ = std::make_unique<WALWriter>(wal_path_);

    // explore any existing sst on disk
    for (const auto& entry : std::filesystem::directory_iterator(db_dir_)){
        if (entry.path().extension() == ".sst"){
            sstable_files_.push_back(entry.path().string());
        }
    }
    // sort newest sst in the front
    std::sort(sstable_files_.rbegin(),sstable_files_.rend());
}

KVStore::~KVStore(){
    // sync the wal before destroying 
    if (wal_writer_){
        wal_writer_ -> Sync();
    }
}

void KVStore::FlushMemTable(){

   //when flushing  , we keep wal safe until full sstable flush is active 
   if (wal_writer_){
        wal_writer_ -> Sync();
   }
}

void KVStore::Put(const std::string& key , const std::string& value,bool sync){
    // append to wal first 

    wal_writer_ -> Append(RecordType::PUT,key,value);
    
    // if sync == true . sync 
    if (sync){
        wal_writer_ -> Sync();
    }
    //Insert 
    memtable_.Insert(key,value);

    
}

std::optional<std::string> KVStore::Get(const std::string& key){
    // check active memtable 

    std::string val;
    if (memtable_.Search(key,val)){
        if (val == "[DELETED]"){
            return std::nullopt;
        }

        return val;
    }

    // search sstable 

    for (const auto& sst_path : sstable_files_){
        SSTableReader reader(sst_path);
        auto disk_val = reader.Get(key);
        if (disk_val.has_value()){
            if (disk_val.value() == "[DELETED]"){
                return std::nullopt;
            }

            return disk_val;
        }
    }

    return std::nullopt;
}


bool KVStore::Delete(const std::string& key){
    auto existing = Get(key);
    if(!existing.has_value()){
        return false;
    }

    // write the tomstone for deleted  ones 

    wal_writer_ -> Append(RecordType::DELETE,key,"[DELETED]");
    memtable_.Insert(key,"[DELETED]");
    return true;
}
