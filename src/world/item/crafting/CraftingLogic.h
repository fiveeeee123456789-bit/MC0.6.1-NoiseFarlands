#ifndef NET_MINECRAFT_WORLD_ITEM_CRAFTING__CraftingLogic_H__
#define NET_MINECRAFT_WORLD_ITEM_CRAFTING__CraftingLogic_H__

// 网格合成：匹配、消耗、配方书自动摆放。n 为网格边长（2 或 3）。
#include "Recipe.h"
#include "Recipes.h"
#include "../../inventory/CraftingContainer.h"
#include <vector>

namespace CraftingLogic {

// CraftingContainer 缺少一个纯虚函数，这里补齐才能实例化
class Grid3x3 : public CraftingContainer {
public:
    Grid3x3() : CraftingContainer(3, 3) {}
    using CraftingContainer::setItem;
    void setItem(int slot, ItemInstance* item) { CraftingContainer::setItem(slot, item ? *item : ItemInstance()); }
};

inline int ingredientCount(Recipe* r) {
    const std::vector<ItemInstance> items = r->getItemPack().getItemInstances();
    int total = 0;
    for (size_t i = 0; i < items.size(); ++i) total += items[i].count;
    return total;
}

// grid 是 n*n 个格子，空格为 NULL
inline Recipe* match(const RecipeList& recipes, ItemInstance* const* grid, int n) {
    Grid3x3 container;
    int occupied = 0;
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            if (grid[y * n + x]) { container.setItem(y * 3 + x, grid[y * n + x]); ++occupied; }
    if (!occupied) return NULL;
    for (size_t i = 0; i < recipes.size(); ++i) {
        Recipe* r = recipes[i];
        if (n < 3 && r->getCraftingSize() != Recipe::SIZE_2X2) continue;
        if (ingredientCount(r) != occupied) continue;      // 挡掉“多放了东西也能合成”
        if (r->matches(&container)) return r;
    }
    return NULL;
}

}

#endif
