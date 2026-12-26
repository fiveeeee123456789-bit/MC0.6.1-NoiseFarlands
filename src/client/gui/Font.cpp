#include "Font.h"

//#include "SharedConstants.h"
#include "../Options.h"
#include "../renderer/Textures.h"
#include "../renderer/Tesselator.h"
#include "../../util/Mth.h"
#include <cstring>
#include "../../AppPlatform.h"

AppPlatform* Font::glyphSource = NULL;

int Font::nextCodepoint(const std::string& str, size_t& i)
{
	unsigned char c = (unsigned char)str[i++];
	int extra = (c >= 0xC2 && c <= 0xDF) ? 1 : (c >= 0xE0 && c <= 0xEF) ? 2 : (c >= 0xF0 && c <= 0xF4) ? 3 : 0;
	if (!extra || i + extra > str.size()) return c;
	int cp = c & (0x3F >> extra);
	for (int k = 0; k < extra; ++k) {
		unsigned char n = (unsigned char)str[i + k];
		if ((n & 0xC0) != 0x80) return c;
		cp = (cp << 6) | (n & 0x3F);
	}
	i += extra;
	return cp;
}

const Font::Glyph& Font::glyph(int cp)
{
	std::map<int, Glyph>::iterator it = _glyphs.find(cp);
	if (it != _glyphs.end()) return it->second;

	Glyph g = { 0, 0 };
	std::vector<int> data;
	if (glyphSource && cp <= 0xFFFF) data = glyphSource->renderGlyph(cp);
	if (data.size() == 1 + 32 * 32) {
		std::vector<unsigned char> rgba(32 * 32 * 4, 255);
		for (int p = 0; p < 32 * 32; ++p)
			rgba[p * 4 + 3] = (unsigned char)(((unsigned int)data[p + 1]) >> 24);
		glGenTextures(1, &g.texture);
		glBindTexture(GL_TEXTURE_2D, g.texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 32, 32, 0, GL_RGBA, GL_UNSIGNED_BYTE, &rgba[0]);
		// 还原字体贴图绑定，保持 Textures 的缓存一致
		_textures->invalidateBinding();
		_textures->loadAndBindTexture(fontName);
		g.advance = data[0] * 9 / 32 + 1;
	}
	return _glyphs.insert(std::make_pair(cp, g)).first->second;
}

Font::Font( Options* options, const std::string& name, Textures* textures )
:	options(options),
	fontTexture(0),
	fontName(name),
	index(0),
	count(0),
	_textures(textures),
	_x(0), _y(0),
	_cols(16), _rows(16),
	_charOffset(0),
	lineHeight(DefaultLineHeight)
{
	init(options);
}


//Font::Font( Options* options, const std::string& name, Textures* textures, int imgW, int imgH, int x, int y, int cols, int rows, unsigned char charOffset )
//:	options(options),
//	fontTexture(0),
//	fontName(name),
//	index(0),
//	count(0),
//	_textures(textures),
//	_x(x), _y(y),
//	_cols(cols), _rows(rows),
//	_charOffset(charOffset)
//{
//	init(options);
//}

void Font::onGraphicsReset()
{
	_glyphs.clear();
	init(options);
}

void Font::init( Options* options )
{
	TextureId fontTexture = _textures->loadTexture(fontName);
	const TextureData* tex = _textures->getTemporaryTextureData(fontTexture);

	if (!tex)
		return;

	unsigned char* rawPixels = tex->data;

	const int numChars = _rows * _cols;
	for (int i = 0; i < numChars; i++) {
		int xt = i % _cols;
		int yt = i / _cols;

		int x = 7;
		for (; x >= 0; x--) {
			int xPixel = _x + xt * 8 + x;
			bool emptyColumn = true;
			for (int y = 0; y < 8 && emptyColumn; y++) {
				int yPixel = _y + (yt * 8 + y) * tex->w;
				unsigned char pixelalpha = rawPixels[(xPixel + yPixel) << 2];
				if (pixelalpha > 0) emptyColumn = false;
			}
			if (!emptyColumn) {
				break;
			}
		}

		if (i == ' ') x = 4 - 2;
		charWidths[i] = x + 2;
		fcharWidths[i] = (float) charWidths[i];
	}

#ifdef USE_VBO
	return; // this <1
#endif

#ifndef USE_VBO
	listPos = glGenLists(256 + 32);

	Tesselator& t = Tesselator::instance;
	for (int i = 0; i < 256; i++) {
		glNewList(listPos + i, GL_COMPILE);
		// @attn @huge @note: This is some dangerous code right here / Aron, added ^1
		t.begin();
		buildChar(i);
		t.end(false, -1);

		glTranslatef2((GLfloat)charWidths[i], 0.0f, 0.0f);
		glEndList();
	}

	for (int i = 0; i < 32; i++) {
		int br = ((i >> 3) & 1) * 0x55;
		int r = ((i >> 2) & 1) * 0xaa + br;
		int g = ((i >> 1) & 1) * 0xaa + br;
		int b = ((i >> 0) & 1) * 0xaa + br;
		if (i == 6) {
			r += 0x55;
		}
		bool darken = i >= 16;

		if (options->anaglyph3d) {
			int cr = (r * 30 + g * 59 + b * 11) / 100;
			int cg = (r * 30 + g * 70) / (100);
			int cb = (r * 30 + b * 70) / (100);

			r = cr;
			g = cg;
			b = cb;
		}

		// color = r << 16 | g << 8 | b;
		if (darken) {
			r /= 4;
			g /= 4;
			b /= 4;
		}

		glNewList(listPos + 256 + i, GL_COMPILE);
		glColor3f(r / 255.0f, g / 255.0f, b / 255.0f);
		glEndList();
	}
#endif
}

