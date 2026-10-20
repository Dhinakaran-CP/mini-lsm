#pragma once

#include <iostream>
#include <string>
#include <random>
#include <vector>

class SkipList{
private:
    static constexpr int MAX_LEVEL = 16;
    static constexpr float P = 0.5f;

    struct Node{
        std::string key;
        std::string value;
        std::vector<Node*>forward;

        Node(std::string k,std::string val,int level) : key(std::move(k)),value(std::move(val)),forward(level,nullptr){}

    };

    int current_level;
    Node* header;
    Node* nil; // last node representing +inf

    // Geometric distribution generator 

    int RandomLevel(){
        int lvl = 1;
        while((static_cast<float>(rand())/RAND_MAX)< P && lvl < MAX_LEVEL){
            lvl++;
        }

        return lvl;
    }
public:
    SkipList() : current_level(1){
        // nil is the dead end and it has zero forward pointers 
        nil = new Node("","",0);

        // Header always points MAX_LEVEL forward pointers 
        
        header = new Node("","",MAX_LEVEL);

        for(int i=0;i<MAX_LEVEL;i++){
            header -> forward[i] = nil;
        }
    }

    // destructor 

    ~SkipList(){
        Node* curr = header -> forward[0];
        while(curr != nil){
            Node* next = curr -> forward[0];
            delete curr;
            curr = next;
        } 
        delete header;
        delete nil;
    }

    // search : O(logN)

    bool Search(const std::string& key , std::string& value){
        Node* curr = header;
        for (int i=current_level-1;i>=0;--i){
            while(curr -> forward[i] != nil && curr -> forward[i]-> key < key){
                curr = curr -> forward[i];
            }
        }

        // now in level 0 

        curr = curr -> forward[0];

        if (curr != nil && curr->key == key){
            value = curr -> value;
            return true;
        }

        return false;
    }

    // Insert O(logN) .Search , Populate update[] which stores the predesscors 

    void Insert(const std::string& key , const std::string& value){
        std::vector<Node*> update(MAX_LEVEL,nullptr);

        Node* curr = header;

        // search down and record prede. at each level 

        for (int i=current_level-1;i>=0;--i){
            while(curr -> forward[i] != nil && curr -> forward[i]->key < key){
                curr = curr->forward[i];
            }
            update[i] = curr;
        }

        curr = curr -> forward[0];

        // key already exists 

        if (curr != nil && curr->key == key){
            curr -> value = value;
            return;
        }

        // key doesnt exist 
        int new_level = RandomLevel();

        // If new  node is taller than current list , the update it 

        if (new_level > current_level){
            for (int i=current_level;i<new_level;i++){
                update[i] = header;
            }
            current_level = new_level;
        }

        // allocate new node  and splice it into levels from 0 to new_level-1
        Node* new_node = new Node(key,value,new_level);
        
        for (int i=0;i<new_level;i++){
            new_node -> forward[i] = update[i] -> forward[i];
            update[i] -> forward[i] = new_node; 
        }
    }

    //Delete O(logN) 

    bool Delete(const std::string& key){
        std::vector<Node*> update(MAX_LEVEL,nullptr);
        
        Node* curr = header;

        for(int i=current_level-1;i>=0;--i){
            while(curr -> forward[i] != nil && curr -> forward[i] -> key < key){
                curr = curr -> forward[i];
            }

            update[i] = curr;
        }

        curr = curr -> forward[0];
        // Deletion element not found 

        if (curr == nil || curr -> key != key){
            return false;
        }

        // reconnect all back 

        for(int i=0;i<current_level;i++){
            if (update[i] -> forward[i] != curr){
                break;
            }
            update[i] -> forward[i] = curr -> forward[i];
        }

        delete curr;

        while(current_level > 1 && header -> forward[current_level-1] == nil){
            current_level--;
        }
        return true;
        
    }

    // Print 

    void Print(){
        Node* curr = header -> forward[0];
        while(curr != nil){
            std::cout << "[" << curr -> key <<":" << curr->value <<"] ->";
            curr = curr -> forward[0];
        }

        std::cout << "NIL\n";
    }
};