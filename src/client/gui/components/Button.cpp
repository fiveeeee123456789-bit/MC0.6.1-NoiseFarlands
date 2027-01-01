#include "Button.h"
#include "../../Minecraft.h"
#include "../../renderer/Textures.h"

Button::Button(int id, const std::string& msg)
:	GuiElement(true, true, 0, 0, 200, 24),
    id(id),
	msg(msg),
	selected(false),
    _currentlyDown(false)
{
}

Button::Button( int id, int x, int y, const std::string& msg )
:	GuiElement(true, true, x, y, 200, 24),
    id(id),
	msg(msg),
	selected(false),
    _currentlyDown(false)
{
}

Button::Button( int id, int x, int y, int w, int h, const std::string& msg )
:	GuiElement(true, true, x, y, w, h),
    id(id),
	msg(msg),
	selected(false),
    _currentlyDown(false)
{
}

void Button::render( Minecraft* minecraft, int xm, int ym )
{
	if (!visible) return;

	/*
	minecraft->textures->loadAndBindTexture("gui/gui.png");
	glColor4f2(1, 1, 1, 1);

	//printf("ButtonId: %d - Hovered? %d (cause: %d, %d, %d, %d, <> %d, %d)\n", id, hovered, x, y, x+w, y+h, xm, ym);
	int yImage = getYImage(hovered || selected);

	blit(x, y, 0, 46 + yImage * 20, w / 2, h, 0, 20);
	blit(x + w / 2, y, 200 - w / 2, 46 + yImage * 20, w / 2, h, 0, 20);
	*/

	renderBg(minecraft, xm, ym);
	renderFace(minecraft, xm , ym);
}

void Button::released( int mx, int my ) {
    _currentlyDown = false;
}

bool Button::clicked( Minecraft* minecraft, int mx, int my )
{
	return active && mx >= x && my >= y && mx < x + width && my < y + height;
}

void Button::setPressed() {
    _currentlyDown = true;
}

int Button::getYImage( bool hovered )
{
	int res = 1;
	if (!active) res = 0;
	else if (hovered) res = 2;
	return res;
}

void Button::renderFace(Minecraft* mc, int xm, int ym) {
	Font* font = mc->font;
	if (!active) {
		drawCenteredString(font, msg, x + width / 2, y + (height - 8) / 2, 0xffa0a0a0);
	} else {
		if (hovered(mc, xm, ym) || selected) {
			drawCenteredString(font, msg, x + width / 2, y + (height - 8) / 2, 0xffffa0);
		} else {
			drawCenteredString(font, msg, x + width / 2, y + (height - 8) / 2, 0xe0e0e0);
		}
	}
}

void Button::renderBg( Minecraft* minecraft, int xm, int ym )
{
	drawStoneButton(minecraft, getYImage(selected || hovered(minecraft, xm, ym)));
}

void Button::drawStoneButton(Minecraft* minecraft, int state)
{
	minecraft->textures->loadAndBindTexture("gui/gui.png");
	glColor4f2(1, 1, 1, 1);
	// 九宫格：边框 3 像素保持原样，中间拉伸
	const int c = 3, v = 46 + state * 20;
	const int dx[4] = { x, x + c, x + width - c, x + width };
	const int dy[4] = { y, y + c, y + height - c, y + height };
	const int sx[4] = { 0, c, 200 - c, 200 };
	const int sy[4] = { v, v + c, v + 20 - c, v + 20 };
	for (int i = 0; i < 3; ++i)
		for (int j = 0; j < 3; ++j)
			blit(dx[i], dy[j], sx[i], sy[j], dx[i + 1] - dx[i], dy[j + 1] - dy[j], sx[i + 1] - sx[i], sy[j + 1] - sy[j]);
}

bool Button::hovered(Minecraft* minecraft, int xm , int ym) {
	return minecraft->useTouchscreen()? (_currentlyDown && isInside(xm, ym)) : isInside(xm, ym);
}

bool Button::isInside( int xm, int ym ) {
	return xm >= x && ym >= y && xm < x + width && ym < y + height;
}

//
// BlankButton
//
BlankButton::BlankButton(int id)
:	super(id, "")
{
	visible = false;
}

BlankButton::BlankButton(int id, int x, int y, int w, int h)
:	super(id, x, y, w, h, "")
{
	visible = false;
}

//
// The Touch-interface button
//
namespace Touch {

TButton::TButton(int id, const std::string& msg)
:	super(id, msg)
{
	width = 66;
	height = 26;
}

TButton::TButton( int id, int x, int y, const std::string& msg )
:	super(id, x, y, msg)
{
	width = 66;
	height = 26;
}

TButton::TButton( int id, int x, int y, int w, int h, const std::string& msg )
:	super(id, x, y, w, h, msg)
{
}

void TButton::renderBg( Minecraft* minecraft, int xm, int ym )
{
	const bool lit = active && (minecraft->useTouchscreen()? (_currentlyDown && isInside(xm, ym)) : isInside(xm, ym));
	drawStoneButton(minecraft, !active ? 0 : (lit || selected ? 2 : 1));
}


//
// Header spacing in Touchscreen mode
//
THeader::THeader(int id, const std::string& msg)
:	super(id, msg),
	xText(-99999)
{
	active = false;
	width = 66;
	height = 26;
}

THeader::THeader( int id, int x, int y, const std::string& msg )
:	super(id, x, y, msg),
	xText(-99999)
{
	active = false;
	width = 66;
	height = 26;
}

THeader::THeader( int id, int x, int y, int w, int h, const std::string& msg )
:	super(id, x, y, w, h, msg),
	xText(-99999)
{
	active = false;
}

void THeader::render( Minecraft* minecraft, int xm, int ym ) {
	Font* font = minecraft->font;
	renderBg(minecraft, xm, ym);
	
	int xx = x + width/2;
	if (xText != -99999)
		xx = xText;
	drawCenteredString(font, msg, xx, y + (height - 8) / 2, 0xe0e0e0);
}

void THeader::renderBg( Minecraft* minecraft, int xm, int ym )
{
	// 设置界面式的标题栏：半透明黑底
	fill(x, y, x + width, y + height - 1, 0xb0000000);
	fill(x, y + height - 1, x + width, y + height, 0xff6e6e6e);
}

};
