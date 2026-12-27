#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__OptionsScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__OptionsScreen_H__

#include <string>
#include <vector>
#include "../Screen.h"
#include "../../Options.h"

class TextOption;

// 设置页面：左侧分类，右侧可滑动列表。所有控件由本类自己绘制和处理触摸。
class OptionsScreen: public Screen
{
	typedef Screen super;
public:
	OptionsScreen();
	~OptionsScreen();

	virtual void init() override;
	virtual void render(int xm, int ym, float a) override;
	virtual void tick() override;
	virtual void removed() override;
	virtual void lostFocus() override;
	virtual void keyPressed(int eventKey) override;
	virtual void mouseClicked(int x, int y, int buttonNum) override;
	virtual void mouseReleased(int x, int y, int buttonNum) override;
	virtual void mouseWheel(int dx, int dy, int xm, int ym) override;

private:
	enum Type { TOGGLE, INT_SLIDER, FLOAT_SLIDER, TEXT, TELEPORT, CREDITS };
	struct Row { Type type; OptionId id; std::string label; TextOption* box; };
	enum Drag { NONE, PRESS, SCROLL, SLIDE };

	void mcButton(int x, int y, int w, int state);
	int cellW() const;
	void cellPos(int i, int& x, int& y) const;
	void addRow(int tab, OptionId id);
	void addAction(int tab, Type type, const std::string& label);
	void unfocus();
	void selectTab(int tab);
	void updateDrag();
	void activate(int row, int x);
	void applySlider();
	float percentOf(const Row& r);
	std::string valueText(const Row& r, float percent);
	int rowAt(int x, int y) const;
	float maxScroll() const;
	void clampScroll();

	std::vector<Row> rows[4];
	int tab;
	float scroll;
	Drag drag;
	int dragRow, pressX, pressY;
	float pressScroll, slidePercent;
};

#endif
