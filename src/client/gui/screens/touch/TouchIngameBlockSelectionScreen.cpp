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
#include <algorithm>
#include "../../../../world/item/WeaponItem.h"
#include "../../../../world/item/ArmorItem.h"
#include "../../../../world/level/tile/Tile.h"

namespace Touch {

// 分组：0 建筑 1 装饰 2 红石 3 工具 4 战斗 5 食物 6 材料（标签 0 = 全部）
static const char* TabNames[8] = { "全部物品", "建筑方块", "装饰方块", "红石", "工具", "战斗用品", "食物", "材料" };

static int groupOf(const ItemInstance* instance) {
	Item* item = instance->getItem();
	const int id = instance->id;
	if (item == Item::redstoneDust || (Tile::redstoneTorch && id == Tile::redstoneTorch->id) || (Tile::tnt && id == Tile::tnt->id))
		return 2;
	const int category = item->category;
	if (id < 256) {
		if (category > 0 && (category & ItemCategory::Mechanisms)) return 2;
		if (category > 0 && (category & ItemCategory::Decorations)) return 1;
		return 0;
	}
	if (item->isFood()) return 5;
	if (dynamic_cast<WeaponItem*>(item) || dynamic_cast<ArmorItem*>(item) || item == Item::bow || item == Item::arrow)
		return 4;
	if (item->getMaxDamage() > 0) return 3;
	if (category > 0 && (category & (ItemCategory::Decorations | ItemCategory::Structures))) return 1;
	return 6;
}

// 每个标签页用一个代表物品当图标
static int tabIconId(int tab) {
	switch (tab) {
		case 1: return Tile::redBrick->id;
		case 2: return Tile::flower->id;
		case 3: return Item::redstoneDust->id;
		case 4: return Item::hoe_iron->id;
		case 5: return Item::sword_iron->id;
		case 6: return Item::apple->id;
		case 7: return Item::goldIngot->id;
		default: return Item::compass ? Item::compass->id : Tile::grass->id;
	}
}

IngameBlockSelectionScreen::IngameBlockSelectionScreen()
:	_tab(0), _creative(false), _cols(9), _gridX(0), _gridY(0), _gridH(0), _hotbarY(0),
	_px(0), _py(0), _pw(0), _ph(0),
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
	_cols = 9;
	_pw = _cols * CELL + 22;                     // 右侧留给滚动条
	_px = (width - _pw) / 2;
	_py = _creative ? 23 : 4;
	_ph = height - _py - 3;
	const int maxH = _creative ? 160 : 150;
	if (_ph > maxH) { _py += (_ph - maxH) / 2; _ph = maxH; }
	_gridX = _px + 7;
	_gridY = _py + 16;
	_hotbarY = _py + _ph - CELL - 6;
	_gridH = (_hotbarY - 4 - _gridY) / CELL * CELL;   // 整数行
	if (_gridH < CELL) _gridH = CELL;

