#include "TouchIngameBlockSelectionScreen.h"
#include "../crafting/WorkbenchScreen.h"
#include "../ArmorScreen.h"
#include "../../Font.h"
#include "../../Gui.h"
#include "../../../Minecraft.h"
#include "../../../player/LocalPlayer.h"
#include "../../../renderer/gles.h"
#include "../../../renderer/Tesselator.h"
#include "../../../renderer/entity/ItemRenderer.h"
#include "../../../sound/SoundEngine.h"
#include "../../../../world/entity/player/Inventory.h"
#include "../../../../world/item/Item.h"
#include "../../../../world/item/ItemInstance.h"
#include "../../../../world/item/ItemCategory.h"
#include "../../../../world/item/crafting/Recipe.h"
#include "../../../../platform/input/Mouse.h"
#include <cstdlib>

namespace Touch {

static const char* TabNames[6] = { "全部", "建筑", "工具", "食物", "装饰", "机关" };
static const int TabMask[6] = { 0, ItemCategory::Structures, ItemCategory::Tools,
	ItemCategory::FoodArmor, ItemCategory::Decorations, ItemCategory::Mechanisms };

IngameBlockSelectionScreen::IngameBlockSelectionScreen()
:	_tab(0), _creative(false), _cols(9), _gridX(0), _gridY(0), _gridH(0), _hotbarY(0),
	_scroll(0), _pressed(false), _dragging(false), _pressX(0), _pressY(0), _pressScroll(0),
	bDone(3, "完成"), bCraft(1, "合成"), bArmor(4, "盔甲")
{
}

void IngameBlockSelectionScreen::init()
{
	_creative = minecraft->isCreativeMode();
	// 兜底：无论从哪条路径切换模式，打开时都保证清单与模式一致
	minecraft->player->inventory->setCreative(_creative);
	buttons.push_back(&bDone);
	if (!_creative) {
		buttons.push_back(&bCraft);
		buttons.push_back(&bArmor);
	}
	rebuild();
}

void IngameBlockSelectionScreen::setupPositions()
{
	_cols = (width - 16) / CELL;
	if (_cols > 12) _cols = 12;
	if (_cols < 1) _cols = 1;
	_gridX = (width - _cols * CELL) / 2;
	_gridY = _creative ? 42 : 22;
	_hotbarY = height - 25 - CELL - 4;
	_gridH = _hotbarY - 5 - _gridY;
	if (_gridH < CELL) _gridH = CELL;

	bDone.height = bCraft.height = bArmor.height = 20;
	bDone.y = bCraft.y = bArmor.y = height - 23;
	if (_creative) {
		bDone.width = 160;
		bDone.x = width / 2 - 80;
	} else {
		bCraft.width = bArmor.width = bDone.width = 70;
		bCraft.x = width / 2 - 109;
		bArmor.x = width / 2 - 35;
		bDone.x = width / 2 + 39;
	}
	clampScroll();
}

void IngameBlockSelectionScreen::rebuild()
{
	Inventory* inventory = minecraft->player->inventory;
	_slots.clear();
	for (int i = Inventory::MAX_SELECTION_SIZE; i < inventory->getContainerSize(); ++i) {
		const ItemInstance* item = inventory->getItem(i);
		if (_creative) {
			if (!item || !item->getItem()) continue;
			const int category = item->getItem()->category;
			if (_tab != 0 && (category < 0 || !(category & TabMask[_tab]))) continue;
		}
		_slots.push_back(i);       // 生存模式保留空格子
	}
}

void IngameBlockSelectionScreen::removed()
{
	minecraft->gui.inventoryUpdated();
}

void IngameBlockSelectionScreen::clampScroll()
{
	const int rows = ((int)_slots.size() + _cols - 1) / _cols;
	const float max = (float)(rows * CELL - _gridH);
	if (_scroll > max) _scroll = max;
	if (_scroll < 0) _scroll = 0;
}

int IngameBlockSelectionScreen::hotbarSlots()
{
	// 触屏快捷栏最后一格是“...”按钮
	int n = minecraft->gui.getNumSlots() - (minecraft->useTouchscreen() ? 1 : 0);
	return n > Inventory::MAX_SELECTION_SIZE ? Inventory::MAX_SELECTION_SIZE : n;
}

int IngameBlockSelectionScreen::cellAt(int x, int y) const
{
	if (x < _gridX || x >= _gridX + _cols * CELL || y < _gridY || y >= _gridY + _gridH) return -1;
	const int index = (int)((y - _gridY + _scroll) / CELL) * _cols + (x - _gridX) / CELL;
	return index >= 0 && index < (int)_slots.size() ? index : -1;
}

int IngameBlockSelectionScreen::hotbarAt(int x, int y)
{
	const int n = hotbarSlots();
	const int left = width / 2 - n * CELL / 2;
	if (y < _hotbarY || y >= _hotbarY + CELL || x < left || x >= left + n * CELL) return -1;
	return (x - left) / CELL;
}

void IngameBlockSelectionScreen::updateDrag()
{
	if (!_pressed) return;
	int x = Mouse::getX(), y = Mouse::getY();
	toGUICoordinate(x, y);
	if (!_dragging && std::abs(y - _pressY) > 6 && _pressY >= _gridY && _pressY < _gridY + _gridH)
		_dragging = true;
	if (_dragging) {
		_scroll = _pressScroll + (_pressY - y);
		clampScroll();
	}
}

void IngameBlockSelectionScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (buttonNum != MouseAction::ACTION_LEFT) return;
	_pressed = true;
	_dragging = false;
	_pressX = x; _pressY = y; _pressScroll = _scroll;
	Screen::mouseClicked(x, y, buttonNum);
}

