#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__HimDebugScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__HimDebugScreen_H__

#include "../Screen.h"
#include "../components/Button.h"
#include <string>

// 设置里开启“调试模式”后，从暂停菜单进入
class HimDebugScreen : public Screen
{
public:
	~HimDebugScreen();
	void init() override;
	void setupPositions() override;
	void render(int xm, int ym, float a) override;
	void buttonClicked(Button* button) override;
private:
	std::string _message;
};

#endif
