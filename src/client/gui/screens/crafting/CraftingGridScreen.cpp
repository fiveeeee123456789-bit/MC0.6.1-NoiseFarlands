#include "CraftingGridScreen.h"
#include "../ArmorSlots.h"
#include "../../../renderer/Textures.h"
#include "../../Font.h"
#include "../../Gui.h"
#include "../../../Minecraft.h"
#include "../../../player/LocalPlayer.h"
#include "../../../renderer/gles.h"
#include "../../../renderer/entity/ItemRenderer.h"
#include "../../../sound/SoundEngine.h"
#include "../../../../world/entity/player/Inventory.h"
#include "../../../../world/item/Item.h"
#include "../../../../world/item/ItemInstance.h"
#include "../../../../world/item/crafting/CraftingLogic.h"
#include "../../../../platform/input/Mouse.h"

CraftingGridScreen::CraftingGridScreen(int size)
:	_size(size >= 3 ? 3 : 2), _cursor(NULL), _match(NULL), _bookPage(0), _bookOpen(false),
	_hotbar(9), _mainCount(27), _cols(9),
	_px(0), _py(0), _pw(0), _ph(0), _gridX(0), _gridY(0), _resultX(0), _resultY(0), _mainX(0), _mainY(0), _hotY(0), _bookX(0),
	_pressed(false), _long(false), _holdTicks(0), _sinceTap(100), _lastTap(-1), _pressX(0), _pressY(0),
	bDone(1, "完成"), bBook(2, "配方书"), bPrev(3, "<"), bNext(4, ">")
{
	for (int i = 0; i < 9; ++i) _grid[i] = NULL;
}

CraftingGridScreen::~CraftingGridScreen()
{
	for (int i = 0; i < 9; ++i) delete _grid[i];
	delete _cursor;
}

void CraftingGridScreen::init()
{
	_hotbar = minecraft->gui.getNumSlots() - (minecraft->useTouchscreen() ? 1 : 0);
	if (_hotbar > Inventory::MAX_SELECTION_SIZE) _hotbar = Inventory::MAX_SELECTION_SIZE;
	minecraft->player->inventory->prepareHotbar(_hotbar);
	_mainCount = 36 - _hotbar;
	_cols = (_mainCount + 2) / 3;          // 背包固定三行

	buttons.push_back(&bDone);
	buttons.push_back(&bBook);
	buttons.push_back(&bPrev);
	buttons.push_back(&bNext);
	refreshBook();
}

void CraftingGridScreen::setupPositions()
{
	_pw = _cols * CELL + 14;
	// 背包界面带盔甲格：高度够就竖排一列（像原版），否则排成 2x2
	_armorColumn = _size == 2 && height >= 14 + 4 * CELL + 6 + 4 * CELL + 11;
	const int top = 14 + (_armorColumn ? 4 * CELL : _size * CELL) + 6;
	_ph = top + 3 * CELL + 4 + CELL + 7;
	const int bookW = BOOK_COLS * CELL + 10;
	// 打开配方书时面板右移，给它腾位置
	_px = (width - _pw) / 2;
	if (_bookOpen && _px < bookW + 2) _px = bookW + 2;
	_py = (height - _ph) / 2;
	if (_py < 0) _py = 0;
	_bookX = _px - bookW;
	if (_bookX < 0) _bookX = 0;

	_gridX = _px + _pw / 2 - (_size * CELL + 24 + CELL + 4) / 2;
	if (_size == 2) _gridX += _armorColumn ? 10 : 20;
	_gridY = _py + 14;
	_resultX = _gridX + _size * CELL + 24;
	_resultY = _gridY + (_size * CELL - CELL) / 2;
	_mainX = _px + 7;
	_mainY = _py + top;
	_hotY = _mainY + 3 * CELL + 4;

	const int side = width - (_px + _pw) - 6;
	const int bw = side > 56 ? 56 : side;
	bDone.width = bBook.width = bw;
	bDone.height = bBook.height = 20;
	bDone.x = bBook.x = _px + _pw + 3;
	bBook.y = _py;
	bDone.y = _py + _ph - 20;

	bPrev.width = bNext.width = 24;
	bPrev.height = bNext.height = 18;
	bPrev.x = _bookX + 4;
	bNext.x = _bookX + bookW - 30;
	bPrev.y = bNext.y = _py + _ph - 22;
	bPrev.visible = bNext.visible = _bookOpen;
}

