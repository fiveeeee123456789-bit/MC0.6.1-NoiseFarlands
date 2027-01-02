#include "HimDebugScreen.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../../world/level/Level.h"
#include "../../../world/level/HimHaunting.h"

static const char* NAMES[HimHaunting::D_COUNT] = {
	"完整召唤", "突脸", "远处偷看", "无叶树林", "2x2矿道", "沙金字塔", "红石火把", "雷雨开/关", "搭建祭坛", "重置Him", "切到白天", "落雷", "让Him消失" };

HimDebugScreen::~HimDebugScreen() {
	for (size_t i = 0; i < buttons.size(); ++i) delete buttons[i];
}

void HimDebugScreen::init() {
	for (int i = 0; i <= HimHaunting::D_COUNT; ++i)
		buttons.push_back(new Touch::TButton(i, i < HimHaunting::D_COUNT ? NAMES[i] : "返回调试面板"));
}

void HimDebugScreen::setupPositions() {
	const int rows = (HimHaunting::D_COUNT + 3) / 3;
	const int w = width / 3 - 8 > 100 ? 100 : width / 3 - 8;
	int h = (height - 44) / rows - 4;
	if (h > 24) h = 24;
	for (size_t i = 0; i < buttons.size(); ++i) {
		buttons[i]->width = w;
		buttons[i]->height = h;
		buttons[i]->x = width / 2 + ((int)(i % 3) - 1) * (w + 4) - w / 2;
		buttons[i]->y = 40 + (int)(i / 3) * (h + 4);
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
	if (action >= HimHaunting::D_COUNT) { minecraft->screenChooser.setScreen(SCREEN_DEBUG); return; }
	_message = HimHaunting::debug(minecraft->level, action);
	// 需要回到游戏里看效果的操作直接关闭界面
	if (action <= HimHaunting::D_SIGHT || action == HimHaunting::D_STORM || action == HimHaunting::D_BOLT) {
		if (_message == "已执行") minecraft->setScreen(NULL);
	}
}
