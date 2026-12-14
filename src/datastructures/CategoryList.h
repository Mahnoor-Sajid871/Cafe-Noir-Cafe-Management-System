#pragma once
// ---------------------------------------------------------------------------
// CategoryList : SINGLY linked list of menu categories.
// Names are unique (case-insensitive). Pure C++17, no Qt.
// ---------------------------------------------------------------------------
#include <functional>
#include <string>
#include "DSError.h"

namespace cn {

struct CategoryNode {
    std::string   name;
    CategoryNode* next;

    explicit CategoryNode(std::string n);
};

class CategoryList {
public:
    CategoryList();
    ~CategoryList();
    CategoryList(const CategoryList&) = delete;
    CategoryList& operator=(const CategoryList&) = delete;

    static void validate(const std::string& name);

    void seedDefaults();
    void insertFront(const std::string& name);
    void insertEnd  (const std::string& name);
    std::string deleteByName(const std::string& name);

    const CategoryNode* search(const std::string& name) const;
    void update(const std::string& oldName, const std::string& newName);

    int  count() const { return size_; }
    bool isEmpty() const { return head_ == nullptr; }
    void clear();
    void swap(CategoryList& other) noexcept;

    void traverse(const std::function<void(const CategoryNode&)>& visit) const;

private:
    CategoryNode* head_;
    CategoryNode* tail_;
    int           size_;

    CategoryNode* findNode(const std::string& name) const;
    CategoryNode* makeNode(const std::string& name) const;
};

} // namespace cn
