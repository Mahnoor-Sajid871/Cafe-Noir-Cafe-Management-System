#include "MenuList.h"
#include "StringUtil.h"
#include <cmath>
#include <utility>

namespace cn {

static const std::size_t kMaxName = 60;

RecipeItemNode::RecipeItemNode(std::string ing, double amt)
    : ingredient(std::move(ing)), amountPerUnit(amt), next(nullptr) {}

MenuNode::MenuNode(std::string n, double p, std::string img, std::string cat)
    : name(std::move(n)), price(p), imagePath(std::move(img)),
      category(cat.empty() ? "Coffee" : std::move(cat)),
      recipeHead(nullptr), next(nullptr), prev(nullptr) {}

MenuNode::~MenuNode() {
    while (recipeHead != nullptr) {
        RecipeItemNode* doomed = recipeHead;
        recipeHead = recipeHead->next;
        delete doomed;
    }
}

MenuList::MenuList() : head_(nullptr), tail_(nullptr), size_(0) {}

MenuList::~MenuList() { clear(); }

void MenuList::clear() {
    while (head_ != nullptr) {
        MenuNode* doomed = head_;
        head_ = head_->next;
        delete doomed;
    }
    tail_ = nullptr;
    size_ = 0;
}

void MenuList::swap(MenuList& other) noexcept {
    std::swap(head_, other.head_);
    std::swap(tail_, other.tail_);
    std::swap(size_, other.size_);
}

// -------------------------------------------------------------- validation
void MenuList::validate(const std::string& name, double price) {
    const std::string trimmed = util::trim(name);
    if (trimmed.empty())
        throw DSError("Coffee name cannot be empty.");
    if (trimmed.size() > kMaxName)
        throw DSError("Coffee name must be at most 60 characters.");
    if (!std::isfinite(price))
        throw DSError("Price must be a valid number.");
    if (price <= 0.0)
        throw DSError("Price must be greater than zero.");
    if (price > 10000000.0)
        throw DSError("Price is unrealistically large.");
}

void MenuList::checkPosition(int pos) const {
    if (pos < 1 || pos > size_ + 1)
        throw DSError("Position must be between 1 and " + std::to_string(size_ + 1) + ".");
}

MenuNode* MenuList::makeNode(const std::string& name, double price,
                             const std::string& imagePath, const std::string& category) const {
    validate(name, price);
    if (findNode(name) != nullptr)
        throw DSError("'" + util::trim(name) + "' is already on the menu.");
    const std::string cat = util::trim(category);
    return new MenuNode(util::trim(name), price, util::trim(imagePath), cat.empty() ? "Coffee" : cat);
}

// --------------------------------------------------------------- insertion
void MenuList::insertFront(const std::string& name, double price,
                           const std::string& imagePath, const std::string& category) {
    MenuNode* node = makeNode(name, price, imagePath, category);
    if (head_ == nullptr) {
        head_ = tail_ = node;
    } else {
        node->next = head_;
        head_->prev = node;
        head_ = node;
    }
    ++size_;
}

void MenuList::insertEnd(const std::string& name, double price,
                         const std::string& imagePath, const std::string& category) {
    MenuNode* node = makeNode(name, price, imagePath, category);
    if (tail_ == nullptr) {
        head_ = tail_ = node;
    } else {
        node->prev = tail_;
        tail_->next = node;
        tail_ = node;
    }
    ++size_;
}

void MenuList::insertAt(int pos, const std::string& name, double price,
                        const std::string& imagePath, const std::string& category) {
    checkPosition(pos);
    if (pos == 1)         { insertFront(name, price, imagePath, category); return; }
    if (pos == size_ + 1) { insertEnd(name, price, imagePath, category);   return; }
    MenuNode* node = makeNode(name, price, imagePath, category);
    MenuNode* cur = head_;                               // node currently at 'pos'
    for (int i = 1; i < pos; ++i) cur = cur->next;
    node->prev = cur->prev;                              // insert BEFORE cur
    node->next = cur;
    cur->prev->next = node;
    cur->prev = node;
    ++size_;
}

// ---------------------------------------------------------------- deletion
MenuRecord MenuList::unlink(MenuNode* node) {
    if (node->prev != nullptr) node->prev->next = node->next; else head_ = node->next;
    if (node->next != nullptr) node->next->prev = node->prev; else tail_ = node->prev;
    MenuRecord rec{node->name, node->price, node->imagePath, node->category};
    delete node;
    --size_;
    return rec;
}

MenuRecord MenuList::deleteFront() {
    if (head_ == nullptr) throw DSError("The menu is empty.");
    return unlink(head_);
}

MenuRecord MenuList::deleteEnd() {
    if (tail_ == nullptr) throw DSError("The menu is empty.");
    return unlink(tail_);
}

MenuRecord MenuList::deleteByName(const std::string& name) {
    if (head_ == nullptr) throw DSError("The menu is empty.");
    MenuNode* node = findNode(name);
    if (node == nullptr)
        throw DSError("'" + util::trim(name) + "' was not found on the menu.");
    return unlink(node);
}

MenuRecord MenuList::deleteAt(int pos) {
    if (head_ == nullptr) throw DSError("The menu is empty.");
    if (pos < 1 || pos > size_)
        throw DSError("Position must be between 1 and " + std::to_string(size_) + ".");
    if (pos == 1)     return deleteFront();
    if (pos == size_) return deleteEnd();
    MenuNode* cur = head_;
    for (int i = 1; i < pos; ++i) cur = cur->next;
    return unlink(cur);
}

// ---------------------------------------------------------- search / update
MenuNode* MenuList::findNode(const std::string& name) const {
    const std::string key = util::trim(name);
    for (MenuNode* cur = head_; cur != nullptr; cur = cur->next)
        if (util::equalsIgnoreCase(cur->name, key)) return cur;
    return nullptr;
}

const MenuNode* MenuList::search(const std::string& name) const { return findNode(name); }

int MenuList::positionOf(const std::string& name) const {
    const std::string key = util::trim(name);
    int pos = 1;
    for (MenuNode* cur = head_; cur != nullptr; cur = cur->next, ++pos)
        if (util::equalsIgnoreCase(cur->name, key)) return pos;
    return 0;
}

void MenuList::update(const std::string& oldName, const std::string& newName, double newPrice) {
    if (head_ == nullptr) throw DSError("The menu is empty.");
    MenuNode* node = findNode(oldName);
    if (node == nullptr)
        throw DSError("'" + util::trim(oldName) + "' was not found on the menu.");
    validate(newName, newPrice);
    MenuNode* other = findNode(newName);
    if (other != nullptr && other != node)
        throw DSError("'" + util::trim(newName) + "' is already on the menu.");
    node->name  = util::trim(newName);
    node->price = newPrice;
}

void MenuList::update(const std::string& oldName, const std::string& newName, double newPrice,
                      const std::string& newCategory) {
    update(oldName, newName, newPrice);
    setCategory(newName, newCategory);
}

void MenuList::setImage(const std::string& name, const std::string& imagePath) {
    if (head_ == nullptr) throw DSError("The menu is empty.");
    MenuNode* node = findNode(name);
    if (node == nullptr)
        throw DSError("'" + util::trim(name) + "' was not found on the menu.");
    node->imagePath = util::trim(imagePath);
}

void MenuList::setCategory(const std::string& name, const std::string& category) {
    if (head_ == nullptr) throw DSError("The menu is empty.");
    MenuNode* node = findNode(name);
    if (node == nullptr)
        throw DSError("'" + util::trim(name) + "' was not found on the menu.");
    const std::string cat = util::trim(category);
    if (cat.empty()) throw DSError("Category cannot be empty.");
    node->category = cat;
}

int MenuList::renameCategory(const std::string& oldCategory, const std::string& newCategory) {
    const std::string fresh = util::trim(newCategory);
    if (fresh.empty()) throw DSError("Category name cannot be empty.");
    int changed = 0;
    for (MenuNode* cur = head_; cur != nullptr; cur = cur->next) {
        if (util::equalsIgnoreCase(cur->category, oldCategory)) {
            cur->category = fresh;
            ++changed;
        }
    }
    return changed;
}

int MenuList::countByCategory(const std::string& category) const {
    const std::string key = util::trim(category);
    int c = 0;
    for (MenuNode* cur = head_; cur != nullptr; cur = cur->next) {
        if (util::equalsIgnoreCase(cur->category, key)) ++c;
    }
    return c;
}

// ----------------------------------------------------------------- recipes
void MenuList::setRecipeItem(const std::string& menuName, const std::string& ingredient,
                             double amountPerUnit) {
    if (head_ == nullptr) throw DSError("The menu is empty.");
    MenuNode* node = findNode(menuName);
    if (node == nullptr)
        throw DSError("'" + util::trim(menuName) + "' was not found on the menu.");
    const std::string ing = util::trim(ingredient);
    if (ing.empty())
        throw DSError("Ingredient name cannot be empty.");
    if (!std::isfinite(amountPerUnit) || amountPerUnit <= 0.0)
        throw DSError("Ingredient quantity per unit must be greater than zero.");
    if (amountPerUnit > 1000000.0)
        throw DSError("Ingredient quantity per unit is unrealistically large.");

    RecipeItemNode* tail = nullptr;
    for (RecipeItemNode* r = node->recipeHead; r != nullptr; r = r->next) {
        if (util::equalsIgnoreCase(r->ingredient, ing)) {
            r->ingredient = ing;
            r->amountPerUnit = amountPerUnit;
            return;
        }
        tail = r;
    }
    auto* fresh = new RecipeItemNode(ing, amountPerUnit);
    if (tail == nullptr) node->recipeHead = fresh;
    else                 tail->next = fresh;
}

void MenuList::removeRecipeItem(const std::string& menuName, const std::string& ingredient) {
    if (head_ == nullptr) throw DSError("The menu is empty.");
    MenuNode* node = findNode(menuName);
    if (node == nullptr)
        throw DSError("'" + util::trim(menuName) + "' was not found on the menu.");
    const std::string ing = util::trim(ingredient);
    RecipeItemNode* prev = nullptr;
    RecipeItemNode* cur = node->recipeHead;
    while (cur != nullptr && !util::equalsIgnoreCase(cur->ingredient, ing)) {
        prev = cur;
        cur = cur->next;
    }
    if (cur == nullptr)
        throw DSError("Ingredient '" + ing + "' is not in '" + node->name + "' recipe.");
    if (prev == nullptr) node->recipeHead = cur->next;
    else                 prev->next = cur->next;
    delete cur;
}

void MenuList::clearRecipe(const std::string& menuName) {
    if (head_ == nullptr) throw DSError("The menu is empty.");
    MenuNode* node = findNode(menuName);
    if (node == nullptr)
        throw DSError("'" + util::trim(menuName) + "' was not found on the menu.");
    while (node->recipeHead != nullptr) {
        RecipeItemNode* doomed = node->recipeHead;
        node->recipeHead = doomed->next;
        delete doomed;
    }
}

int MenuList::recipeCount(const std::string& menuName) const {
    const MenuNode* node = findNode(menuName);
    if (node == nullptr) return 0;
    int c = 0;
    for (RecipeItemNode* r = node->recipeHead; r != nullptr; r = r->next) ++c;
    return c;
}

void MenuList::traverseRecipe(const std::string& menuName,
                              const std::function<void(const RecipeItemNode&)>& visit) const {
    const MenuNode* node = findNode(menuName);
    if (node == nullptr) return;
    for (RecipeItemNode* r = node->recipeHead; r != nullptr; r = r->next) visit(*r);
}

int MenuList::renameIngredientInRecipes(const std::string& oldName, const std::string& newName) {
    const std::string fresh = util::trim(newName);
    if (fresh.empty()) throw DSError("Ingredient name cannot be empty.");
    int changed = 0;
    for (MenuNode* m = head_; m != nullptr; m = m->next) {
        for (RecipeItemNode* r = m->recipeHead; r != nullptr; r = r->next) {
            if (util::equalsIgnoreCase(r->ingredient, oldName)) {
                r->ingredient = fresh;
                ++changed;
            }
        }
    }
    return changed;
}

int MenuList::removeIngredientFromRecipes(const std::string& ingredientName) {
    const std::string key = util::trim(ingredientName);
    int removed = 0;
    for (MenuNode* m = head_; m != nullptr; m = m->next) {
        RecipeItemNode* prev = nullptr;
        RecipeItemNode* cur = m->recipeHead;
        while (cur != nullptr) {
            if (util::equalsIgnoreCase(cur->ingredient, key)) {
                RecipeItemNode* doomed = cur;
                cur = cur->next;
                if (prev == nullptr) m->recipeHead = cur;
                else                 prev->next = cur;
                delete doomed;
                ++removed;
            } else {
                prev = cur;
                cur = cur->next;
            }
        }
    }
    return removed;
}

// --------------------------------------------------------------- traversal
void MenuList::traverseForward(const std::function<void(const MenuNode&)>& visit) const {
    for (MenuNode* cur = head_; cur != nullptr; cur = cur->next) visit(*cur);
}

void MenuList::traverseBackward(const std::function<void(const MenuNode&)>& visit) const {
    for (MenuNode* cur = tail_; cur != nullptr; cur = cur->prev) visit(*cur);
}

} // namespace cn
