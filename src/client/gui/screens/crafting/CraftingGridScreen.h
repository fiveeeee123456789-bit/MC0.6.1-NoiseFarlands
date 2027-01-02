#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS_CRAFTING__CraftingGridScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS_CRAFTING__CraftingGridScreen_H__

#include "../../Screen.h"
#include "../../components/Button.h"
#include <vector>

class ItemInstance;
class Recipe;

// 现代 MC 式合成：把材料放进网格，取走结果；左侧配方书可一键摆放。
// size = 2 是背包自带合成，size = 3 是工作台。
class CraftingGridScreen : public Screen
{
public:
	CraftingGridScreen(int size);
	~CraftingGridScreen();

	void init() override;
	void setupPositions() override;
	void removed() override;
	void tick() override;
	void render(int xm, int ym, float a) override;
	void buttonClicked(Button* button) override;
protected:
	void mouseClicked(int x, int y, int buttonNum) override;
	void mouseReleased(int x, int y, int buttonNum) override;
private:
	enum { CELL = 18, BOOK_COLS = 4 };
	enum Area { NOWHERE, GRID, RESULT, INVENTORY, BOOK, ARMOR };
	struct Hit { Area area; int index; };

	Hit hitTest(int x, int y);
	void activate(const Hit& hit, bool secondary, int x, int y);
	void updateResult();
	bool takeResult(bool toInventory);      // 成功返回 true
	void returnGrid();
	void giveBack(ItemInstance*& item);
	void refreshBook();
	bool craftable(Recipe* recipe);
	void fillFromBook(Recipe* recipe);
	void armorPos(int i, int& x, int& y) const;
	bool _armorColumn;
	int inventorySlot(int cell) const;      // 画面第几格 -> 物品栏格号
	void drawSlot(int x, int y, const ItemInstance* item, bool faded = false);
	void drawStack(const ItemInstance* item, int x, int y);

	const int _size;
	ItemInstance* _grid[9];
	ItemInstance* _cursor;
	Recipe* _match;
	std::vector<Recipe*> _book;
	int _bookPage;
	bool _bookOpen;

	int _hotbar, _mainCount, _cols;
	int _px, _py, _pw, _ph, _gridX, _gridY, _resultX, _resultY, _mainX, _mainY, _hotY, _bookX;

	bool _pressed, _long;
	int _holdTicks, _sinceTap, _lastTap;
	int _pressX, _pressY;

	Touch::TButton bDone, bBook, bPrev, bNext;
};

#endif
