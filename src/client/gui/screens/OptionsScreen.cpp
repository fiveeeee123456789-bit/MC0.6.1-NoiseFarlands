#include "OptionsScreen.h"
#include "CreditsScreen.h"
#include "TeleportScreen.h"
#include "../Font.h"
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

static const int HeaderH = 26, TabW = 66, RowH = 24, ControlW = 150, ValueW = 46;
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
		r.box->width = ControlW;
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
		OPTIONS_AMBIENT_OCCLUSION, OPTIONS_SHOW_STATS, OPTIONS_VIEW_BOBBING, OPTIONS_THIRD_PERSON_VIEW,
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

float OptionsScreen::maxScroll() const {
	float m = (float)(rows[tab].size() * RowH + 8 - (height - HeaderH));
	return m > 0 ? m : 0;
}

void OptionsScreen::clampScroll() { scroll = Mth::clamp(scroll, 0.0f, maxScroll()); }

int OptionsScreen::rowAt(int x, int y) const {
	if (x < TabW || y < HeaderH) return -1;
	int i = (int)(y - HeaderH - 4 + scroll) / RowH;
	return (i >= 0 && i < (int)rows[tab].size()) ? i : -1;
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

// 每帧读取手指位置：区分点击、滑动列表、拖动滑块
void OptionsScreen::updateDrag() {
	if (drag == NONE) return;
	int x = Mouse::getX(), y = Mouse::getY();
	toGUICoordinate(x, y);
	if (drag == PRESS && std::abs(y - pressY) > 6) drag = SCROLL;
	if (drag == SCROLL) {
		scroll = pressScroll + (pressY - y);
		clampScroll();
	} else if (drag == SLIDE) {
		int left = width - ControlW - 8, track = ControlW - ValueW;
		slidePercent = Mth::clamp(float(x - left) / track, 0.0f, 1.0f);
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
	if (dragRow >= 0) {
		Type t = rows[tab][dragRow].type;
		int left = width - ControlW - 8;
		if ((t == INT_SLIDER || t == FLOAT_SLIDER) && x >= left - 6) {
			drag = SLIDE;
			slidePercent = Mth::clamp(float(x - left) / (ControlW - ValueW), 0.0f, 1.0f);
		}
	}
}

void OptionsScreen::mouseReleased(int x, int y, int buttonNum) {
	if (buttonNum != MouseAction::ACTION_LEFT || drag == NONE) return;
	updateDrag();
	Drag was = drag;
	drag = NONE;
	if (was == SLIDE) { applySlider(); return; }
	if (was == SCROLL) return;

	if (y < HeaderH) {
		if (x < 56) {   // 返回
			unfocus();
			minecraft->options.save();
			minecraft->soundEngine->playUI("random.click", 1, 1);
			minecraft->setScreen(NULL);
		}
	} else if (x < TabW) {
		int t = (y - HeaderH - 4) / RowH;
		if (t >= 0 && t < 4) {
			minecraft->soundEngine->playUI("random.click", 1, 1);
			selectTab(t);
		}
	} else if (dragRow >= 0 && dragRow == rowAt(x, y)) {
		activate(dragRow, x);
	} else {
		unfocus();
	}
}

void OptionsScreen::activate(int i, int x) {
	Row& r = rows[tab][i];
	if (r.type == TEXT) {
		if (x >= width - ControlW - 8) r.box->setFocus(minecraft);
		else unfocus();
		return;
	}
	unfocus();
	if (r.type == TOGGLE) {
		minecraft->soundEngine->playUI("random.click", 1, 1);
		minecraft->options.toggle(r.id);
		minecraft->options.save();
	} else if (r.type == CREDITS) {
		minecraft->setScreen(new CreditsScreen());
	} else if (r.type == TELEPORT && minecraft->level) {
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

void OptionsScreen::render(int xm, int ym, float a) {
	updateDrag();
	clampScroll();
	Font* f = minecraft->font;

	fill(0, 0, width, height, 0xff202225);

	// 右侧列表（裁剪在标题栏下面）
	float scale = minecraft->height / (float)height;
	glEnable(GL_SCISSOR_TEST);
	glScissor((int)(TabW * scale), 0, (int)((width - TabW) * scale), (int)((height - HeaderH) * scale));
	for (size_t i = 0; i < rows[tab].size(); ++i) {
		Row& r = rows[tab][i];
		int y = HeaderH + 4 + (int)i * RowH - (int)scroll;
		if (y + RowH < HeaderH || y > height) continue;
		fill(TabW + 4, y, width - 4, y + RowH - 2, 0xff2f3136);
		drawString(f, r.label, TabW + 10, y + 7, 0xffffffff);
		int left = width - ControlW - 8;

		if (r.type == TOGGLE) {
			bool on = minecraft->options.getBooleanValue(r.id);
			int bx = width - 52;
			fill(bx, y + 4, bx + 44, y + 18, on ? 0xff3ba55d : 0xff5c5f66);
			int knob = on ? bx + 30 : bx + 2;
			fill(knob, y + 6, knob + 12, y + 16, 0xffffffff);
			drawString(f, on ? "开" : "关", bx - 14, y + 7, on ? 0xff7ee2a0 : 0xffaaaaaa);
		} else if (r.type == INT_SLIDER || r.type == FLOAT_SLIDER) {
			bool sliding = drag == SLIDE && dragRow == (int)i;
			float p = sliding ? slidePercent : percentOf(r);
			int track = ControlW - ValueW;
			int knob = left + (int)(p * track);
			fill(left, y + 9, left + track, y + 13, 0xff5c5f66);
			fill(left, y + 9, knob, y + 13, 0xff3ba55d);
			fill(knob - 3, y + 4, knob + 3, y + 18, 0xffffffff);
			drawString(f, valueText(r, p), left + track + 8, y + 7, 0xffffffff);
		} else if (r.type == TEXT) {
			r.box->x = left;
			r.box->y = y + 2;
			r.box->render(minecraft, xm, ym);
		} else {
			drawString(f, ">", width - 18, y + 7, (r.type == TELEPORT && !minecraft->level) ? 0xff666666 : 0xffffffff);
		}
	}
	glDisable(GL_SCISSOR_TEST);

	// 标题栏和分类
	fill(0, 0, width, HeaderH, 0xff111214);
	fill(4, 4, 52, HeaderH - 4, 0xff4f545c);
	drawCenteredString(f, "返回", 28, 9, 0xffffffff);
	drawCenteredString(f, "选项", width / 2, 9, 0xffffffff);
	fill(0, HeaderH, TabW, height, 0xff18191c);
	for (int t = 0; t < 4; ++t) {
		int y = HeaderH + 4 + t * RowH;
		if (t == tab) fill(3, y, TabW - 3, y + RowH - 2, 0xff3ba55d);
		drawCenteredString(f, TabNames[t], TabW / 2, y + 7, t == tab ? 0xffffffff : 0xffb0b0b0);
	}
}
