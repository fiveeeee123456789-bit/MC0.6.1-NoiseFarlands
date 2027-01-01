#include "TouchscreenInput.h"
#include "../../../Options.h"
#include "../../../../platform/input/Multitouch.h"
#include "../../../gui/Gui.h"
#include "../../../renderer/Tesselator.h"
#include "../../../../world/entity/player/Player.h"
#include "../../../Minecraft.h"
#include "../../../renderer/Textures.h"
#include "../../../sound/SoundEngine.h"
#include "client/gui/screens/ScreenChooser.h"
#include <cmath>

static bool g_touchLayoutEditMode = false;
void TouchscreenInput_TestFps::setLayoutEditMode(bool enabled) { g_touchLayoutEditMode = enabled; }
bool TouchscreenInput_TestFps::isLayoutEditMode() { return g_touchLayoutEditMode; }

TouchscreenInput_TestFps::TouchscreenInput_TestFps(Minecraft* mc, Options* options)
:	_minecraft(mc), _options(options),
	_stickZone(0, 0, 0, 0), _jump(0, 0, 0, 0), _sneak(0, 0, 0, 0), _attack(0, 0, 0, 0), _use(0, 0, 0, 0), _chat(0, 0, 0, 0), _pause(0, 0, 0, 0),
	_size(1), _stickPointer(-1), _stickX(0), _stickY(0), _knobX(0), _knobY(0),
	_jumpHeld(false), _sneakHeld(false), _sneakToggle(false), _flying(false),
	_editPointer(-1), _editTarget(-1), _editLastX(0), _editLastY(0)
{
	for (int i = 0; i < 5; ++i) { _layoutOffsetX[i] = 0; _layoutOffsetY[i] = 0; }
}

static void place(RectangleArea& r, float x, float y, float w, float h) {
	r._x0 = x; r._y0 = y; r._x1 = x + w; r._y1 = y + h;
}

// 全部按屏幕像素计算
void TouchscreenInput_TestFps::layout() {
	const float w = (float)_minecraft->width, h = (float)_minecraft->height;
	float b = w * 0.095f;
	if (b > h * 0.19f) b = h * 0.19f;
	_size = b;
	const bool left = _options->getBooleanValue(OPTIONS_IS_LEFT_HANDED);

	// 固定摇杆：区域中心就是摇杆中心，区域外的触摸用来转视角
	const float zone = b * 1.35f;
	const float stickCx = left ? w - b * 1.75f : b * 1.75f;
	place(_stickZone, stickCx - zone, h - b * 1.75f - zone, zone * 2, zone * 2);
	// 2×2 操作区：两列之间留出间距，避免四个圆形按钮互相覆盖。
	place(_jump,  left ? b * 0.45f : w - b * 1.45f, h - b * 1.45f, b, b);
	place(_sneak, left ? b * 1.70f : w - b * 2.70f, h - b * 1.45f, b, b);
	place(_attack, left ? b * 0.45f : w - b * 2.70f, h - b * 2.70f, b, b);
	place(_use, left ? b * 1.70f : w - b * 1.45f, h - b * 2.70f, b, b);

	float s = 18.0f * Gui::GuiScale;
	place(_chat,  w / 2 - s - 4, 4, s, s);
	place(_pause, w / 2 + 4, 4, s, s);
	RectangleArea* movable[5] = { &_stickZone, &_jump, &_sneak, &_attack, &_use };
	for (int i = 0; i < 5; ++i) {
		movable[i]->_x0 += _layoutOffsetX[i]; movable[i]->_x1 += _layoutOffsetX[i];
		movable[i]->_y0 += _layoutOffsetY[i]; movable[i]->_y1 += _layoutOffsetY[i];
	}
}

bool TouchscreenInput_TestFps::isUiPointer(int p) {
	const int x = Multitouch::getDownX(p), y = Multitouch::getDownY(p);
	if (x < 0) return true;
	layout();
	const float fx = (float)x, fy = (float)y;
	if (_stickZone.isInside(fx, fy) || _jump.isInside(fx, fy) || _sneak.isInside(fx, fy) || _attack.isInside(fx, fy) || _use.isInside(fx, fy)
			|| _chat.isInside(fx, fy) || _pause.isInside(fx, fy))
		return true;
	return _minecraft->gui.getRectangleArea(0).isInside(fx, fy) || _minecraft->gui.isDebugButton(x, y);
}

