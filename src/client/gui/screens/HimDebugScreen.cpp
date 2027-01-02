#include "HimDebugScreen.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../../world/level/Level.h"
#include "../../../world/level/HimHaunting.h"
#include "../../../world/level/HimEvents.h"

static const char* NAMES[HimHaunting::D_COUNT] = {
	"完整召唤", "突脸", "远处偷看", "无叶树林", "2x2矿道", "沙金字塔", "红石火把", "雷雨开/关", "搭建祭坛", "重置Him", "切到白天", "落雷", "让Him消失" };

static const char* EVENT_NAMES[HimEvents::COUNT] = {
	"聊天低语", "假加入", "乱码", "背后脚步", "门自己动", "火把变红", "黑暗白眼", "生物注视", "快捷栏错乱", "怪声" };
static const int TOTAL = HimHaunting::D_COUNT + HimEvents::COUNT;   // 之后是返回按钮

HimDebugScreen::~HimDebugScreen() {
	for (size_t i = 0; i < buttons.size(); ++i) delete buttons[i];
}

void HimDebugScreen::init() {
	for (int i = 0; i <= TOTAL; ++i)
		buttons.push_back(new Touch::TButton(i, i < HimHaunting::D_COUNT ? NAMES[i]
			: (i < TOTAL ? EVENT_NAMES[i - HimHaunting::D_COUNT] : "返回调试面板")));
}

void HimDebugScreen::setupPositions() {
	const int cols = 4;
	const int rows = (TOTAL + cols) / cols;
	const int w = (width - 8) / cols - 4 > 90 ? 90 : (width - 8) / cols - 4;
	int h = (height - 42) / rows - 3;
	if (h > 22) h = 22;
	const int left = width / 2 - (cols * (w + 4) - 4) / 2;
	for (size_t i = 0; i < buttons.size(); ++i) {
		buttons[i]->width = w;
		buttons[i]->height = h;
		buttons[i]->x = left + (int)(i % cols) * (w + 4);
		buttons[i]->y = 40 + (int)(i / cols) * (h + 3);
	}
}

void HimDebugScreen::render(int xm, int ym, float a) {
	renderBackground();
	drawCenteredString(font, "Him 调试  " + _message, width / 2, 8, 0xffffffff);
	drawCenteredString(font, HimHaunting::status(minecraft->level), width / 2, 24, 0xffffff80);
	Screen::render(xm, ym, a);
}

void HimDebugScreen::buttonClicked(Button* button) {
	const int action = button->id;
	if (action >= TOTAL) { minecraft->screenChooser.setScreen(SCREEN_DEBUG); return; }
	if (action >= HimHaunting::D_COUNT) {
		// 事件：执行成功就回到游戏里看效果
		if (HimEvents::trigger(minecraft->level, action - HimHaunting::D_COUNT)) minecraft->setScreen(NULL);
		else _message = "附近没有可作用的东西";
		return;
	}
	_message = HimHaunting::debug(minecraft->level, action);
	// 需要回到游戏里看效果的操作直接关闭界面
	if (action <= HimHaunting::D_SIGHT || action == HimHaunting::D_STORM || action == HimHaunting::D_BOLT) {
		if (_message == "已执行") minecraft->setScreen(NULL);
	}
}
