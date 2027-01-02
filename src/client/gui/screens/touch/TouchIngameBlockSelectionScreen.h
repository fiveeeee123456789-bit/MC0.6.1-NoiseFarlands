#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS_TOUCH__TouchIngameBlockSelectionScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS_TOUCH__TouchIngameBlockSelectionScreen_H__

#include "../../Screen.h"
#include "../../components/Button.h"
#include <vector>

class ItemInstance;

namespace Touch {

// 物品栏（设置界面风格）：创造模式带分类标签，生存模式带合成 / 盔甲。
class IngameBlockSelectionScreen : public Screen
{
public:
	IngameBlockSelectionScreen();

	virtual void init() override;
	virtual void setupPositions() override;
	virtual void removed() override;
	virtual void tick() override;
	void render(int xm, int ym, float a) override;
	void buttonClicked(Button* button) override;
protected:
	virtual void mouseClicked(int x, int y, int buttonNum) override;
	virtual void mouseReleased(int x, int y, int buttonNum) override;
	virtual void mouseWheel(int dx, int dy, int xm, int ym) override;
private:
	enum { CELL = 18, TABS = 8, TAB_W = 22 };
	void rebuild();                 // 按当前分类收集格子
	void updateDrag();
	void clampScroll();
	int hotbarSlots();
	int cellAt(int x, int y) const;
	int hotbarAt(int x, int y);
	int slotAt(int x, int y);       // 点到的实际格号（创造清单返回清单格），没有则 -1
	bool inCatalog(int x, int y) const;
	void activate(int x, int y, bool secondary);
	void giveBackCursor();
	void drawSlot(int x, int y, const ItemInstance* item, bool highlight);
	void drawPanel(int x, int y, int w, int h);
	void drawIcon(const ItemInstance* item, int x, int y);

	ItemInstance* _cursor;          // 手上拿着的物品
	int _holdTicks, _sinceTap, _lastTapSlot;
	bool _longPressed;
	int _mouseX, _mouseY;
	std::vector<int> _slots;        // 物品栏里的实际格号
	int _tab;
	bool _creative;
	int _cols, _gridX, _gridY, _gridH, _hotbarY;
	int _px, _py, _pw, _ph;         // 灰色面板
	float _scroll;
	bool _pressed, _dragging;
	int _pressX, _pressY;
	float _pressScroll;

	TButton bDone, bCraft, bArmor;
};

}

#endif
