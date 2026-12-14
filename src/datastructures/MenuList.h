#pragma once
// ---------------------------------------------------------------------------
// MenuList : DOUBLY linked list of coffees (front + end pointers).
// Positions are 1-based. Names are unique (case-insensitive). Pure C++17.
// ---------------------------------------------------------------------------
#include <functional>
#include <string>
#include "DSError.h"

namespace cn {

struct RecipeItemNode {
    std::string     ingredient;
    double          amountPerUnit;
    RecipeItemNode* next;

    RecipeItemNode(std::string ing, double amt);
};

struct MenuNode {
    std::string     name;
    double          price;
    std::string     imagePath;   // optional picture of the coffee ("" = none)
    std::string     category;    // e.g. "Coffee", "Tea", "Cold Drinks", "Desserts", "Snacks"
    RecipeItemNode* recipeHead;  // singly linked list of ingredients per unit
    MenuNode*       next;
    MenuNode*       prev;

    MenuNode(std::string n, double p, std::string img = "", std::string cat = "Coffee");
    ~MenuNode();
    MenuNode(const MenuNode&) = delete;
    MenuNode& operator=(const MenuNode&) = delete;
};

struct MenuRecord {
    std::string name;
    double      price;
    std::string imagePath;
    std::string category;
};

class MenuList {
public:
    MenuList();
    ~MenuList();
    MenuList(const MenuList&) = delete;
    MenuList& operator=(const MenuList&) = delete;

    static void validate(const std::string& name, double price);
    void checkPosition(int pos) const;                 // valid: 1 .. count()+1

    void insertFront(const std::string& name, double price,
                     const std::string& imagePath = "", const std::string& category = "Coffee");
    void insertEnd  (const std::string& name, double price,
                     const std::string& imagePath = "", const std::string& category = "Coffee");
    void insertAt   (int pos, const std::string& name, double price,
                     const std::string& imagePath = "", const std::string& category = "Coffee");

    MenuRecord deleteFront();
    MenuRecord deleteEnd();
    MenuRecord deleteAt(int pos);
    MenuRecord deleteByName(const std::string& name);

    const MenuNode* search(const std::string& name) const;   // nullptr if not found
    int  positionOf(const std::string& name) const;          // 0 if not found
    void update(const std::string& oldName, const std::string& newName, double newPrice);
    void update(const std::string& oldName, const std::string& newName, double newPrice,
                const std::string& newCategory);
    void setImage(const std::string& name, const std::string& imagePath);   // "" removes the picture
    void setCategory(const std::string& name, const std::string& category);
    int  renameCategory(const std::string& oldCategory, const std::string& newCategory);
    int  countByCategory(const std::string& category) const;

    // ---- recipe management (per menu item)
    void setRecipeItem(const std::string& menuName, const std::string& ingredient, double amountPerUnit);
    void removeRecipeItem(const std::string& menuName, const std::string& ingredient);
    void clearRecipe(const std::string& menuName);
    int  recipeCount(const std::string& menuName) const;
    void traverseRecipe(const std::string& menuName,
                        const std::function<void(const RecipeItemNode&)>& visit) const;
    int  renameIngredientInRecipes(const std::string& oldName, const std::string& newName);
    int  removeIngredientFromRecipes(const std::string& ingredientName);

    int  count() const { return size_; }
    bool isEmpty() const { return head_ == nullptr; }
    void clear();
    void swap(MenuList& other) noexcept;

    void traverseForward (const std::function<void(const MenuNode&)>& visit) const;
    void traverseBackward(const std::function<void(const MenuNode&)>& visit) const;

private:
    MenuNode* head_;     // front
    MenuNode* tail_;     // end
    int       size_;

    MenuNode*  findNode(const std::string& name) const;
    MenuNode*  makeNode(const std::string& name, double price,
                        const std::string& imagePath, const std::string& category) const;
    MenuRecord unlink(MenuNode* node);
};

} // namespace cn
