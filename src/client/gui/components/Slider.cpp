#include "Slider.h"
#include "../../Minecraft.h"
#include "../../renderer/Textures.h"
#include "../Screen.h"
#include "../Font.h"
#include "../../../locale/I18n.h"
#include "../../../util/Mth.h"
#include <cstdio>

Slider::Slider(OptionId optId) : m_optId(optId), m_mouseDownOnElement(false), m_percentage(0), m_numSteps(0) {}

void Slider::update(Minecraft* minecraft) {
	if (!m_mouseDownOnElement || !minecraft->screen) return;
	int xm = Mouse::getX(), ym = Mouse::getY();
	minecraft->screen->toGUICoordinate(xm, ym);
	m_percentage = Mth::clamp(float(xm - trackStart()) / float(trackWidth()), 0.0f, 1.0f);
}

void Slider::render( Minecraft* minecraft, int xm, int ym ) {
	update(minecraft);
	int left = trackStart(), w = trackWidth();
	int knob = left + (int)(m_percentage * w);
	fill(left, y + 6, left + w, y + 9, 0xff606060);
	fill(left, y + 6, knob, y + 9, 0xff55aa55);   // 已选部分

	if (m_numSteps > 2 && m_numSteps <= 8) {
		for (int a = 0; a < m_numSteps; ++a) {
			int px = left + a * w / (m_numSteps - 1);
			fill(px, y + 4, px + 1, y + 11, 0xff606060);
		}
	}

	minecraft->textures->loadAndBindTexture("gui/touchgui.png");
	glColor4f2(1, 1, 1, 1);
	blit(knob - 4, y, 226, 126, 9, 15, 9, 15);
	minecraft->font->draw(valueText(), (float)(left + w + 8), (float)(y + 4), 0xff000000, false);
}

void Slider::mouseClicked( Minecraft* minecraft, int mx, int my, int buttonNum ) {
	if (buttonNum == MouseAction::ACTION_LEFT && pointInside(mx, my)) {
		m_mouseDownOnElement = true;
		m_percentage = Mth::clamp(float(mx - trackStart()) / float(trackWidth()), 0.0f, 1.0f);
	}
}

void Slider::mouseReleased( Minecraft* minecraft, int mx, int my, int buttonNum ) {
	if (!m_mouseDownOnElement) return;
	update(minecraft);
	m_mouseDownOnElement = false;
	apply(minecraft);   // 手指滑出控件外松开也生效
}

void Slider::tick(Minecraft* minecraft) { update(minecraft); }

SliderFloat::SliderFloat(Minecraft* minecraft, OptionId option)
: Slider(option), m_option(dynamic_cast<OptionFloat*>(minecraft->options.getOpt(option)))
{
	m_percentage = Mth::clamp((m_option->get() - m_option->getMin()) / (m_option->getMax() - m_option->getMin()), 0.f, 1.f);
}

std::string SliderFloat::valueText() {
	char buf[16];
	snprintf(buf, sizeof(buf), "%d%%", (int)(m_percentage * 100 + 0.5f));
	return buf;
}

void SliderFloat::apply(Minecraft* minecraft) {
	minecraft->options.set(m_optId, m_percentage * (m_option->getMax() - m_option->getMin()) + m_option->getMin());
	minecraft->options.save();
}

SliderInt::SliderInt(Minecraft* minecraft, OptionId option)
: Slider(option), m_option(dynamic_cast<OptionInt*>(minecraft->options.getOpt(option)))
{
	m_numSteps = m_option->getMax() - m_option->getMin() + 1;
	m_percentage = float(m_option->get() - m_option->getMin()) / (m_numSteps - 1);
}

int SliderInt::value() const {
	return m_option->getMin() + int(m_percentage * (m_numSteps - 1) + 0.5f);
}

std::string SliderInt::valueText() {
	int v = value();
	if (m_optId == OPTIONS_DIFFICULTY) {
		static const char* keys[] = { "peaceful", "easy", "normal", "hard" };
		if (v >= 0 && v < 4) return I18n::get(std::string("options.difficulty.") + keys[v]);
	}
	if (m_optId == OPTIONS_GUI_SCALE) return "";   // 名称已显示在标签里
	char buf[24];
	snprintf(buf, sizeof(buf), m_optId == OPTIONS_VIEW_DISTANCE ? "%d区块" : "%d", v);
	return buf;
}

void SliderInt::apply(Minecraft* minecraft) {
	int v = value();
	m_percentage = float(v - m_option->getMin()) / (m_numSteps - 1);
	minecraft->options.set(m_optId, v);
	minecraft->options.save();
}
