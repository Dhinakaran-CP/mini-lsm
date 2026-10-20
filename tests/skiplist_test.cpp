#include "skiplist.h"
#include <cassert>
#include <iostream>

int main() {
    SkipList list;

    std::cout << "1. Inserting elements in unsorted order...\n";
    list.Insert("orange", "juice");
    list.Insert("apple", "pie");
    list.Insert("banana", "shake");
    list.Insert("mango", "sweet");

    std::cout << "2. Printing Level 0 list (Must be alphabetically sorted):\n";
    list.Print();

    std::cout << "3. Verifying Search...\n";
    std::string val;
    assert(list.Search("apple", val) && val == "pie");
    assert(list.Search("banana", val) && val == "shake");
    assert(list.Search("mango", val) && val == "sweet");
    assert(list.Search("orange", val) && val == "juice");
    assert(!list.Search("grapes", val)); // Non-existent key

    std::cout << "4. Verifying In-Place Update...\n";
    list.Insert("apple", "cider");
    assert(list.Search("apple", val) && val == "cider");

    std::cout << "5. Verifying Deletion...\n";
    assert(list.Delete("banana"));
    assert(!list.Search("banana", val)); // Must be gone!
    assert(!list.Delete("banana"));     // Second delete must return false

    std::cout << "6. List after deleting 'banana':\n";
    list.Print();

    std::cout << "\nALL SKIPLIST TESTS PASSED!\n";
    return 0;
}