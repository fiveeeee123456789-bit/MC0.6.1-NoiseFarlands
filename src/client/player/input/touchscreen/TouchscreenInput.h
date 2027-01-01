#ifndef NET_MINECRAFT_CLIENT_PLAYER_INPUT_TOUCHSCREEN_TouchscreenInput_H__
#define NET_MINECRAFT_CLIENT_PLAYER_INPUT_TOUCHSCREEN_TouchscreenInput_H__

#include "../IMoveInput.h"
#include "../../../gui/GuiComponent.h"
#include "TouchAreaModel.h"
#include "TouchActionButton.h"

class Options;
class Player;
class Minecraft;

// 新版触控：左下角浮动摇杆，右下角跳跃和潜行按钮，其余区域滑动转视角。
// 每根手指归谁，由它“按下时”的位置决定，之后滑到哪里都不变。
class TouchscreenInput_TestFps: public IMoveInput, public GuiComponent
{
public:
	static void setLayoutEditMode(bool enabled);
	static bool isLayoutEditMode();
	TouchscreenInput_TestFps(Minecraft* mc, Options* options);

	void onConfigChanged(const Config& c) override;
	void tick(Player* player) override;
	void render(float a) override;
	void setKey(int key, bool state) override {}
	void releaseAllKeys() override;

	// 这根手指是否属于界面控件（属于则不能转视角、放置或破坏方块）
	bool isUiPointer(int p);
	const RectangleArea& getRectangleArea() { layout(); return _stickZone; }
	TouchActionButton& attackButton() { return _attack_; }   // 左键：破坏 / 攻击
	TouchActionButton& useButton() { return _use_; }         // 右键：放置 / 使用
	bool isActionPointer(int pointer);                       // 这根手指是否按在左右键上

private:
	void layout();

	Minecraft* _minecraft;
	Options* _options;
	RectangleArea _stickZone, _jump, _sneak, _attack, _use, _chat, _pause;
	float _size;
	int _stickPointer;
	float _stickX, _stickY, _knobX, _knobY;
	bool _jumpHeld, _sneakHeld, _sneakToggle, _flying;
	TouchActionButton _attack_, _use_;
	float _layoutOffsetX[5], _layoutOffsetY[5];
	int _editPointer, _editTarget;
	float _editLastX, _editLastY;
};

#endif
