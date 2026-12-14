#pragma once
// ---------------------------------------------------------------------------
// BaristaList : CIRCULAR singly linked list (last node points back to head).
// Keeps head, tail and a "duty" pointer = the barista whose turn it is.
// Names are unique (case-insensitive). Pure C++17, no Qt.
// ---------------------------------------------------------------------------
#include <functional>
#include <string>
#include "DSError.h"

namespace cn {

struct BaristaNode {
    std::string  name;
    std::string  shiftStart;   // "HH:MM" 24-hour format
    std::string  shiftEnd;     // "HH:MM" 24-hour format
    BaristaNode* next;

    explicit BaristaNode(std::string n, std::string start = "08:00", std::string end = "22:00");
};

class BaristaList {
public:
    BaristaList();
    ~BaristaList();
    BaristaList(const BaristaList&) = delete;
    BaristaList& operator=(const BaristaList&) = delete;

    static void validate(const std::string& name);
    static bool isValidShiftTime(const std::string& hhmm);
    static void validateShift(const std::string& start, const std::string& end);
    static bool isTimeInShift(const std::string& start, const std::string& end, int hour, int minute);
    void checkPosition(int pos) const;                 // valid: 1 .. count()+1

    void insertFront(const std::string& name,
                     const std::string& shiftStart = "08:00",
                     const std::string& shiftEnd   = "22:00");
    void insertEnd  (const std::string& name,
                     const std::string& shiftStart = "08:00",
                     const std::string& shiftEnd   = "22:00");
    void insertAt   (int pos, const std::string& name,
                     const std::string& shiftStart = "08:00",
                     const std::string& shiftEnd   = "22:00");

    std::string deleteFront();                         // each returns the removed name
    std::string deleteEnd();
    std::string deleteAt(int pos);
    std::string deleteByName(const std::string& name);

    const BaristaNode* search(const std::string& name) const;   // nullptr if not found
    int  positionOf(const std::string& name) const;             // 0 if not found
    void update(const std::string& oldName, const std::string& newName);
    void update(const std::string& oldName, const std::string& newName,
                const std::string& shiftStart, const std::string& shiftEnd);
    void setShift(const std::string& name, const std::string& shiftStart, const std::string& shiftEnd);

    // ---- rotation
    void        advance();                             // move the turn forward
    std::string assign();                              // return barista on duty, THEN advance
    void        setDuty(const std::string& name);      // set duty pointer to matching barista
    const BaristaNode* duty() const { return duty_; }  // nullptr if the list is empty

    int  count() const { return size_; }
    bool isEmpty() const { return head_ == nullptr; }
    void clear();
    void swap(BaristaList& other) noexcept;

    // Walks the circle exactly once, starting at the head.
    void traverse(const std::function<void(const BaristaNode&, bool onDuty)>& visit) const;

private:
    BaristaNode* head_;
    BaristaNode* tail_;      // tail_->next == head_ whenever the list is not empty
    BaristaNode* duty_;
    int          size_;

    BaristaNode* findNode(const std::string& name) const;
    BaristaNode* makeNode(const std::string& name,
                          const std::string& shiftStart, const std::string& shiftEnd) const;
    std::string  removeNode(BaristaNode* prev, BaristaNode* node);
};

} // namespace cn