// ---------------- 逻辑 ----------------
void CraftingGridScreen::armorPos(int i, int& x, int& y) const
{
	x = _px + 7 + (_armorColumn ? 0 : (i / 2) * CELL);
	y = _py + 14 + (_armorColumn ? i : i % 2) * CELL;
}

int CraftingGridScreen::inventorySlot(int cell) const
{
	// 背包三行在前（快捷栏之后的格子），快捷栏在最后一行
	if (cell < _mainCount) return Inventory::MAX_SELECTION_SIZE + _hotbar + cell;
	return Inventory::MAX_SELECTION_SIZE + (cell - _mainCount);
}

void CraftingGridScreen::updateResult()
{
	_match = CraftingLogic::match(Recipes::getInstance()->getRecipes(), _grid, _size);
}

bool CraftingGridScreen::takeResult(bool toInventory)
{
	if (!_match) return false;
	const ItemInstance result = _match->getResultItem();
	if (toInventory) {
		ItemInstance copy(result);
		if (copy.getAuxValue() < 0) copy.setAuxValue(0);
		minecraft->player->inventory->add(&copy);
		if (copy.count == result.count) return false;          // 背包满了
		if (copy.count > 0) minecraft->player->drop(&copy, false);
	} else if (!_cursor) {
		_cursor = new ItemInstance(result);
		if (_cursor->getAuxValue() < 0) _cursor->setAuxValue(0);
	} else {
		if (!Inventory::sameItem(_cursor, &result) || _cursor->count + result.count > _cursor->getMaxStackSize())
			return false;
		_cursor->count += result.count;
	}
	for (int i = 0; i < _size * _size; ++i) {
		if (!_grid[i]) continue;
		Item* remaining = _grid[i]->getItem()->getCraftingRemainingItem();
		if (--_grid[i]->count <= 0) {
			delete _grid[i];
			_grid[i] = remaining ? new ItemInstance(remaining) : NULL;
		}
	}
	updateResult();
	return true;
}

void CraftingGridScreen::giveBack(ItemInstance*& item)
{
	if (!item) return;
	minecraft->player->inventory->add(item);
	if (item->count > 0) minecraft->player->drop(item, false);
	else delete item;
	item = NULL;
}

void CraftingGridScreen::returnGrid()
{
	for (int i = 0; i < 9; ++i) giveBack(_grid[i]);
	_match = NULL;
}

void CraftingGridScreen::removed()
{
	returnGrid();
	giveBack(_cursor);
	minecraft->gui.inventoryUpdated();
}

static bool ingredientFits(const ItemInstance& want, const ItemInstance* have)
{
	return have && have->id == want.id
		&& (want.getAuxValue() == Recipe::ANY_AUX_VALUE || want.getAuxValue() == have->getAuxValue());
}

// 背包（含网格里已有的）是否凑得齐一份
bool CraftingGridScreen::craftable(Recipe* recipe)
{
	ItemInstance layout[9];
	if (!recipe->getLayout(_size, layout)) return false;
	Inventory* inventory = minecraft->player->inventory;
	std::vector<const ItemInstance*> pool;
	std::vector<int> left;
	for (int i = Inventory::MAX_SELECTION_SIZE; i < inventory->getContainerSize(); ++i)
		if (const ItemInstance* item = inventory->getItem(i)) { pool.push_back(item); left.push_back(item->count); }
	for (int i = 0; i < _size * _size; ++i)
		if (_grid[i]) { pool.push_back(_grid[i]); left.push_back(_grid[i]->count); }

	for (int i = 0; i < _size * _size; ++i) {
		if (layout[i].isNull()) continue;
		size_t k = 0;
		while (k < pool.size() && !(left[k] > 0 && ingredientFits(layout[i], pool[k]))) ++k;
		if (k == pool.size()) return false;
		--left[k];
	}
	return true;
}