bool TouchscreenInput_TestFps::isActionPointer(int p) {
	const int x = Multitouch::getDownX(p), y = Multitouch::getDownY(p);
	if (x < 0) return false;
	layout();
	return _attack.isInside((float)x, (float)y) || _use.isInside((float)x, (float)y);
}

void TouchscreenInput_TestFps::releaseAllKeys() {
	xa = ya = 0;
	jumping = sneaking = wantUp = wantDown = isChangingFlightHeight = wantSprint = false;
	_stickPointer = -1;
	_jumpHeld = _sneakHeld = false;
	_attack_.reset();
	_use_.reset();
}

void TouchscreenInput_TestFps::onConfigChanged(const Config& c) { layout(); }

void TouchscreenInput_TestFps::tick(Player* player) {
	layout();
	if (g_touchLayoutEditMode) {
		xa = ya = 0;
		jumping = sneaking = wantUp = wantDown = isChangingFlightHeight = wantSprint = false;
		_jumpHeld = _sneakHeld = false;
		_attack_.reset();
		_use_.reset();
		RectangleArea* movable[5] = { &_stickZone, &_jump, &_sneak, &_attack, &_use };
		const int* editIds = NULL;
		const int editCount = Multitouch::getActivePointerIds(&editIds);
		bool pointerStillDown = false;
		for (int i = 0; i < editCount; ++i) {
			const int pid = editIds[i];
			if (_editPointer == pid && Multitouch::isPointerDown(pid)) {
				const float px = (float)Multitouch::getX(pid), py = (float)Multitouch::getY(pid);
				_layoutOffsetX[_editTarget] += px - _editLastX;
				_layoutOffsetY[_editTarget] += py - _editLastY;
				_editLastX = px; _editLastY = py; pointerStillDown = true;
				break;
			}
		}
		if (_editPointer >= 0 && !pointerStillDown) { _editPointer = -1; _editTarget = -1; }
		if (_editPointer < 0) {
			for (int i = 0; i < editCount; ++i) {
				const int pid = editIds[i];
				if (!Multitouch::isPressed(pid)) continue;
				const float px = (float)Multitouch::getX(pid), py = (float)Multitouch::getY(pid);
				const int order[5] = { 1, 2, 3, 4, 0 };
				for (int n = 0; n < 5; ++n) {
					const int k = order[n];
					if (movable[k]->isInside(px, py)) {
						_editPointer = pid; _editTarget = k; _editLastX = px; _editLastY = py; break;
					}
				}
				if (_editPointer >= 0) break;
			}
		}
		return;
	}
	xa = ya = 0;
	wantSprint = false;
	_jumpHeld = _sneakHeld = false;
	bool attackDown = false, attackPressed = false, useDown = false, usePressed = false;
	_flying = player->abilities.flying;
	bool stickSeen = false;

	const int* ids;
	int count = Multitouch::getActivePointerIdsThisUpdate(&ids);
	for (int i = 0; i < count; ++i) {
		const int p = ids[i];
		const int dx = Multitouch::getDownX(p), dy = Multitouch::getDownY(p);
		if (dx < 0) continue;
		const float x = (float)Multitouch::getX(p), y = (float)Multitouch::getY(p);
		const bool down = Multitouch::isPointerDown(p);

		if (down && _stickZone.isInside((float)dx, (float)dy) && (_stickPointer == p || _stickPointer < 0)) {
			_stickPointer = p;
			stickSeen = true;
			_stickX = _stickZone.centerX();
			_stickY = _stickZone.centerY();
			const float radius = _size * 0.8f;
			float vx = (x - _stickX) / radius, vy = (y - _stickY) / radius;
			// 向上推过头 = 疾跑
			wantSprint = vy < -1.5f;
			float len = std::sqrt(vx * vx + vy * vy);
			if (len > 1) { vx /= len; vy /= len; }
			_knobX = _stickX + vx * radius;
			_knobY = _stickY + vy * radius;
			if (len > 0.15f) { xa = -vx; ya = -vy; }
		}
		if ((down || Multitouch::isPressed(p)) && _jump.isInside((float)dx, (float)dy))
			_jumpHeld = true;
		if (_attack.isInside((float)dx, (float)dy)) {
			attackDown |= down;
			attackPressed |= Multitouch::isPressed(p);
		}
		if (_use.isInside((float)dx, (float)dy)) {
			useDown |= down;
			usePressed |= Multitouch::isPressed(p);
		}
		if (_sneak.isInside((float)dx, (float)dy)) {
			if (down) _sneakHeld = true;
			if (Multitouch::isPressed(p) && !_flying) _sneakToggle = !_sneakToggle;
		}
		if (Multitouch::isReleased(p)) {
			const bool chat = _chat.isInside((float)dx, (float)dy) && _chat.isInside(x, y);
			const bool pause = _pause.isInside((float)dx, (float)dy) && _pause.isInside(x, y);
			if (chat || pause) {
				_minecraft->soundEngine->playUI("random.click", 1, 1);
				_minecraft->screenChooser.setScreen(chat ? SCREEN_CONSOLE : SCREEN_PAUSE);
				return;
			}
		}
	}
	if (!stickSeen) _stickPointer = -1;
	_attack_.update(attackDown, attackPressed);
	_use_.update(useDown, usePressed);

	jumping = _jumpHeld;   // 连点两下仍可切换飞行
	wantUp = _flying && _jumpHeld;
	wantDown = _flying && _sneakHeld;
	isChangingFlightHeight = wantUp || wantDown;
	if (_flying) _sneakToggle = false;
	sneaking = _sneakToggle;
	if (sneaking) { xa *= 0.3f; ya *= 0.3f; }
}

