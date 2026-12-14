#include "BaristaList.h"
#include "StringUtil.h"
#include <cctype>
#include <utility>

namespace cn {

static const std::size_t kMaxName = 50;

namespace {

int parseMinutes(const std::string& hhmm) {
    if (!BaristaList::isValidShiftTime(hhmm)) return -1;
    const int h = (hhmm[0] - '0') * 10 + (hhmm[1] - '0');
    const int m = (hhmm[3] - '0') * 10 + (hhmm[4] - '0');
    return h * 60 + m;
}

} // namespace

BaristaNode::BaristaNode(std::string n, std::string start, std::string end)
    : name(std::move(n)), shiftStart(std::move(start)), shiftEnd(std::move(end)), next(nullptr) {}

BaristaList::BaristaList() : head_(nullptr), tail_(nullptr), duty_(nullptr), size_(0) {}

BaristaList::~BaristaList() { clear(); }

void BaristaList::clear() {
    if (head_ != nullptr) {
        tail_->next = nullptr;                          // break the circle first
        while (head_ != nullptr) {
            BaristaNode* doomed = head_;
            head_ = head_->next;
            delete doomed;
        }
    }
    head_ = tail_ = duty_ = nullptr;
    size_ = 0;
}

void BaristaList::swap(BaristaList& other) noexcept {
    std::swap(head_, other.head_);
    std::swap(tail_, other.tail_);
    std::swap(duty_, other.duty_);
    std::swap(size_, other.size_);
}

// -------------------------------------------------------------- validation
void BaristaList::validate(const std::string& name) {
    const std::string trimmed = util::trim(name);
    if (trimmed.empty())
        throw DSError("Barista name cannot be empty.");
    if (trimmed.size() > kMaxName)
        throw DSError("Barista name must be at most 50 characters.");
}

bool BaristaList::isValidShiftTime(const std::string& hhmm) {
    if (hhmm.size() != 5 || hhmm[2] != ':') return false;
    for (int i : {0, 1, 3, 4}) {
        if (!std::isdigit(static_cast<unsigned char>(hhmm[i]))) return false;
    }
    const int h = (hhmm[0] - '0') * 10 + (hhmm[1] - '0');
    const int m = (hhmm[3] - '0') * 10 + (hhmm[4] - '0');
    return h >= 0 && h <= 23 && m >= 0 && m <= 59;
}

void BaristaList::validateShift(const std::string& start, const std::string& end) {
    const std::string s = util::trim(start);
    const std::string e = util::trim(end);
    if (!isValidShiftTime(s) || !isValidShiftTime(e))
        throw DSError("Shift times must be valid HH:MM (24-hour) values.");
}

bool BaristaList::isTimeInShift(const std::string& start, const std::string& end, int hour, int minute) {
    const int s = parseMinutes(util::trim(start));
    const int e = parseMinutes(util::trim(end));
    if (s < 0 || e < 0) return false;
    const int now = hour * 60 + minute;
    if (s == e) return true;                          // 24-hour shift
    if (s < e)  return now >= s && now <= e;          // same-day shift
    return now >= s || now <= e;                      // overnight shift
}

BaristaNode* BaristaList::makeNode(const std::string& name,
                                   const std::string& shiftStart,
                                   const std::string& shiftEnd) const {
    validate(name);
    validateShift(shiftStart, shiftEnd);
    if (findNode(name) != nullptr)
        throw DSError("Barista '" + util::trim(name) + "' already exists.");
    return new BaristaNode(util::trim(name), util::trim(shiftStart), util::trim(shiftEnd));
}

// --------------------------------------------------------------- insertion
void BaristaList::insertFront(const std::string& name,
                              const std::string& shiftStart,
                              const std::string& shiftEnd) {
    BaristaNode* node = makeNode(name, shiftStart, shiftEnd);
    if (head_ == nullptr) {
        node->next = node;                              // single node points to itself
        head_ = tail_ = duty_ = node;
    } else {
        node->next = head_;
        tail_->next = node;                             // keep the circle closed
        head_ = node;
    }
    ++size_;
}

void BaristaList::insertEnd(const std::string& name,
                            const std::string& shiftStart,
                            const std::string& shiftEnd) {
    BaristaNode* node = makeNode(name, shiftStart, shiftEnd);
    if (head_ == nullptr) {
        node->next = node;
        head_ = tail_ = duty_ = node;
    } else {
        tail_->next = node;
        node->next = head_;
        tail_ = node;
    }
    ++size_;
}

void BaristaList::checkPosition(int pos) const {
    if (pos < 1 || pos > size_ + 1)
        throw DSError("Position must be between 1 and " + std::to_string(size_ + 1) + ".");
}

void BaristaList::insertAt(int pos, const std::string& name,
                           const std::string& shiftStart,
                           const std::string& shiftEnd) {
    checkPosition(pos);
    if (pos == 1)         { insertFront(name, shiftStart, shiftEnd); return; }
    if (pos == size_ + 1) { insertEnd(name, shiftStart, shiftEnd);   return; }
    BaristaNode* node = makeNode(name, shiftStart, shiftEnd);
    BaristaNode* prev = head_;
    for (int i = 1; i < pos - 1; ++i) prev = prev->next;
    node->next = prev->next;
    prev->next = node;
    ++size_;
}

// ---------------------------------------------------------------- deletion
// prev is the node before 'node' in the circle (ignored when size_ == 1).
std::string BaristaList::removeNode(BaristaNode* prev, BaristaNode* node) {
    const std::string name = node->name;
    if (size_ == 1) {
        head_ = tail_ = duty_ = nullptr;
    } else {
        prev->next = node->next;                        // bypass node
        if (node == head_) head_ = node->next;
        if (node == tail_) tail_ = prev;
        if (node == duty_) duty_ = node->next;          // turn passes to the next barista
    }
    delete node;
    --size_;
    return name;
}

std::string BaristaList::deleteFront() {
    if (head_ == nullptr) throw DSError("The barista rotation is empty.");
    return removeNode(tail_, head_);                    // tail is the node before head
}

std::string BaristaList::deleteEnd() {
    if (head_ == nullptr) throw DSError("The barista rotation is empty.");
    BaristaNode* prev = head_;
    while (prev->next != tail_ && prev != tail_) prev = prev->next;   // node before tail
    return removeNode(prev, tail_);
}

std::string BaristaList::deleteByName(const std::string& name) {
    if (head_ == nullptr) throw DSError("The barista rotation is empty.");
    const std::string key = util::trim(name);
    BaristaNode* prev = tail_;
    BaristaNode* cur  = head_;
    for (int i = 0; i < size_; ++i) {
        if (util::equalsIgnoreCase(cur->name, key)) return removeNode(prev, cur);
        prev = cur;
        cur = cur->next;
    }
    throw DSError("Barista '" + key + "' was not found.");
}

std::string BaristaList::deleteAt(int pos) {
    if (head_ == nullptr) throw DSError("The barista rotation is empty.");
    if (pos < 1 || pos > size_)
        throw DSError("Position must be between 1 and " + std::to_string(size_) + ".");
    if (pos == 1)     return deleteFront();
    if (pos == size_) return deleteEnd();
    BaristaNode* prev = head_;
    for (int i = 1; i < pos - 1; ++i) prev = prev->next;
    return removeNode(prev, prev->next);
}

// ---------------------------------------------------------- search / update
BaristaNode* BaristaList::findNode(const std::string& name) const {
    const std::string key = util::trim(name);
    BaristaNode* cur = head_;
    for (int i = 0; i < size_; ++i, cur = cur->next)
        if (util::equalsIgnoreCase(cur->name, key)) return cur;
    return nullptr;
}

const BaristaNode* BaristaList::search(const std::string& name) const { return findNode(name); }

int BaristaList::positionOf(const std::string& name) const {
    const std::string key = util::trim(name);
    BaristaNode* cur = head_;
    for (int i = 1; i <= size_; ++i, cur = cur->next)
        if (util::equalsIgnoreCase(cur->name, key)) return i;
    return 0;
}

void BaristaList::update(const std::string& oldName, const std::string& newName) {
    if (head_ == nullptr) throw DSError("The barista rotation is empty.");
    BaristaNode* node = findNode(oldName);
    if (node == nullptr)
        throw DSError("Barista '" + util::trim(oldName) + "' was not found.");
    validate(newName);
    BaristaNode* other = findNode(newName);
    if (other != nullptr && other != node)
        throw DSError("Barista '" + util::trim(newName) + "' already exists.");
    node->name = util::trim(newName);
}

void BaristaList::update(const std::string& oldName, const std::string& newName,
                         const std::string& shiftStart, const std::string& shiftEnd) {
    validateShift(shiftStart, shiftEnd);
    update(oldName, newName);
    setShift(newName, shiftStart, shiftEnd);
}

void BaristaList::setShift(const std::string& name, const std::string& shiftStart,
                           const std::string& shiftEnd) {
    if (head_ == nullptr) throw DSError("The barista rotation is empty.");
    validateShift(shiftStart, shiftEnd);
    BaristaNode* node = findNode(name);
    if (node == nullptr)
        throw DSError("Barista '" + util::trim(name) + "' was not found.");
    node->shiftStart = util::trim(shiftStart);
    node->shiftEnd   = util::trim(shiftEnd);
}

// ---------------------------------------------------------------- rotation
void BaristaList::advance() {
    if (duty_ == nullptr) throw DSError("The barista rotation is empty.");
    duty_ = duty_->next;
}

std::string BaristaList::assign() {
    if (duty_ == nullptr) throw DSError("No baristas available. Add a barista first.");
    const std::string name = duty_->name;
    duty_ = duty_->next;
    return name;
}

void BaristaList::setDuty(const std::string& name) {
    if (head_ == nullptr) throw DSError("The barista rotation is empty.");
    BaristaNode* node = findNode(name);
    if (node == nullptr)
        throw DSError("Barista '" + util::trim(name) + "' was not found.");
    duty_ = node;
}

void BaristaList::traverse(const std::function<void(const BaristaNode&, bool)>& visit) const {
    BaristaNode* cur = head_;
    for (int i = 0; i < size_; ++i, cur = cur->next) visit(*cur, cur == duty_);
}

} // namespace cn
