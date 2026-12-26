#include "TextBox.h"
#include "../Gui.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../../AppPlatform.h"

TextBox* TextBox::s_active = NULL;

TextBox::TextBox(int id, const std::string& msg)
    : TextBox(id, 0, 0, msg) {}

TextBox::TextBox(int id, int x, int y, const std::string& msg)
    : TextBox(id, x, y, 24, Font::DefaultLineHeight + 4, msg) {}

TextBox::TextBox(int id, int x, int y, int w, int h, const std::string& msg)
    : GuiElement(true, true, x, y, w, h), hint(msg), id(id), blinkTicks(0),
      focused(false), blink(false), _owner(NULL) {}

TextBox::~TextBox() {
    if (s_active == this) {
        if (_owner) _owner->platform()->hideTextInput();
        s_active = NULL;
    }
}

// 文本以 Android EditText 为准，这里只做同步
void TextBox::syncText(Minecraft* minecraft) {
    if (focused && s_active == this)
        text = minecraft->platform()->getTextInput();
}

void TextBox::setFocus(Minecraft* minecraft) {
    if (s_active && s_active != this)
        s_active->loseFocus(minecraft);
    s_active = this;
    _owner = minecraft;
    focused = true;
    blinkTicks = 0;
    blink = false;
    // 已有焦点时也调用：键盘被返回键收起后可以再次点开
    minecraft->platform()->showTextInput(text);
}

bool TextBox::loseFocus(Minecraft* minecraft) {
    if (!focused) return false;
    syncText(minecraft);
    focused = false;
    if (s_active == this) {
        minecraft->platform()->hideTextInput();
        s_active = NULL;
    }
    return true;
}

void TextBox::mouseClicked(Minecraft* minecraft, int x, int y, int buttonNum) {
    if (buttonNum != MouseAction::ACTION_LEFT) return;
    if (pointInside(x, y)) setFocus(minecraft);
    else loseFocus(minecraft);
}

void TextBox::keyPressed(Minecraft* minecraft, int key) {
    syncText(minecraft);   // 回车等按键处理前先取最新文本
}

void TextBox::tick(Minecraft* minecraft) {
    if (++blinkTicks >= 5) {
        blink = !blink;
        blinkTicks = 0;
    }
}

void TextBox::render(Minecraft* minecraft, int xm, int ym) {
    syncText(minecraft);

    fill(x, y, x + width, y + height, 0xffa0a0a0);
    fill(x + 1, y + 1, x + width - 1, y + height - 1, 0xff000000);

    int _y = y + (height - Font::DefaultLineHeight) / 2;
    if (text.empty() && !focused) {
        drawString(minecraft->font, hint, x + 2, _y, 0xff5e5e5e);
        return;
    }

    // 超长时只显示末尾部分，不再使用 glScissor
    std::string shown = text;
    while (!shown.empty() && minecraft->font->width(shown + "_") > width - 4) {
        size_t next = 0;
        Font::nextCodepoint(shown, next);   // 按整个字符删除，避免截断中文
        shown.erase(0, next);
    }
    if (focused && blink) shown += '_';
    drawString(minecraft->font, shown, x + 2, _y, 0xffffffff);
}