void IngameBlockSelectionScreen::mouseReleased(int x, int y, int buttonNum)
{
	if (buttonNum != MouseAction::ACTION_LEFT) return;
	updateDrag();
	const bool wasTap = _pressed && !_dragging;
	_pressed = _dragging = false;

	if (wasTap) {
		Inventory* inventory = minecraft->player->inventory;
		// 分类标签
		if (_creative && y >= 18 && y < 38) {
			const int tw = (width - 16) / TABS > 60 ? 60 : (width - 16) / TABS;
			const int rel = x - (width / 2 - tw * TABS / 2);
			if (rel >= 0 && rel < tw * TABS) {
				minecraft->soundEngine->playUI("random.click", 1, 1);
				_tab = rel / tw;
				_scroll = 0;
				rebuild();
				return;
			}
		}
		const int hot = hotbarAt(x, y);
		if (hot >= 0) {
			inventory->selectSlot(hot);
			minecraft->soundEngine->playUI("random.click", 1, 1);
			return;
		}
		const int cell = cellAt(x, y);
		if (cell >= 0 && cell == cellAt(_pressX, _pressY) && inventory->getItem(_slots[cell])) {
			// 放进当前选中的快捷栏格
			if (inventory->selected >= hotbarSlots()) inventory->selectSlot(0);
			inventory->moveToSelectionSlot(inventory->selected, _slots[cell], true);
			minecraft->gui.flashSlot(inventory->selected);
			minecraft->soundEngine->playUI("random.pop2", 1.0f, 0.3f);
			return;
		}
	}
	// 注意：Screen 的按钮处理可能关闭本界面，必须放在最后
	Screen::mouseReleased(x, y, buttonNum);
}

void IngameBlockSelectionScreen::mouseWheel(int, int dy, int, int)
{
	_scroll -= dy * CELL;
	clampScroll();
}

void IngameBlockSelectionScreen::buttonClicked(Button* button)
{
	if (button->id == bDone.id) minecraft->setScreen(NULL);
	else if (button->id == bCraft.id) minecraft->setScreen(new WorkbenchScreen(Recipe::SIZE_2X2));
	else if (button->id == bArmor.id) minecraft->setScreen(new ArmorScreen());
}

// 凹陷格子 + 图标
void IngameBlockSelectionScreen::drawSlot(int x, int y, const ItemInstance* item, bool highlight)
{
	const int s = CELL - 2;
	fill(x + 1, y + 1, x + 1 + s, y + 1 + s, highlight ? 0xffffffff : 0xff8b8b8b);   // 右下亮边
	fill(x + 1, y + 1, x + s, y + s, highlight ? 0xffffffff : 0xff101010);          // 左上暗边
	fill(x + 2, y + 2, x + s, y + s, highlight ? 0xff6a6a6a : 0xff3a3a3a);
	if (!item) return;
	glEnable2(GL_TEXTURE_2D);
	glEnable2(GL_BLEND);
	glColor4f2(1, 1, 1, 1);
	ItemRenderer::renderGuiItem(NULL, minecraft->textures, item, (float)(x + 3), (float)(y + 3), 16, 16, false);
}

void IngameBlockSelectionScreen::render(int xm, int ym, float a)
{
	updateDrag();
	renderBackground();
	Inventory* inventory = minecraft->player->inventory;
	Font* f = minecraft->font;

	glDisable2(GL_DEPTH_TEST);
	drawCenteredString(f, _creative ? "创造模式物品栏" : "物品栏", width / 2, 6, 0xffffffff);
	if (_creative) {
		const int tw = (width - 16) / TABS > 60 ? 60 : (width - 16) / TABS;
		for (int t = 0; t < TABS; ++t) {
			TButton tab(0, width / 2 - tw * TABS / 2 + t * tw + 1, 18, tw - 2, 20, TabNames[t]);
			tab.selected = t == _tab;
			tab.render(minecraft, -1, -1);
		}
	}

	fill(0, _gridY - 2, width, _gridY + _gridH + 2, 0x80000000);
	const float scale = minecraft->height / (float)height;
	glEnable(GL_SCISSOR_TEST);
	glScissor(0, (int)((height - _gridY - _gridH) * scale), minecraft->width, (int)(_gridH * scale));
	const ItemInstance* selected = inventory->getSelected();
	for (int i = 0; i < (int)_slots.size(); ++i) {
		const int x = _gridX + (i % _cols) * CELL;
		const int y = _gridY + (i / _cols) * CELL - (int)_scroll;
		if (y + CELL <= _gridY || y >= _gridY + _gridH) continue;
		const ItemInstance* item = inventory->getItem(_slots[i]);
		drawSlot(x, y, item, item && item == selected);
		if (item && !_creative && item->count > 1) {
			char buf[16] = { 0 };
			Gui::itemCountItoa(buf, item->count);
			drawString(f, buf, x + CELL - 3 - f->width(buf), y + CELL - 11, 0xffffffff);
		}
	}
	glDisable(GL_SCISSOR_TEST);

	const int n = hotbarSlots();
	const int left = width / 2 - n * CELL / 2;
	for (int i = 0; i < n; ++i)
		drawSlot(left + i * CELL, _hotbarY, inventory->getLinked(i), i == inventory->selected);

	// 耐久条
	Tesselator& t = Tesselator::instance;
	glDisable2(GL_TEXTURE_2D);
	t.beginOverride();
	for (int i = 0; i < n; ++i) {
		const ItemInstance* item = inventory->getLinked(i);
		if (item && item->isDamaged())
			ItemRenderer::renderGuiItemDecorations(item, (float)(left + i * CELL + 3), (float)(_hotbarY + 3));
	}
	t.endOverrideAndDraw();
	glEnable2(GL_TEXTURE_2D);

	Screen::render(xm, ym, a);
	glEnable2(GL_DEPTH_TEST);
}

}
