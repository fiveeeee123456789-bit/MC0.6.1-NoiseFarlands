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

TouchscreenInput_TestFps::TouchscreenInput_TestFps(Minecraft* mc, Options* options)
:	_minecraft(mc), _options(options),
	_stickZone(0, 0, 0, 0), _jump(0, 0, 0, 0), _sneak(0, 0, 0, 0), _chat(0, 0, 0, 0), _pause(0, 0, 0, 0),
	_size(1), _stickPointer(-1), _stickX(0), _stickY(0), _knobX(0), _knobY(0),
	_jumpHeld(false), _sneakHeld(false), _sneakToggle(false), _flying(false)
{}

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

	place(_stickZone, left ? w * 0.65f : 0, h * 0.40f, w * 0.35f, h * 0.60f);
	place(_jump,  left ? b * 0.45f : w - b * 1.45f, h - b * 1.9f, b, b);
	place(_sneak, left ? b * 1.70f : w - b * 2.70f, h - b * 1.35f, b, b);

	float s = 18.0f * Gui::GuiScale;
	place(_chat,  w / 2 - s - 4, 4, s, s);
	place(_pause, w / 2 + 4, 4, s, s);
}

bool TouchscreenInput_TestFps::isUiPointer(int p) {
	const int x = Multitouch::getDownX(p), y = Multitouch::getDownY(p);
	if (x < 0) return true;
	layout();
	const float fx = (float)x, fy = (float)y;
	if (_stickZone.isInside(fx, fy) || _jump.isInside(fx, fy) || _sneak.isInside(fx, fy)
			|| _chat.isInside(fx, fy) || _pause.isInside(fx, fy))
		return true;
	return _minecraft->gui.getRectangleArea(0).isInside(fx, fy) || _minecraft->gui.isDebugButton(x, y);
}

void TouchscreenInput_TestFps::releaseAllKeys() {
	xa = ya = 0;
	jumping = sneaking = wantUp = wantDown = isChangingFlightHeight = wantSprint = false;
	_stickPointer = -1;
	_jumpHeld = _sneakHeld = false;
}

void TouchscreenInput_TestFps::onConfigChanged(const Config& c) { layout(); }

void TouchscreenInput_TestFps::tick(Player* player) {
	layout();
	xa = ya = 0;
	wantSprint = false;
	_jumpHeld = _sneakHeld = false;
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
			_stickX = (float)dx;
			_stickY = (float)dy;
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

	// 摇杆：未按下时停在默认位置
	const bool held = _stickPointer >= 0;
	const bool left = _options->getBooleanValue(OPTIONS_IS_LEFT_HANDED);
	const float bx = held ? _stickX : (left ? _minecraft->width - _size * 1.6f : _size * 1.6f);
	const float by = held ? _stickY : _minecraft->height - _size * 1.6f;
	circle(t, bx, by, _size * 0.8f, 0x50000000);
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