	// 按钮放在面板右侧
	const int side = width - (_px + _pw);
	const int bw = side - 6 > 60 ? 60 : side - 6;
	bDone.width = bCraft.width = bArmor.width = bw;
	bDone.height = bCraft.height = bArmor.height = 20;
	bDone.x = bCraft.x = bArmor.x = _px + _pw + 3;
	bDone.y = _py + _ph - 20;
	bCraft.y = _py;
	bArmor.y = _py + 24;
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
			if (_tab != 0 && groupOf(item) != _tab - 1) continue;
		}
		_slots.push_back(i);       // 生存模式保留空格子
	}
	if (_creative) {
		// 按 分组 -> ID -> 附加值 排序（只排显示顺序，不动物品栏数据）
		std::stable_sort(_slots.begin(), _slots.end(), [inventory](int a, int b) {
			const ItemInstance* x = inventory->getItem(a);
			const ItemInstance* y = inventory->getItem(b);
			const int gx = groupOf(x), gy = groupOf(y);
			if (gx != gy) return gx < gy;
			if (x->id != y->id) return x->id < y->id;
			return x->getAuxValue() < y->getAuxValue();
		});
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
		if (_creative && y >= _py - 20 && y < _py) {
			const int tw = TAB_W;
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

// 原版灰色面板：黑描边，左上白、右下深灰
void IngameBlockSelectionScreen::drawPanel(int x, int y, int w, int h)
{
	fill(x + 1, y, x + w - 1, y + h, 0xff000000);
	fill(x, y + 1, x + w, y + h - 1, 0xff000000);
	fill(x + 1, y + 1, x + w - 1, y + h - 1, 0xff555555);
	fill(x + 1, y + 1, x + w - 3, y + h - 3, 0xffffffff);
	fill(x + 3, y + 3, x + w - 1, y + h - 1, 0xff555555);
	fill(x + 3, y + 3, x + w - 3, y + h - 3, 0xffc6c6c6);
}

void IngameBlockSelectionScreen::drawIcon(const ItemInstance* item, int x, int y)
{
	glEnable2(GL_TEXTURE_2D);
	glEnable2(GL_BLEND);
	glColor4f2(1, 1, 1, 1);
	ItemRenderer::renderGuiItem(NULL, minecraft->textures, item, (float)x, (float)y, 16, 16, false);
}

// 原版物品格
void IngameBlockSelectionScreen::drawSlot(int x, int y, const ItemInstance* item, bool highlight)
{
	fill(x, y, x + 18, y + 18, 0xffffffff);
	fill(x, y, x + 17, y + 17, 0xff373737);
	fill(x + 1, y + 1, x + 17, y + 17, 0xff8b8b8b);
	if (item) drawIcon(item, x + 1, y + 1);
	if (highlight) {
		fill(x, y, x + 18, y + 1, 0xffffffff);
		fill(x, y + 17, x + 18, y + 18, 0xffffffff);
		fill(x, y + 1, x + 1, y + 17, 0xffffffff);
		fill(x + 17, y + 1, x + 18, y + 17, 0xffffffff);
	}
}

void IngameBlockSelectionScreen::render(int xm, int ym, float a)
{
	updateDrag();
	renderBackground();
	Inventory* inventory = minecraft->player->inventory;
	Font* f = minecraft->font;
	glDisable2(GL_DEPTH_TEST);

	const int tabX = width / 2 - TAB_W * TABS / 2;
	if (_creative)                                   // 未选中的标签在面板后面
		for (int t = 0; t < TABS; ++t)
			if (t != _tab) {
				drawPanel(tabX + t * TAB_W, _py - 19, TAB_W, 22);
				fill(tabX + t * TAB_W + 3, _py - 16, tabX + t * TAB_W + TAB_W - 3, _py, 0xff9a9a9a);
			}
	drawPanel(_px, _py, _pw, _ph);
	if (_creative) {
		const int sx = tabX + _tab * TAB_W;          // 选中的标签与面板连成一体
		drawPanel(sx, _py - 22, TAB_W, 27);
		fill(sx + 3, _py, sx + TAB_W - 3, _py + 5, 0xffc6c6c6);
		for (int t = 0; t < TABS; ++t) {
			ItemInstance icon(tabIconId(t), 1, 0);
			drawIcon(&icon, tabX + t * TAB_W + 3, _py - (t == _tab ? 19 : 17));
		}
	}
	glEnable2(GL_TEXTURE_2D);
	f->draw(_creative ? TabNames[_tab] : "物品栏", (float)(_px + 8), (float)(_py + 6), 0xff404040);

	const float scale = minecraft->height / (float)height;
	glEnable(GL_SCISSOR_TEST);
	glScissor(0, (int)((height - _gridY - _gridH) * scale), minecraft->width, (int)(_gridH * scale));
	const ItemInstance* selected = inventory->getSelected();
	const int first = (int)_scroll / CELL * _cols;
	const int cells = (_gridH / CELL + 2) * _cols;
	for (int i = first; i < first + cells; ++i) {
		const int x = _gridX + (i % _cols) * CELL;
		const int y = _gridY + (i / _cols) * CELL - (int)_scroll;
		const ItemInstance* item = i < (int)_slots.size() ? inventory->getItem(_slots[i]) : NULL;
		drawSlot(x, y, item, item && item == selected);
		if (item && !_creative && item->count > 1) {
			char buf[16] = { 0 };
			Gui::itemCountItoa(buf, item->count);
			glEnable2(GL_TEXTURE_2D);
			drawString(f, buf, x + 17 - f->width(buf), y + 9, 0xffffffff);
		}
	}
	glDisable(GL_SCISSOR_TEST);

	// 滚动条
	const int rows = ((int)_slots.size() + _cols - 1) / _cols;
	const int bar = _gridX + _cols * CELL + 2;
	fill(bar, _gridY, bar + 8, _gridY + _gridH, 0xff8b8b8b);
	const int max = rows * CELL - _gridH;
	const int knob = _gridY + (max > 0 ? (int)(_scroll / max * (_gridH - 12)) : 0);
	fill(bar, knob, bar + 8, knob + 12, max > 0 ? 0xffe8e8e8 : 0xffa8a8a8);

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
			ItemRenderer::renderGuiItemDecorations(item, (float)(left + i * CELL + 1), (float)(_hotbarY + 1));
	}
	t.endOverrideAndDraw();
	glEnable2(GL_TEXTURE_2D);

	Screen::render(xm, ym, a);
	glEnable2(GL_DEPTH_TEST);
}

}
