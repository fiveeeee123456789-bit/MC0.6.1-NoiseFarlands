#ifndef NET_MINECRAFT_CLIENT_GUI_COMPONENTS__Slider_H__
#define NET_MINECRAFT_CLIENT_GUI_COMPONENTS__Slider_H__

#include <string>
#include "GuiElement.h"
#include "../../../client/Options.h"
#include <client/Option.h>

// 轨道 + 滑块 + 当前数值；拖动中实时显示，松手时才应用
class Slider : public GuiElement {
	typedef GuiElement super;
public:
	virtual void render( Minecraft* minecraft, int xm, int ym );
	virtual void mouseClicked( Minecraft* minecraft, int x, int y, int buttonNum );
	virtual void mouseReleased( Minecraft* minecraft, int x, int y, int buttonNum );
	virtual void tick(Minecraft* minecraft);

protected:
	Slider(OptionId optId);
	virtual std::string valueText() = 0;
	virtual void apply(Minecraft* minecraft) = 0;
	void update(Minecraft* minecraft);
	int trackStart() const { return x + 5; }
	int trackWidth() const { return width - 10 - 40; }  // 右侧留给数值

	OptionId m_optId;
	bool m_mouseDownOnElement;
	float m_percentage;
	int m_numSteps;
};

class SliderFloat : public Slider {
public:
	SliderFloat(Minecraft* minecraft, OptionId option);
protected:
	virtual std::string valueText() override;
	virtual void apply(Minecraft* minecraft) override;
	OptionFloat* m_option;
};

class SliderInt : public Slider {
public:
	SliderInt(Minecraft* minecraft, OptionId option);
protected:
	virtual std::string valueText() override;
	virtual void apply(Minecraft* minecraft) override;
	int value() const;
	OptionInt* m_option;
};

#endif