// ---- 绘制（GUI 坐标） ----
static void vert(Tesselator& t, float x, float y) { t.vertex(x * Gui::InvGuiScale, y * Gui::InvGuiScale, 0); }

static void circle(Tesselator& t, float cx, float cy, float r, int color) {
	t.colorABGR(color);
	for (int i = 0; i < 24; ++i) {
		const float a = i * 6.2831853f / 24, b = (i + 1) * 6.2831853f / 24;
		vert(t, cx, cy);
		vert(t, cx + std::cos(b) * r, cy + std::sin(b) * r);
		vert(t, cx + std::cos(a) * r, cy + std::sin(a) * r);
	}
}

// dir = -1 箭头朝上，1 朝下
static void arrow(Tesselator& t, float cx, float cy, float s, int dir) {
	t.colorABGR(0xe0ffffff);
	const float tip = cy + dir * s * 0.5f, base = cy - dir * s * 0.35f;
	vert(t, cx, tip);
	if (dir < 0) { vert(t, cx - s * 0.6f, base); vert(t, cx + s * 0.6f, base); }
	else         { vert(t, cx + s * 0.6f, base); vert(t, cx - s * 0.6f, base); }
}

static void quad(Tesselator& t, float x0, float y0, float x1, float y1) {
	vert(t, x0, y0); vert(t, x1, y0); vert(t, x1, y1);
	vert(t, x0, y0); vert(t, x1, y1); vert(t, x0, y1);
}

// 圆角矩形（按扇形铺满，半透明下不会重叠变深）
static void roundRect(Tesselator& t, float cx, float cy, float hw, float hh, float r, int color) {
	t.colorABGR(color);
	const float ox[4] = { hw - r, r - hw, r - hw, hw - r };
	const float oy[4] = { hh - r, hh - r, r - hh, r - hh };
	float px[20], py[20];
	for (int c = 0; c < 4; ++c)
		for (int i = 0; i < 5; ++i) {
			const float a = (c * 4 + i) * 1.5707963f / 4;
			px[c * 5 + i] = cx + ox[c] + std::cos(a) * r;
			py[c * 5 + i] = cy + oy[c] + std::sin(a) * r;
		}
	for (int i = 0; i < 20; ++i) {
		vert(t, cx, cy);
		vert(t, px[(i + 1) % 20], py[(i + 1) % 20]);
		vert(t, px[i], py[i]);
	}
}

// 鼠标图标按键：side = -1 高亮左键，1 高亮右键
static void mouseKey(Tesselator& t, const RectangleArea& r, float s, int side, bool held, int accent) {
	const float cx = (r._x0 + r._x1) * 0.5f, cy = (r._y0 + r._y1) * 0.5f;
	const float grow = held ? 0.94f : 1.0f;
	roundRect(t, cx, cy, s * 0.50f * grow, s * 0.50f * grow, s * 0.18f, held ? 0xc0ffffff : 0x70101010);
	const int line = held ? 0xff202020 : 0xf0ffffff;
	const int body = held ? 0x60000000 : 0x50ffffff;
	const float w = s * 0.21f * grow, h = s * 0.31f * grow;
	roundRect(t, cx, cy, w + s * 0.025f, h + s * 0.025f, w, line);                 // 描边
	roundRect(t, cx, cy, w, h, w * 0.92f, held ? 0xffe8e8e8 : 0xe0303030);         // 机身
	t.colorABGR(body);
	quad(t, cx - w * 0.85f, cy + h * 0.05f, cx + w * 0.85f, cy + h * 0.55f);
	// 高亮的按键
	const float x0 = side < 0 ? cx - w * 0.82f : cx + w * 0.08f;
	roundRect(t, x0 + w * 0.37f, cy - h * 0.45f, w * 0.37f, h * 0.36f, w * 0.28f, accent);
	t.colorABGR(line);
	quad(t, cx - s * 0.012f, cy - h, cx + s * 0.012f, cy - h * 0.02f);             // 中缝
	quad(t, cx - w, cy - h * 0.04f, cx + w, cy + h * 0.02f);                       // 按键分界
}

