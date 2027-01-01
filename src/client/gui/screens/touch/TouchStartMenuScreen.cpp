#include "TouchStartMenuScreen.h"
#include "../ProgressScreen.h"
#include "../OptionsScreen.h"
#include "../DialogDefinitions.h"
#include "../SimpleChooseLevelScreen.h"

#include "../../Font.h"
#include "../../../Minecraft.h"
#include "../../../renderer/Tesselator.h"
#include "../../../renderer/Textures.h"
#include "../../../renderer/TextureData.h"
#include "../../../../SharedConstants.h"
#include "../../../../AppPlatform.h"

namespace Touch {

MenuButton::MenuButton(int id, const std::string& msg, Style style)
:	Button(id, msg),
	_style(style)
{
}

void MenuButton::render(Minecraft* mc, int xm, int ym)
{
	Button::render(mc, xm, ym);   // 与设置界面同款石头按钮
}

StartMenuScreen::StartMenuScreen()
:	bHost(2, "开始游戏", MenuButton::PRIMARY),
	bJoin(3, "加入游戏", MenuButton::NORMAL),
	bOptions(4, "选项", MenuButton::NORMAL),
	bQuit(5, "退出", MenuButton::QUIT),
	titleY(0), titleW(0), titleH(0), copyrightY(0)
{
}

StartMenuScreen::~StartMenuScreen()
{
}

void StartMenuScreen::init()
{
	buttons.push_back(&bHost);
	buttons.push_back(&bJoin);
	buttons.push_back(&bOptions);
	buttons.push_back(&bQuit);
	tabButtons.push_back(&bHost);
	tabButtons.push_back(&bJoin);
	tabButtons.push_back(&bOptions);

	copyright = "\xffMojang AB";
	link = "MFSCelebrate/BiliBiliMobile or Github";

	std::string name = minecraft->options.getStringValue(OPTIONS_USERNAME);
	if (name.empty()) name = "unknown";
	username = "用户名：" + name;

#ifdef DEMO_MODE
	version = Common::getGameVersionString() + " (Demo)";
#else
	version = "v0.6.2 alpha";
#endif
}

void StartMenuScreen::setupPositions() {
	const int footer = 14;

	// 标题图按屏幕宽高自适应
	titleW = width * 3 / 5;
	if (titleW > 240) titleW = 240;
	titleH = titleW / 4;                 // title.png 为 256x64
	if (titleH > height / 5) { titleH = height / 5; titleW = titleH * 4; }
	titleY = 16 + height / 30;

	int colW = width / 2;
	if (colW < 150) colW = 150;
	if (colW > 210) colW = 210;
	int bh = height / 9;
	if (bh < 20) bh = 20;
	if (bh > 30) bh = 30;
	const int gap = 6;
	const int block = bh * 2 + gap;

	// 按钮组放在标题/版本号与页脚之间的中央
	const int top = titleY + titleH + 14;
	int y = top + (height - footer - top - block) / 2;
	if (y < top) y = top;

	const int left = (width - colW) / 2;
	bHost.x = left;                    bHost.y = y;           bHost.width = colW;               bHost.height = bh;
	bJoin.x = left;                    bJoin.y = y + bh + gap; bJoin.width = (colW - gap) / 2;  bJoin.height = bh;
	bOptions.x = left + colW - (colW - gap) / 2; bOptions.y = bJoin.y; bOptions.width = (colW - gap) / 2; bOptions.height = bh;

	bQuit.width = 40; bQuit.height = 18;
	bQuit.x = width - bQuit.width - 4; bQuit.y = 4;

	// 窄屏时版权信息上移一行，避免和链接重叠
	const bool overlap = 14 + minecraft->font->width(link) + minecraft->font->width(copyright) + 8 > width;
	copyrightY = height - (overlap ? 21 : 10);
}

void StartMenuScreen::buttonClicked(::Button* button) {
	if (button->id == bHost.id) {
#if defined(DEMO_MODE) || defined(APPLE_DEMO_PROMOTION)
		minecraft->setScreen(new SimpleChooseLevelScreen("_DemoLevel"));
#else
		minecraft->screenChooser.setScreen(SCREEN_SELECTWORLD);
#endif
	} else if (button->id == bJoin.id) {
#ifdef APPLE_DEMO_PROMOTION
		minecraft->platform()->createUserInput(DialogDefinitions::DIALOG_DEMO_FEATURE_DISABLED);
#else
		minecraft->locateMultiplayer();
		minecraft->screenChooser.setScreen(SCREEN_JOINGAME);
#endif
	} else if (button->id == bOptions.id) {
		minecraft->setScreen(new OptionsScreen());
	} else if (button == &bQuit) {
		minecraft->quit();
	}
}

bool StartMenuScreen::isInGameScreen() { return false; }

void StartMenuScreen::render(int xm, int ym, float a)
{
	Tesselator& t = Tesselator::instance;
	renderDirtBackground(0);

	// 用户名标签
	fill(4, 4, 12 + font->width(username), 18, 0x80000000);
	drawString(font, username, 9, 7, 0xffffffff);

	glEnable2(GL_BLEND);
#if defined(RPI)
	TextureId id = minecraft->textures->loadTexture("gui/pi_title.png");
#else
	TextureId id = minecraft->textures->loadTexture("gui/title.png");
#endif
	const TextureData* data = minecraft->textures->getTemporaryTextureData(id);
	if (data && data->w > 0) {
		minecraft->textures->bind(id);
		// 保持贴图原始比例
		const float h = (float)titleH;
		const float w = h * data->w / data->h;
		const float x0 = (width - w) * 0.5f, y0 = (float)titleY;
		glColor4f2(1, 1, 1, 1);
		t.begin();
		t.vertexUV(x0,     y0 + h, blitOffset, 0, 1);
		t.vertexUV(x0 + w, y0 + h, blitOffset, 1, 1);
		t.vertexUV(x0 + w, y0,     blitOffset, 1, 0);
		t.vertexUV(x0,     y0,     blitOffset, 0, 0);
		t.draw();
	}
	drawCenteredString(font, version, width / 2, titleY + titleH + 3, 0xffcccccc);
	drawString(font, copyright, width - font->width(copyright) - 2, copyrightY, 0xffffffff);

	glColor4f2(1, 1, 1, 1);
	if (Textures::isTextureIdValid(minecraft->textures->loadAndBindTexture("gui/logo/github.png")))
		blit(2, height - 10, 0, 0, 8, 8, 256, 256);
	drawString(font, link, 12, height - 10, 0xffcccccc);

	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

void StartMenuScreen::mouseClicked(int x, int y, int buttonNum) {
	if (x >= 2 && x <= 12 + font->width(link) && y >= height - 10 && y <= height)
		minecraft->platform()->openURL("https://github.com/MFSCelebrate/MCReference_NoiseFarlands");
	else
		Screen::mouseClicked(x, y, buttonNum);
}

bool StartMenuScreen::handleBackEvent(bool isDown) {
	minecraft->quit();
	return true;
}

} // namespace Touch
