#include "OptionsScreen.h"
#include "../../player/input/touchscreen/TouchscreenInput.h"
#include "CreditsScreen.h"
#include "TeleportScreen.h"
#include "../Font.h"
#include "../../renderer/Textures.h"
#include "../components/TextOption.h"
#include "../../Minecraft.h"
#include "../../Option.h"
#include "../../renderer/gles.h"
#include "../../sound/SoundEngine.h"
#include "../../../locale/I18n.h"
#include "../../../util/Mth.h"
#include "../../../platform/input/Mouse.h"
#include "../../../platform/input/Keyboard.h"
#include <cstdio>
#include <cstdlib>

static const int ListTop = 44, ListBottom = 30, RowH = 24;
static const char* TabNames[4] = { "常规", "画面", "控制", "世界" };

OptionsScreen::OptionsScreen()
: tab(0), scroll(0), drag(NONE), dragRow(-1), pressX(0), pressY(0), pressScroll(0), slidePercent(0) {}

OptionsScreen::~OptionsScreen() {
	for (int t = 0; t < 4; ++t)
		for (size_t i = 0; i < rows[t].size(); ++i) delete rows[t][i].box;
}

void OptionsScreen::addRow(int t, OptionId id) {
	Option* opt = minecraft->options.getOpt(id);
	if (!opt) return;
	Row r = { TEXT, id, I18n::get(opt->getStringId()), NULL };
	if (dynamic_cast<OptionBool*>(opt)) r.type = TOGGLE;
	else if (dynamic_cast<OptionInt*>(opt)) r.type = INT_SLIDER;
	else if (dynamic_cast<OptionFloat*>(opt)) r.type = FLOAT_SLIDER;
	else if (dynamic_cast<OptionString*>(opt)) {
		r.box = new TextOption(minecraft, id);
		r.box->hint = "";
		r.box->width = 100;
		r.box->height = 18;
	} else return;
	rows[t].push_back(r);
}

void OptionsScreen::addAction(int t, Type type, const std::string& label) {
	Row r = { type, OPTIONS_TELEPORT, label, NULL };
	rows[t].push_back(r);
}

void OptionsScreen::init() {
	if (!rows[0].empty()) return;   // 尺寸变化时不重复创建

	static const OptionId general[] = { OPTIONS_USERNAME, OPTIONS_DIFFICULTY, OPTIONS_SERVER_VISIBLE,
		OPTIONS_MUSIC_VOLUME, OPTIONS_SOUND_VOLUME };
	static const OptionId video[] = { OPTIONS_VIEW_DISTANCE, OPTIONS_GUI_SCALE, OPTIONS_FANCY_GRAPHICS,
		OPTIONS_AMBIENT_OCCLUSION, OPTIONS_FOG, OPTIONS_DEBUG_MODE, OPTIONS_SHOW_STATS, OPTIONS_VIEW_BOBBING, OPTIONS_THIRD_PERSON_VIEW,
		OPTIONS_VSYNC, OPTIONS_LIMIT_FRAMERATE, OPTIONS_BAR_ON_TOP, OPTIONS_ANAGLYPH_3D,
		OPTIONS_RENDER_DEBUG, OPTIONS_DEBUG_SCREEN_SIZE };
	static const OptionId controls[] = { OPTIONS_SENSITIVITY, OPTIONS_INVERT_Y_MOUSE, OPTIONS_SMOOTH_CAMERA,
		OPTIONS_AUTOJUMP, OPTIONS_ALLOW_SPRINT, OPTIONS_IS_LEFT_HANDED, OPTIONS_DESTROY_VIBRATION };
	static const OptionId world[] = { OPTIONS_WORLD_SCALE_X, OPTIONS_WORLD_SCALE_Y, OPTIONS_WORLD_SCALE_Z,
		OPTIONS_WORLD_OFFSET_X, OPTIONS_WORLD_OFFSET_Y, OPTIONS_WORLD_OFFSET_Z, OPTIONS_SEA_LEVEL,
		OPTIONS_POSTPONED_FRINGE, OPTIONS_PROGRESSIVE_FARLANDS, OPTIONS_STRIPE_REPAIR,
		OPTIONS_DISABLE_SKYGRID, OPTIONS_END_CIRCLES };

	for (size_t i = 0; i < sizeof(general) / sizeof(general[0]); ++i) addRow(0, general[i]);
	addAction(0, CREDITS, "制作名单");
	for (size_t i = 0; i < sizeof(video) / sizeof(video[0]); ++i) addRow(1, video[i]);
	for (size_t i = 0; i < sizeof(controls) / sizeof(controls[0]); ++i) addRow(2, controls[i]);
	addAction(2, TOUCH_EDIT, "触控布局编辑");
	addAction(3, TELEPORT, "传送到坐标");
	for (size_t i = 0; i < sizeof(world) / sizeof(world[0]); ++i) addRow(3, world[i]);
}