void TouchscreenInput_TestFps::render(float a) {
	if (_options->getBooleanValue(OPTIONS_HIDEGUI)) return;
	layout();
	Tesselator& t = Tesselator::instance;

	glDisable2(GL_ALPHA_TEST);
	glDisable2(GL_CULL_FACE);
	glDisable2(GL_TEXTURE_2D);
	glEnable2(GL_BLEND);
	glBlendFunc2(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	t.begin(GL_TRIANGLES);

	// 固定摇杆
	const bool held = _stickPointer >= 0;
	const float bx = _stickZone.centerX(), by = _stickZone.centerY();
	circle(t, bx, by, _size * 0.95f, 0x40000000);
	circle(t, bx, by, _size * 0.8f, 0x40000000);
	circle(t, held ? _knobX : bx, held ? _knobY : by, _size * 0.36f, held ? 0xc0ffffff : 0x80ffffff);

	// 跳跃 / 上升
	float cx = _jump.centerX(), cy = _jump.centerY();
	circle(t, cx, cy, _size * 0.5f, _jumpHeld ? 0x90ffffff : 0x60000000);
	if (_flying) { arrow(t, cx, cy - _size * 0.13f, _size * 0.3f, -1); arrow(t, cx, cy + _size * 0.17f, _size * 0.3f, -1); }
	else arrow(t, cx, cy, _size * 0.42f, -1);

	// 潜行 / 下降
	cx = _sneak.centerX(); cy = _sneak.centerY();
	circle(t, cx, cy, _size * 0.45f, (_sneakToggle || _sneakHeld) ? 0x90ffffff : 0x60000000);
	arrow(t, cx, cy, _size * 0.36f, 1);

	if (g_touchLayoutEditMode) {
		circle(t, _stickZone.centerX(), _stickZone.centerY(), _size * 0.92f, 0x6060d0ff);
		circle(t, _jump.centerX(), _jump.centerY(), _size * 0.62f, 0x8060d0ff);
		circle(t, _sneak.centerX(), _sneak.centerY(), _size * 0.62f, 0x8060d0ff);
		circle(t, _attack.centerX(), _attack.centerY(), _size * 0.62f, 0x80ffb060);
		circle(t, _use.centerX(), _use.centerY(), _size * 0.62f, 0x8080d8ff);
	}

	// 左键（破坏/攻击）与右键（放置/使用）
	mouseKey(t, _attack, _size, -1, _attack_.held(), 0xff3c9cff);
	mouseKey(t, _use, _size, 1, _use_.held(), 0xffffc050);
	t.draw();

	glEnable2(GL_TEXTURE_2D);
	if (!_minecraft->screen) {
		_minecraft->textures->loadAndBindTexture("gui/gui.png");
		const float pm = 1.0f / 256.0f;
		t.begin();
		t.colorABGR(0xffffffff);
		const RectangleArea* r[2] = { &_pause, &_chat };
		for (int i = 0; i < 2; ++i) {
			const float u = 200 * pm, v = (64 + i * 18) * pm, sz = 18 * pm;
			const float x0 = r[i]->_x0 * Gui::InvGuiScale, x1 = r[i]->_x1 * Gui::InvGuiScale;
			const float y0 = r[i]->_y0 * Gui::InvGuiScale, y1 = r[i]->_y1 * Gui::InvGuiScale;
			t.vertexUV(x0, y1, 0, u, v + sz);
			t.vertexUV(x1, y1, 0, u + sz, v + sz);
			t.vertexUV(x1, y0, 0, u + sz, v);
			t.vertexUV(x0, y0, 0, u, v);
		}
		t.draw();
	}
	glDisable2(GL_BLEND);
	glEnable2(GL_CULL_FACE);
}