void CraftingGridScreen::refreshBook()
{
	_book.clear();
	const RecipeList& all = Recipes::getInstance()->getRecipes();
	for (size_t i = 0; i < all.size(); ++i)
		if (craftable(all[i])) _book.push_back(all[i]);
	const int perPage = BOOK_COLS * ((_ph > 0 ? _ph - 40 : 100) / CELL);
	if (perPage > 0 && _bookPage * perPage >= (int)_book.size()) _bookPage = 0;
}

void CraftingGridScreen::fillFromBook(Recipe* recipe)
{
	ItemInstance layout[9];
	if (!craftable(recipe) || !recipe->getLayout(_size, layout)) return;
	returnGrid();
	Inventory* inventory = minecraft->player->inventory;
	for (int i = 0; i < _size * _size; ++i) {
		if (layout[i].isNull()) continue;
		for (int s = Inventory::MAX_SELECTION_SIZE; s < inventory->getContainerSize(); ++s) {
			ItemInstance* item = inventory->getItem(s);
			if (!ingredientFits(layout[i], item)) continue;
			// 从这一堆里取一个放进网格
			ItemInstance* held = NULL;
			inventory->clickSlot(s, held, false);
			Inventory::clickStack(_grid[i], held, true);
			if (held) inventory->clickSlot(s, held, false);
			break;
		}
	}
	updateResult();
}

// ---------------- 输入 ----------------
CraftingGridScreen::Hit CraftingGridScreen::hitTest(int x, int y)
{
	Hit hit = { NOWHERE, -1 };
	if (x >= _gridX && x < _gridX + _size * CELL && y >= _gridY && y < _gridY + _size * CELL) {
		hit.area = GRID;
		hit.index = (y - _gridY) / CELL * _size + (x - _gridX) / CELL;
	} else if (x >= _resultX - 3 && x < _resultX + CELL + 3 && y >= _resultY - 3 && y < _resultY + CELL + 3) {
		hit.area = RESULT;
		hit.index = 0;
	} else if (x >= _mainX && x < _mainX + _cols * CELL && y >= _mainY && y < _mainY + 3 * CELL) {
		const int cell = (y - _mainY) / CELL * _cols + (x - _mainX) / CELL;
		if (cell < _mainCount) { hit.area = INVENTORY; hit.index = cell; }
	} else if (y >= _hotY && y < _hotY + CELL) {
		const int left = _px + _pw / 2 - _hotbar * CELL / 2;
		if (x >= left && x < left + _hotbar * CELL) { hit.area = INVENTORY; hit.index = _mainCount + (x - left) / CELL; }
	}
	if (_size == 2)
		for (int i = 0; i < 4; ++i) {
			int ax, ay;
			armorPos(i, ax, ay);
			if (x >= ax && x < ax + CELL && y >= ay && y < ay + CELL) { hit.area = ARMOR; hit.index = i; }
		}
	if (hit.area == NOWHERE && _bookOpen && x >= _bookX + 5 && x < _bookX + 5 + BOOK_COLS * CELL && y >= _py + 14) {
		const int rows = (_ph - 40) / CELL;
		const int row = (y - _py - 14) / CELL;
		const int index = _bookPage * rows * BOOK_COLS + row * BOOK_COLS + (x - _bookX - 5) / CELL;
		if (row < rows && index < (int)_book.size()) { hit.area = BOOK; hit.index = index; }
	}
	return hit;
}