void OptionsScreen::unfocus() {
	for (size_t i = 0; i < rows[tab].size(); ++i)
		if (rows[tab][i].box) rows[tab][i].box->loseFocus(minecraft);
}

void OptionsScreen::selectTab(int t) {
	unfocus();
	tab = t;
	scroll = 0;
	drag = NONE;
}

// 两列排版
int OptionsScreen::cellW() const { int w = (width - 16) / 2; return w > 170 ? 170 : w; }

void OptionsScreen::cellPos(int i, int& x, int& y) const {
	x = (i % 2 == 0) ? width / 2 - cellW() - 3 : width / 2 + 3;
	y = ListTop + 2 + (i / 2) * RowH - (int)scroll;
}

float OptionsScreen::maxScroll() const {
	float m = (float)(((rows[tab].size() + 1) / 2) * RowH + 4 - (height - ListTop - ListBottom));
	return m > 0 ? m : 0;
}

void OptionsScreen::clampScroll() { scroll = Mth::clamp(scroll, 0.0f, maxScroll()); }

int OptionsScreen::rowAt(int x, int y) const {
	if (y < ListTop || y >= height - ListBottom) return -1;
	for (size_t i = 0; i < rows[tab].size(); ++i) {
		int cx, cy;
		cellPos((int)i, cx, cy);
		if (x >= cx && x < cx + cellW() && y >= cy && y < cy + 20) return (int)i;
	}
	return -1;
}

float OptionsScreen::percentOf(const Row& r) {
	Option* opt = minecraft->options.getOpt(r.id);
	if (r.type == INT_SLIDER) {
		OptionInt* o = static_cast<OptionInt*>(opt);
		return float(o->get() - o->getMin()) / (o->getMax() - o->getMin());
	}
	OptionFloat* o = static_cast<OptionFloat*>(opt);
	return (o->get() - o->getMin()) / (o->getMax() - o->getMin());
}

std::string OptionsScreen::valueText(const Row& r, float p) {
	char buf[32];
	if (r.type == FLOAT_SLIDER) {
		snprintf(buf, sizeof(buf), "%d%%", (int)(p * 100 + 0.5f));
		return buf;
	}
	OptionInt* o = static_cast<OptionInt*>(minecraft->options.getOpt(r.id));
	int v = o->getMin() + (int)(p * (o->getMax() - o->getMin()) + 0.5f);
	if (r.id == OPTIONS_DIFFICULTY) {
		static const char* k[] = { "peaceful", "easy", "normal", "hard" };
		if (v >= 0 && v < 4) return I18n::get(std::string("options.difficulty.") + k[v]);
	}
	if (r.id == OPTIONS_GUI_SCALE) {
		static const char* k[] = { "auto", "small", "medium", "large", "larger", "largest" };
		if (v >= 0 && v < 6) return I18n::get(std::string("options.guiScale.") + k[v]);
	}
	snprintf(buf, sizeof(buf), r.id == OPTIONS_VIEW_DISTANCE ? "%d区块" : "%d", v);
	return buf;
}

