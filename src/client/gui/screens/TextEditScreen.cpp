#include "../Font.h"
#include "TextEditScreen.h"
#include "../../../world/level/tile/entity/SignTileEntity.h"
#include "../../../AppPlatform.h"
#include "../../Minecraft.h"
#include "../../renderer/tileentity/TileEntityRenderDispatcher.h"
#include "../../renderer/Tesselator.h"
#include "../../renderer/Textures.h"
#include "../../renderer/GameRenderer.h"
#include "../components/Button.h"
#include "../../../network/Packet.h"
#include "../../../network/RakNetInstance.h"
TextEditScreen::TextEditScreen( SignTileEntity* signEntity )
 : sign(signEntity), isShowingKeyboard(false), frame(0), line(0), btnClose(1, "") {

}
TextEditScreen::~TextEditScreen() {

}
void TextEditScreen::init() {
	super::init();
	openInput();
	isShowingKeyboard = true;
	ImageDef def;
	def.name = "gui/spritesheet.png";
	def.x = 0;
	def.y = 1;
	def.width = def.height = 18;
	def.setSrc(IntRectangle(60, 0, 18, 18));
	btnClose.setImageDef(def, true);
	btnClose.scaleWhenPressed = false;
	buttons.push_back(&btnClose);
}

void TextEditScreen::setupPositions() {
	btnClose.width = btnClose.height = 19;
	btnClose.x = width - btnClose.width;
	btnClose.y = 0;
}


bool TextEditScreen::handleBackEvent( bool isDown ) {
    sign->setChanged();
	Packet* signUpdatePacket = sign->getUpdatePacket();
	minecraft->raknetInstance->send(signUpdatePacket);
	minecraft->platform()->hideTextInput();
	minecraft->setScreen(NULL);
	return true;
}

// 把系统输入框的内容写进当前行；超出告示牌宽度的部分按整字截掉
void TextEditScreen::syncLine() {
	std::string in = minecraft->platform()->getTextInput();
	std::string fit;
	for (size_t i = 0; i < in.size(); ) {
		size_t start = i;
		Font::nextCodepoint(in, i);
		std::string next = fit + in.substr(start, i - start);
		if (minecraft->font->width(next) > 90) break;
		fit = next;
	}
	sign->messages[line] = fit;
}

void TextEditScreen::openInput() {
	minecraft->platform()->showTextInput(sign->messages[line]);
}

void TextEditScreen::removed() {
	minecraft->platform()->hideTextInput();
}

void TextEditScreen::mouseClicked(int x, int y, int buttonNum) {
	if (x < btnClose.x || y > btnClose.y + btnClose.height)
		openInput();   // 点屏幕重新弹出键盘
	else
		super::mouseClicked(x, y, buttonNum);
}

void TextEditScreen::render( int xm, int ym, float a ) {
	glDepthMask(GL_FALSE);
	renderBackground();
	glPushMatrix();
	glDepthMask(GL_TRUE);
	glDisable(GL_CULL_FACE);
	glLoadIdentity();
	Tesselator& t = Tesselator::instance;

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrthof(0.0f, (float)minecraft->width, (float)minecraft->height, 0,  -1, 1);
	glMatrixMode(GL_MODELVIEW);
	
	minecraft->textures->loadAndBindTexture("item/sign.png");
    glColor4f2(1, 1, 1, 1);

	static float minUV[] = {0.03126f, 0.06249f};
    static float maxUV[] = {0.39063f, 0.4374f};
	float scale = ((minecraft->height / 2) / 32) * 0.9f;
	
	glTranslatef(minecraft->width / 2.0f, 5.0f, 0.0f);
	glScalef2(scale,scale,1);
	t.begin(GL_QUADS);
	t.vertexUV(-32, 0, 0.0f,minUV[0],minUV[1]);
	t.vertexUV(32,  0, 0.0f, maxUV[0], minUV[1]);
	t.vertexUV(32, 0 + 32, 0.0f, maxUV[0], maxUV[1]);
	t.vertexUV(-32, 0 + 32, 0.0f, minUV[0], maxUV[1]);
	t.draw();
	
	syncLine();
	sign->selectedLine = line;
	float textScale = 8.0f / 11.0f;
	
	glTranslatef(0, 2 ,0);
	glScalef2(textScale, textScale, 1);
	for(int i = 0; i < 4; ++i) {
		//drawCenteredString(font, sign->messages[a], 32.0f, 10 * a, 0xFF000000);
		std::string msg = sign->messages[i];
		if (i == sign->selectedLine && font->width(msg) < 70) {
			std::string s = "> " + msg + " <";
			font->draw(s, -(float)font->width(s) / 2.0f, 10.0f * i, 0xFF000000, false);
		} else {
			font->draw(msg, -(float)font->width(msg) / 2.0f, 10.0f * i, 0xFF000000, false);
		}
	}
	sign->selectedLine  = -1;
	//font->draw("Hej", minecraft->width / 2, 100, 0xFFFFFFFF, false);
	
	glPopMatrix();
	glEnable(GL_CULL_FACE);
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);

	//glEnable(GL_DEPTH_TEST);
	super::render(xm, ym, a);
}

void TextEditScreen::lostFocus() {

}

void TextEditScreen::tick() {
	frame++;
}

void TextEditScreen::keyPressed( int eventKey ) {
	if (eventKey == Keyboard::KEY_RETURN) {
		syncLine();
		line = (line + 1) % 4;
		openInput();
	} else if (eventKey != Keyboard::KEY_BACKSPACE) {
		super::keyPressed(eventKey);
	}
}

void TextEditScreen::charPressed( char inputChar ) {
}

void TextEditScreen::buttonClicked( Button* button ) {
	if(button == &btnClose)
		handleBackEvent(true);
}