void CraftingGridScreen::activate(const Hit& hit, bool secondary, int x, int y)
{
	Inventory* inventory = minecraft->player->inventory;
	const int key = hit.area * 100 + hit.index;
	const bool doubleTap = !secondary && key == _lastTap && _sinceTap <= 6;
	_lastTap = key;
	_sinceTap = 0;

	switch (hit.area) {
		case GRID:
			Inventory::clickStack(_grid[hit.index], _cursor, secondary);
			updateResult();
			break;
		case RESULT:
			if (doubleTap || secondary) {
				// 连续合成进背包（相当于 Shift 点击）
				Recipe* recipe = _match;
				for (int i = 0; i < 64 && recipe && _match == recipe; ++i)
					if (!takeResult(true)) break;
			} else if (!takeResult(false)) return;
			break;
		case ARMOR:
			clickArmorSlot(minecraft->player, hit.index, _cursor);
			break;
		case INVENTORY: {
			const int slot = inventorySlot(hit.index);
			// 双击盔甲：直接穿上
			if (doubleTap && _cursor && !inventory->getItem(slot) && ItemInstance::isArmorItem(_cursor)) {
				const int part = ((const ArmorItem*)_cursor->getItem())->slot;
				if (!minecraft->player->getArmor(part)) {
					clickArmorSlot(minecraft->player, part, _cursor);
					break;
				}
			}
			if (doubleTap && _cursor && !inventory->getItem(slot)) {
				inventory->clickSlot(slot, _cursor, false);
				inventory->quickMove(slot);
				_lastTap = -1;
			} else {
				inventory->clickSlot(slot, _cursor, secondary);
			}
			break;
		}
		case BOOK:
			fillFromBook(_book[hit.index]);
			break;
		default:
			// 面板外点击：丢掉手上的物品
			if (_cursor && (x < _px || x >= _px + _pw || y < _py || y >= _py + _ph)) {
				minecraft->player->drop(_cursor, false);
				delete _cursor;
				_cursor = NULL;
			}
			return;
	}
	minecraft->soundEngine->playUI("random.pop2", 1.0f, 0.3f);
	refreshBook();
}

void CraftingGridScreen::tick()
{
	++_sinceTap;
	if (!_pressed || _long) return;
	if (++_holdTicks >= 8) {                  // 长按 = 右键
		const Hit hit = hitTest(_pressX, _pressY);
		if (hit.area != NOWHERE) {
			_long = true;
			activate(hit, true, _pressX, _pressY);
		}
	}
}

void CraftingGridScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_RIGHT) { activate(hitTest(x, y), true, x, y); return; }
	if (buttonNum != MouseAction::ACTION_LEFT) return;
	_pressed = true;
	_long = false;
	_holdTicks = 0;
	_pressX = x;
	_pressY = y;
	Screen::mouseClicked(x, y, buttonNum);
}

void CraftingGridScreen::mouseReleased(int x, int y, int buttonNum)
{
	if (buttonNum != MouseAction::ACTION_LEFT) return;
	const bool tap = _pressed && !_long;
	_pressed = false;
	if (_long) { _long = false; return; }
	if (tap) {
		const Hit hit = hitTest(x, y);
		const bool onSide = x >= bDone.x && x < bDone.x + bDone.width;
		const bool onPager = _bookOpen && y >= bPrev.y && x < _px;
		if (!onSide && !onPager) { activate(hit, false, x, y); return; }
	}
	// 按钮处理可能关闭本界面，放在最后
	Screen::mouseReleased(x, y, buttonNum);
}

void CraftingGridScreen::buttonClicked(Button* button)
{
	const int perPage = BOOK_COLS * ((_ph - 40) / CELL);
	if (button->id == bDone.id) minecraft->setScreen(NULL);
	else if (button->id == bBook.id) { _bookOpen = !_bookOpen; refreshBook(); setupPositions(); }
	else if (button->id == bPrev.id) { if (_bookPage > 0) --_bookPage; }
	else if (button->id == bNext.id) { if ((_bookPage + 1) * perPage < (int)_book.size()) ++_bookPage; }
}

// ---------------- 绘制 ----------------
void CraftingGridScreen::drawStack(const ItemInstance* item, int x, int y)
{
	ItemInstance shown(*item);
	if (shown.getAuxValue() < 0) shown.setAuxValue(0);
	glEnable2(GL_TEXTURE_2D);
	glEnable2(GL_BLEND);
	glColor4f2(1, 1, 1, 1);
	ItemRenderer::renderGuiItem(NULL, minecraft->textures, &shown, (float)x, (float)y, 16, 16, false);
	if (item->count > 1) {
		char buf[16] = { 0 };
		Gui::itemCountItoa(buf, item->count);
		glEnable2(GL_TEXTURE_2D);
		drawString(minecraft->font, buf, x + 16 - minecraft->font->width(buf), y + 8, 0xffffffff);
	}
}