// 每帧读取手指位置：竖着划是滚动，横着划滑块是调节
void OptionsScreen::updateDrag() {
	if (drag == NONE) return;
	int x = Mouse::getX(), y = Mouse::getY();
	toGUICoordinate(x, y);
	if (drag == PRESS) {
		const int mx = std::abs(x - pressX), my = std::abs(y - pressY);
		const bool onSlider = dragRow >= 0 &&
			(rows[tab][dragRow].type == INT_SLIDER || rows[tab][dragRow].type == FLOAT_SLIDER);
		if (my > 6 && my >= mx) drag = SCROLL;
		else if (onSlider && mx > 4) drag = SLIDE;
	}
	if (drag == SCROLL) {
		scroll = pressScroll + (pressY - y);
		clampScroll();
	} else if (drag == SLIDE) {
		int cx, cy;
		cellPos(dragRow, cx, cy);
		slidePercent = Mth::clamp(float(x - cx - 4) / (cellW() - 8), 0.0f, 1.0f);
	}
}

void OptionsScreen::applySlider() {
	const Row& r = rows[tab][dragRow];
	if (r.type == INT_SLIDER) {
		OptionInt* o = static_cast<OptionInt*>(minecraft->options.getOpt(r.id));
		int v = o->getMin() + (int)(slidePercent * (o->getMax() - o->getMin()) + 0.5f);
		if (v != o->get()) minecraft->options.set(r.id, v);
	} else {
		OptionFloat* o = static_cast<OptionFloat*>(minecraft->options.getOpt(r.id));
		minecraft->options.set(r.id, o->getMin() + slidePercent * (o->getMax() - o->getMin()));
	}
	minecraft->options.save();
}

void OptionsScreen::mouseClicked(int x, int y, int buttonNum) {
	if (buttonNum != MouseAction::ACTION_LEFT) return;
	pressX = x; pressY = y; pressScroll = scroll;
	drag = PRESS;
	dragRow = rowAt(x, y);
}

void OptionsScreen::mouseReleased(int x, int y, int buttonNum) {
	if (buttonNum != MouseAction::ACTION_LEFT || drag == NONE) return;
	updateDrag();
	Drag was = drag;
	drag = NONE;
	if (was == SLIDE) { applySlider(); return; }
	if (was == SCROLL) return;

	// 底部“完成”
	if (y >= height - 25 && y < height - 5 && std::abs(x - width / 2) <= 100) {
		unfocus();
		minecraft->options.save();
		minecraft->soundEngine->playUI("random.click", 1, 1);
		minecraft->setScreen(NULL);
		return;
	}
	// 分类按钮
	if (y >= 18 && y < 38) {
		const int tw = (width - 16) / 4 > 84 ? 84 : (width - 16) / 4;
		const int rel = x - (width / 2 - tw * 2);
		if (rel >= 0 && rel < tw * 4) {
			minecraft->soundEngine->playUI("random.click", 1, 1);
			selectTab(rel / tw);
			return;
		}
	}
	if (dragRow >= 0 && dragRow == rowAt(x, y)) activate(dragRow, x);
	else unfocus();
}

void OptionsScreen::activate(int i, int x) {
	Row& r = rows[tab][i];
	int cx, cy;
	cellPos(i, cx, cy);
	if (r.type == TEXT) {
		if (x >= cx + cellW() / 2) r.box->setFocus(minecraft);
		else unfocus();
		return;
	}
	unfocus();
	if (r.type == INT_SLIDER || r.type == FLOAT_SLIDER) {
		dragRow = i;
		slidePercent = Mth::clamp(float(x - cx - 4) / (cellW() - 8), 0.0f, 1.0f);
		applySlider();
		return;
	}
	if (r.type == TELEPORT && !minecraft->level) return;
	minecraft->soundEngine->playUI("random.click", 1, 1);
	if (r.type == TOUCH_EDIT) {
		TouchscreenInput_TestFps::setLayoutEditMode(!TouchscreenInput_TestFps::isLayoutEditMode());
		minecraft->options.save();
		minecraft->setScreen(NULL);
		return;
	}
	if (r.type == TOGGLE) {
		minecraft->options.toggle(r.id);
		minecraft->options.save();
	} else if (r.type == CREDITS) {
		minecraft->setScreen(new CreditsScreen());
	} else if (r.type == TELEPORT) {
		minecraft->setScreen(new TeleportScreen(minecraft));
	}
}

void OptionsScreen::mouseWheel(int dx, int dy, int xm, int ym) {
	scroll -= dy * 20.0f;
	clampScroll();
}

void OptionsScreen::keyPressed(int key) {
	if (key == Keyboard::KEY_RETURN) unfocus();
	else if (key == Keyboard::KEY_ESCAPE) {
		unfocus();
		minecraft->options.save();
		minecraft->setScreen(NULL);
	}
}