void Font::drawShadow( const std::string& str, float x, float y, int color )
{
	draw(str, x + 1, y + 1, color, true);
	draw(str, x, y, color);
}
void Font::drawShadow( const char* str, float x, float y, int color )
{
	draw(str, x + 1, y + 1, color, true);
	draw(str, x, y, color);
}

void Font::draw( const std::string& str, float x, float y, int color )
{
	draw(str, x, y, color, false);
}

void Font::draw( const char* str, float x, float y, int color )
{
	draw(str, x, y, color, false);
}

void Font::draw( const char* str, float x, float y, int color, bool darken )
{
#ifdef USE_VBO
	drawSlow(str, x, y, color, darken);
#endif
}

void Font::draw( const std::string& str, float x, float y, int color, bool darken )
{
#ifdef USE_VBO
	drawSlow(str, x, y, color, darken);
	return;
#endif

	if (str.empty()) return;

	if (darken) {
		int oldAlpha = color & 0xff000000;
		color = (color & 0xfcfcfc) >> 2;
		color += oldAlpha;
	}

	_textures->loadAndBindTexture(fontName);
	float r = ((color >> 16) & 0xff) / 255.0f;
	float g = ((color >> 8) & 0xff) / 255.0f;
	float b = ((color) & 0xff) / 255.0f;
	float a = ((color >> 24) & 0xff) / 255.0f;
	if (a == 0) a = 1;
	glColor4f2(r, g, b, a);

	static const std::string hex("0123456789abcdef");

	index = 0;
	glPushMatrix2();
	glTranslatef2((GLfloat)x, (GLfloat)y, 0.0f);
	for (unsigned int i = 0; i < str.length(); i++) {
		while (str.length() > i + 1 && str[i] == '\xa7') {
			int cc = hex.find((char)tolower(str[i + 1]));
			if (cc < 0 || cc > 15) cc = 15;
			lists[index++] = listPos + 256 + cc + (darken ? 16 : 0);

			if (index == 1024) {
				count = index;
				index = 0;
#ifndef USE_VBO
				glCallLists(count, GL_UNSIGNED_INT, lists);
#endif
				count = 1024;
			}

			i += 2;
		}

		if (i < str.length()) {
			//int ch = SharedConstants.acceptableLetters.indexOf(str.charAt(i));
			char ch = str[i];
			if (ch >= 0) {
				//ib.put(listPos + ch + 32);
				lists[index++] = listPos + ch;
			}
		}

		if (index == 1024) {
			count = index;
			index = 0;
#ifndef USE_VBO
			glCallLists(count, GL_UNSIGNED_INT, lists);
#endif
			count = 1024;
		}
	}
	count = index;
	index = 0;
#ifndef USE_VBO
	glCallLists(count, GL_UNSIGNED_INT, lists);
#endif
	glPopMatrix2();
}

int Font::width( const std::string& str )
{
	int maxLen = 0;
	int len = 0;

	for (size_t i = 0; i < str.length(); ) {
		int cp = nextCodepoint(str, i);
		if (cp == 0xa7) {
			if (i < str.length()) ++i;
		} else if (cp == '\n') {
			if (len > maxLen) maxLen = len;
			len = 0;
		} else {
			len += cp < 256 ? charWidths[cp] : glyph(cp).advance;
		}
	}
	return maxLen>len? maxLen : len;
}

int Font::height( const std::string& str ) {
	int h = 0;
	bool hasLine = false;
	for (unsigned int i = 0; i < str.length(); ++i) {
		if (str[i] == '\n') hasLine = true;
		else {
			if (hasLine) h += lineHeight;
			hasLine = false;
		}
	}
	return h;
}

