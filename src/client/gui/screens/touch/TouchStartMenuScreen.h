#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS_TOUCH__TouchStartMenuScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS_TOUCH__TouchStartMenuScreen_H__

#include "../../Screen.h"
#include "../../components/Button.h"
#include "client/renderer/Textures.h"

namespace Touch {

// 扁平风格菜单按钮（纯色绘制，任意尺寸都不糊）
class MenuButton: public Button
{
public:
	enum Style { PRIMARY, NORMAL, QUIT };
	MenuButton(int id, const std::string& msg, Style style);
	virtual void render(Minecraft* minecraft, int xm, int ym);
private:
	Style _style;
};

class StartMenuScreen: public Screen
{
public:
	StartMenuScreen();
	virtual ~StartMenuScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);

	void buttonClicked(Button* button);
	virtual void mouseClicked(int x, int y, int buttonNum);
	bool handleBackEvent(bool isDown);
	bool isInGameScreen();

private:
	TextureId m_backgroundTexture;

	MenuButton bHost;
	MenuButton bJoin;
	MenuButton bOptions;
	MenuButton bQuit;

	std::string copyright;
	std::string version;
	std::string username;
	std::string link;

	int titleY, titleW, titleH;
	int copyrightY;
};

}

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS_TOUCH__TouchStartMenuScreen_H__*/