void CraftingGridScreen::drawSlot(int x, int y, const ItemInstance* item, bool faded)
{
	fill(x, y, x + 18, y + 18, 0xffffffff);
	fill(x, y, x + 17, y + 17, 0xff373737);
	fill(x + 1, y + 1, x + 17, y + 17, faded ? 0xffa0a0a0 : 0xff8b8b8b);
	if (item) drawStack(item, x + 1, y + 1);
}

void CraftingGridScreen::render(int xm, int ym, float a)
{
	renderBackground();
	Inventory* inventory = minecraft->player->inventory;
	Font* f = minecraft->font;
	glDisable2(GL_DEPTH_TEST);

	auto drawPanel = [this](int x, int y, int w, int h) {
		fill(x, y, x + w, y + h, 0xff000000);
		fill(x + 1, y + 1, x + w - 1, y + h - 1, 0xffffffff);
		fill(x + 3, y + 3, x + w - 1, y + h - 1, 0xff555555);
		fill(x + 3, y + 3, x + w - 3, y + h - 3, 0xffc6c6c6);
	};
	drawPanel(_px, _py, _pw, _ph);
	glEnable2(GL_TEXTURE_2D);
	f->draw(_size == 3 ? "工作台" : "物品栏", (float)(_px + 7), (float)(_py + 4), 0xff404040);

	for (int i = 0; i < _size * _size; ++i)
		drawSlot(_gridX + (i % _size) * CELL, _gridY + (i / _size) * CELL, _grid[i]);
	// 箭头
	const int ax = _gridX + _size * CELL + 4, ay = _resultY + 9;
	fill(ax, ay - 2, ax + 10, ay + 2, 0xff555555);
	for (int i = 0; i < 6; ++i) fill(ax + 10 + i, ay - 6 + i, ax + 11 + i, ay + 6 - i, 0xff555555);
	ItemInstance result;
	if (_match) result = _match->getResultItem();
	drawSlot(_resultX, _resultY, _match ? &result : NULL);

	if (_size == 2)
		for (int i = 0; i < 4; ++i) {
			int sx, sy;
			armorPos(i, sx, sy);
			const ItemInstance* worn = minecraft->player->getArmor(i);
			drawSlot(sx, sy, worn);
			if (!worn) {             // 空格画部位轮廓
				glEnable2(GL_TEXTURE_2D);
				minecraft->textures->loadAndBindTexture("gui/items.png");
				glColor4f2(1, 1, 1, 1);
				blit(sx + 1, sy + 1, 15 * 16, i * 16, 16, 16, 16, 16);
			}
		}

	for (int i = 0; i < _mainCount; ++i)
		drawSlot(_mainX + (i % _cols) * CELL, _mainY + (i / _cols) * CELL, inventory->getItem(inventorySlot(i)));
	const int left = _px + _pw / 2 - _hotbar * CELL / 2;
	for (int i = 0; i < _hotbar; ++i)
		drawSlot(left + i * CELL, _hotY, inventory->getItem(inventorySlot(_mainCount + i)));

	if (_bookOpen) {
		const int bookW = BOOK_COLS * CELL + 10;
		drawPanel(_bookX, _py, bookW, _ph);
		glEnable2(GL_TEXTURE_2D);
		f->draw("配方书", (float)(_bookX + 6), (float)(_py + 4), 0xff404040);
		const int rows = (_ph - 40) / CELL;
		for (int i = 0; i < rows * BOOK_COLS; ++i) {
			const int index = _bookPage * rows * BOOK_COLS + i;
			ItemInstance item;
			if (index < (int)_book.size()) item = _book[index]->getResultItem();
			drawSlot(_bookX + 5 + (i % BOOK_COLS) * CELL, _py + 14 + (i / BOOK_COLS) * CELL,
			         index < (int)_book.size() ? &item : NULL, true);
		}
	}

	Screen::render(xm, ym, a);

	if (_cursor) {
		int mx = Mouse::getX(), my = Mouse::getY();
		toGUICoordinate(mx, my);
		drawStack(_cursor, mx - 8, my - 8);
	} else if (_match) {
		glEnable2(GL_TEXTURE_2D);
		drawCenteredString(f, result.getName(), _px + _pw / 2, _py + 4, 0xffffff80);
	}
	glEnable2(GL_DEPTH_TEST);
}