void OptionsScreen::tick() {
	for (size_t i = 0; i < rows[tab].size(); ++i)
		if (rows[tab][i].box) rows[tab][i].box->tick(minecraft);
}

void OptionsScreen::lostFocus() { unfocus(); }

void OptionsScreen::removed() {
	unfocus();
	minecraft->options.save();
}

// 原版石头按钮：state 0=凹陷深色 1=普通 2=高亮
void OptionsScreen::mcButton(int x, int y, int w, int state) {
	minecraft->textures->loadAndBindTexture("gui/gui.png");
	glColor4f2(1, 1, 1, 1);
	const int half = w / 2;
	blit(x, y, 0, 46 + state * 20, half, 20, half, 20);
	blit(x + half, y, 200 - (w - half), 46 + state * 20, w - half, 20, w - half, 20);
}

void OptionsScreen::render(int xm, int ym, float a) {
	updateDrag();
	clampScroll();
	Font* f = minecraft->font;

	// 游戏中半透明压暗，主菜单用泥土背景
	if (minecraft->level) fillGradient(0, 0, width, height, 0xc0101010, 0xd0101010);
	else renderDirtBackground(0);

	float scale = minecraft->height / (float)height;
	fill(0, ListTop, width, height - ListBottom, 0x80000000);
	glEnable(GL_SCISSOR_TEST);
	glScissor(0, (int)(ListBottom * scale), minecraft->width, (int)((height - ListTop - ListBottom) * scale));
	const int cw = cellW();
	for (size_t i = 0; i < rows[tab].size(); ++i) {
		Row& r = rows[tab][i];
		int x, y;
		cellPos((int)i, x, y);
		if (y + 20 < ListTop || y > height - ListBottom) continue;

		if (r.type == TOGGLE) {
			mcButton(x, y, cw, 1);
			const bool on = minecraft->options.getBooleanValue(r.id);
			drawCenteredString(f, r.label + ": " + (on ? "开" : "关"), x + cw / 2, y + 6, 0xffe0e0e0);
		} else if (r.type == INT_SLIDER || r.type == FLOAT_SLIDER) {
			const bool sliding = drag == SLIDE && dragRow == (int)i;
			const float p = sliding ? slidePercent : percentOf(r);
			mcButton(x, y, cw, 0);
			mcButton(x + (int)(p * (cw - 8)), y, 8, sliding ? 2 : 1);
			drawCenteredString(f, r.label + ": " + valueText(r, p), x + cw / 2, y + 6, sliding ? 0xffffffa0 : 0xffe0e0e0);
		} else if (r.type == TEXT) {
			drawString(f, r.label, x + 2, y + 6, 0xffa0a0a0);
			r.box->x = x + cw / 2;
			r.box->y = y;
			r.box->width = cw - cw / 2;
			r.box->height = 20;
			r.box->render(minecraft, xm, ym);
		} else {
			const bool enabled = r.type != TELEPORT || minecraft->level;
			mcButton(x, y, cw, enabled ? 1 : 0);
			std::string actionLabel = r.label;
			if (r.type == TOUCH_EDIT && TouchscreenInput_TestFps::isLayoutEditMode()) actionLabel = "完成触控布局编辑";
			drawCenteredString(f, actionLabel + "...", x + cw / 2, y + 6, enabled ? 0xffe0e0e0 : 0xffa0a0a0);
		}
	}
	glDisable(GL_SCISSOR_TEST);

	drawCenteredString(f, "选项", width / 2, 6, 0xffffffff);
	const int tw = (width - 16) / 4 > 84 ? 84 : (width - 16) / 4;
	for (int t = 0; t < 4; ++t) {
		const int x = width / 2 - tw * 2 + t * tw;
		mcButton(x + 1, 18, tw - 2, t == tab ? 2 : 1);
		drawCenteredString(f, TabNames[t], x + tw / 2, 24, t == tab ? 0xffffffa0 : 0xffe0e0e0);
	}
	mcButton(width / 2 - 100, height - 25, 200, 1);
	drawCenteredString(f, "完成", width / 2, height - 19, 0xffe0e0e0);
}