std::string Font::sanitize( const std::string& str )
{
	std::string out;
	for (size_t i = 0; i < str.length(); ) {
		size_t start = i;
		if (nextCodepoint(str, i) == 0xa7) {
			if (i < str.length()) ++i;
		} else {
			out.append(str, start, i - start);
		}
	}
	return out;
}

void Font::drawWordWrap( const std::string& str, float x, float y, float w, int col )
{
	// 英文按单词换行，中文可在任意字符处换行
	std::string line, word;
	for (size_t i = 0; i <= str.size(); ) {
		size_t start = i;
		int cp = i < str.size() ? nextCodepoint(str, i) : (++i, ' ');
		bool space = cp == ' ' || cp == '\n' || cp == '\t' || cp == '\r';
		if (!space && cp < 128) { word.append(str, start, i - start); continue; }

		std::string parts[2] = { word, space ? std::string() : str.substr(start, i - start) };
		word.clear();
		for (int k = 0; k < 2; ++k) {
			if (parts[k].empty()) continue;
			if (!line.empty() && width(line + parts[k]) > w) {
				drawShadow(line, x, y, col);
				y += lineHeight;
				line.clear();
			}
			line += parts[k];
		}
		if (space && !line.empty()) line += ' ';
	}
	if (!line.empty()) drawShadow(line, x, y, col);
}

void Font::drawSlow( const std::string& str, float x, float y, int color, bool darken /*= false*/ ) {
	drawSlow(str.c_str(), x, y, color, darken);
}
void Font::drawSlow( const char* str, float x, float y, int color, bool darken /*= false*/ )
{
	if (!str) return;

	if (darken) {
		int oldAlpha = color & 0xff000000;
		color = (color & 0xfcfcfc) >> 2;
		color += oldAlpha;
	}

	_textures->loadAndBindTexture(fontName);

	Tesselator& t = Tesselator::instance;
	t.begin();
	int alpha = (0xff000000 & color) >> 24;
	if (!alpha) alpha = 0xff;
	t.color((color >> 16) & 0xff, (color >> 8) & 0xff, color & 0xff, alpha);
	
	t.addOffset((float)x, (float)y, 0);
	float xOffset = 0;
	float yOffset = 0;

	const std::string text(str);
	struct Wide { int cp; float x, y; };
	std::vector<Wide> wide;
	for (size_t i = 0; i < text.size(); ) {
		int cp = nextCodepoint(text, i);
		if (cp == '\n') {
			xOffset = 0;
			yOffset += lineHeight;
		} else if (cp < 128) {
			buildChar((unsigned char)cp, xOffset, yOffset);
			xOffset += fcharWidths[cp];
		} else if (cp == 0xa7) {
			if (i < text.size()) ++i;
		} else {
			Wide w = { cp, xOffset, yOffset };
			wide.push_back(w);
			xOffset += glyph(cp).advance;
		}
	}
	t.draw();

	// 非 ASCII 字符（中文等）逐个用自己的贴图绘制
	for (size_t i = 0; i < wide.size(); ++i) {
		const Glyph& g = glyph(wide[i].cp);
		if (!g.texture) continue;
		glBindTexture(GL_TEXTURE_2D, g.texture);
		float x0 = wide[i].x, y0 = wide[i].y - 1;
		t.begin();
		t.color((color >> 16) & 0xff, (color >> 8) & 0xff, color & 0xff, alpha);
		t.vertexUV(x0,     y0 + 9, 0, 0, 1);
		t.vertexUV(x0 + 9, y0 + 9, 0, 1, 1);
		t.vertexUV(x0 + 9, y0,     0, 1, 0);
		t.vertexUV(x0,     y0,     0, 0, 0);
		t.draw();
	}
	if (!wide.empty())
		_textures->invalidateBinding();
		_textures->loadAndBindTexture(fontName);
	t.addOffset(-(float)x, -(float)y, 0);
}

void Font::buildChar( unsigned char i, float x /*= 0*/, float y /*=0*/ )
{
	Tesselator& t = Tesselator::instance;

	//i -= _charOffset;
	//int ix = (i % _cols) * 8 + _x;
	//int iy = (i / _cols) * 8 + _y;
	float ix = (float)((i & 15) * 8);
	float iy = (float)((i >> 4) * 8);
	float s = 7.99f;

	float uo = (0.0f) / 128.0f;
	float vo = (0.0f) / 128.0f;

	t.vertexUV(x, y + s, 0, ix / 128.0f + uo, (iy + s) / 128.0f + vo);
	t.vertexUV(x + s, y + s, 0, (ix + s) / 128.0f + uo, (iy + s) / 128.0f + vo);
	t.vertexUV(x + s, y, 0, (ix + s) / 128.0f + uo, iy / 128.0f + vo);
	t.vertexUV(x, y, 0, ix / 128.0f + uo, iy / 128.0f + vo);
}

