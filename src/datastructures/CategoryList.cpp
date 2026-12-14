#include "CategoryList.h"
#include "StringUtil.h"
#include <utility>

namespace cn {

namespace {
const std::size_t kMaxCatName = 40;
} // namespace

CategoryNode::CategoryNode(std::string n) : name(std::move(n)), next(nullptr) {}

CategoryList::CategoryList() : head_(nullptr), tail_(nullptr), size_(0) {}

CategoryList::~CategoryList() { clear(); }

void CategoryList::clear() {
    while (head_ != nullptr) {
        CategoryNode* doomed = head_;
        head_ = head_->next;
        delete doomed;
    }
    tail_ = nullptr;
    size_ = 0;
}

void CategoryList::swap(CategoryList& other) noexcept {
    std::swap(head_, other.head_);
    std::swap(tail_, other.tail_);
    std::swap(size_, other.size_);
}

void CategoryList::validate(const std::string& name) {
    const std::string trimmed = util::trim(name);
    if (trimmed.empty())
        throw DSError("Category name cannot be empty.");
    if (trimmed.size() > kMaxCatName)
        throw DSError("Category name must be at most 40 characters.");
}

CategoryNode* CategoryList::findNode(const std::string& name) const {
    const std::string key = util::trim(name);
    for (CategoryNode* cur = head_; cur != nullptr; cur = cur->next)
        if (util::equalsIgnoreCase(cur->name, key)) return cur;
    return nullptr;
}

CategoryNode* CategoryList::makeNode(const std::string& name) const {
    validate(name);
    if (findNode(name) != nullptr)
        throw DSError("Category '" + util::trim(name) + "' already exists.");
    return new CategoryNode(util::trim(name));
}

void CategoryList::seedDefaults() {
    const char* defaults[] = {"Coffee", "Tea", "Cold Drinks", "Desserts", "Snacks"};
    for (const char* cat : defaults) {
        if (findNode(cat) == nullptr) insertEnd(cat);
    }
}

void CategoryList::insertFront(const std::string& name) {
    CategoryNode* node = makeNode(name);
    node->next = head_;
    head_ = node;
    if (tail_ == nullptr) tail_ = node;
    ++size_;
}

void CategoryList::insertEnd(const std::string& name) {
    CategoryNode* node = makeNode(name);
    if (tail_ == nullptr) {
        head_ = tail_ = node;
    } else {
        tail_->next = node;
        tail_ = node;
    }
    ++size_;
}

std::string CategoryList::deleteByName(const std::string& name) {
    if (head_ == nullptr) throw DSError("Category list is empty.");
    const std::string key = util::trim(name);
    if (util::equalsIgnoreCase(head_->name, key)) {
        CategoryNode* doomed = head_;
        const std::string removed = doomed->name;
        head_ = doomed->next;
        if (head_ == nullptr) tail_ = nullptr;
        delete doomed;
        --size_;
        return removed;
    }
    CategoryNode* prev = head_;
    while (prev->next != nullptr && !util::equalsIgnoreCase(prev->next->name, key))
        prev = prev->next;
    if (prev->next == nullptr)
        throw DSError("Category '" + key + "' was not found.");
    CategoryNode* doomed = prev->next;
    const std::string removed = doomed->name;
    prev->next = doomed->next;
    if (doomed == tail_) tail_ = prev;
    delete doomed;
    --size_;
    return removed;
}

const CategoryNode* CategoryList::search(const std::string& name) const {
    return findNode(name);
}

void CategoryList::update(const std::string& oldName, const std::string& newName) {
    if (head_ == nullptr) throw DSError("Category list is empty.");
    CategoryNode* node = findNode(oldName);
    if (node == nullptr)
        throw DSError("Category '" + util::trim(oldName) + "' was not found.");
    validate(newName);
    CategoryNode* other = findNode(newName);
    if (other != nullptr && other != node)
        throw DSError("Category '" + util::trim(newName) + "' already exists.");
    node->name = util::trim(newName);
}

void CategoryList::traverse(const std::function<void(const CategoryNode&)>& visit) const {
    for (CategoryNode* cur = head_; cur != nullptr; cur = cur->next) visit(*cur);
}

} // namespace cn
