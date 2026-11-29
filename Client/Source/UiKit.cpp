#define NOMINMAX
#include <windows.h>
#include "UiKit.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>

// =============================================================================
// UiKit 구현 (11/27 권정혁) - 시안 화면을 런타임 값으로 그리는 공용 도구
// =============================================================================

namespace
{
	int   g_scrW = 1920, g_scrH = 1080;
	glm::vec2 g_mouse{ -1000.0f, -1000.0f };

	struct Hit { int id; UiRect r; };
	std::vector<Hit> g_hits;

	float ScaleX() { return g_scrW > 0 ? static_cast<float>(g_scrW) / UI_W : 1.0f; }
	float ScaleY() { return g_scrH > 0 ? static_cast<float>(g_scrH) / UI_H : 1.0f; }

	// ---- 글꼴·글자 텍스처 캐시 ----
	struct TextTex
	{
		GLuint   tex = 0;
		int      w = 0, h = 0;     // 실제 픽셀 크기
		unsigned lastUse = 0;
	};
	std::unordered_map<std::wstring, TextTex> g_texts;
	std::unordered_map<int, HFONT> g_fonts;
	unsigned g_useCounter = 0;
	constexpr std::size_t TEXT_CACHE_LIMIT = 400;   // 숫자처럼 매 초 바뀌는 글자가 쌓이지 않게

	HFONT GetFont(UiFont font, int px)
	{
		const int key = static_cast<int>(font) * 10000 + px;
		auto it = g_fonts.find(key);
		if (it != g_fonts.end())
			return it->second;
		const wchar_t* face = (font == UiFont::Symbol) ? L"Segoe UI Symbol" : L"Malgun Gothic";
		const int weight = (font == UiFont::Regular) ? FW_NORMAL : FW_BOLD;
		HFONT f = CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
			OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
		g_fonts[key] = f;
		return f;
	}

	int PixelSize(float designSize)
	{
		return (std::max)(6, static_cast<int>(std::lround(designSize * ScaleY())));
	}

	// GDI 로 흰 글자를 그린 뒤 밝기를 알파로 쓰는 RGBA 텍스처를 만든다 (색은 그릴 때 glColor 로)
	TextTex MakeText(const std::wstring& text, UiFont font, int px)
	{
		TextTex out;
		HDC dc = CreateCompatibleDC(nullptr);
		if (!dc)
			return out;
		HGDIOBJ oldFont = SelectObject(dc, GetFont(font, px));

		SIZE sz{};
		GetTextExtentPoint32W(dc, text.c_str(), static_cast<int>(text.size()), &sz);
		const int pad = (std::max)(2, px / 8);              // 굵은 글자 끝이 잘리지 않게
		const int w = (std::max)(1, static_cast<int>(sz.cx) + pad * 2);
		const int h = (std::max)(1, static_cast<int>(sz.cy) + pad);

		BITMAPINFO bi{};
		bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
		bi.bmiHeader.biWidth = w;
		bi.bmiHeader.biHeight = -h;                          // 위 → 아래 순서
		bi.bmiHeader.biPlanes = 1;
		bi.bmiHeader.biBitCount = 32;
		bi.bmiHeader.biCompression = BI_RGB;
		void* bits = nullptr;
		HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
		if (bmp && bits)
		{
			HGDIOBJ oldBmp = SelectObject(dc, bmp);
			std::memset(bits, 0, static_cast<std::size_t>(w) * h * 4);
			SetBkMode(dc, TRANSPARENT);
			SetTextColor(dc, RGB(255, 255, 255));
			TextOutW(dc, pad, pad / 2, text.c_str(), static_cast<int>(text.size()));
			GdiFlush();

			std::vector<unsigned char> rgba(static_cast<std::size_t>(w) * h * 4);
			const unsigned char* src = static_cast<const unsigned char*>(bits);
			for (int i = 0; i < w * h; ++i)
			{
				const unsigned char a = (std::max)({ src[i * 4 + 0], src[i * 4 + 1], src[i * 4 + 2] });
				rgba[i * 4 + 0] = 255;
				rgba[i * 4 + 1] = 255;
				rgba[i * 4 + 2] = 255;
				rgba[i * 4 + 3] = a;
			}

			glGenTextures(1, &out.tex);
			glBindTexture(GL_TEXTURE_2D, out.tex);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
			glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
			glBindTexture(GL_TEXTURE_2D, 0);
			out.w = w;
			out.h = h;

			SelectObject(dc, oldBmp);
			DeleteObject(bmp);
		}
		SelectObject(dc, oldFont);
		DeleteDC(dc);
		return out;
	}

	void TrimCache()
	{
		if (g_texts.size() <= TEXT_CACHE_LIMIT)
			return;
		const unsigned keepAfter = g_useCounter > 600 ? g_useCounter - 600 : 0;
		for (auto it = g_texts.begin(); it != g_texts.end();)
		{
			if (it->second.lastUse < keepAfter)
			{
				glDeleteTextures(1, &it->second.tex);
				it = g_texts.erase(it);
			}
			else
				++it;
		}
	}

	const TextTex* GetText(const std::wstring& text, UiFont font, int px)
	{
		std::wstring key = std::to_wstring(static_cast<int>(font)) + L'|' + std::to_wstring(px) + L'|' + text;
		auto it = g_texts.find(key);
		if (it == g_texts.end())
		{
			TrimCache();
			it = g_texts.emplace(std::move(key), MakeText(text, font, px)).first;
		}
		it->second.lastUse = ++g_useCounter;
		return it->second.tex ? &it->second : nullptr;
	}

	void DrawTextQuad(const TextTex& t, float x, float yCenter, const glm::vec4& c, UiAlign align)
	{
		const float w = t.w / ScaleX();
		const float h = t.h / ScaleY();
		float x0 = x;
		if (align == UiAlign::Center) x0 = x - w * 0.5f;
		else if (align == UiAlign::Right) x0 = x - w;
		const float y0 = yCenter - h * 0.5f;

		glEnable(GL_TEXTURE_2D);
		glBindTexture(GL_TEXTURE_2D, t.tex);
		glColor4f(c.r, c.g, c.b, c.a);
		glBegin(GL_QUADS);
		glTexCoord2f(0, 0); glVertex2f(x0, y0);
		glTexCoord2f(1, 0); glVertex2f(x0 + w, y0);
		glTexCoord2f(1, 1); glVertex2f(x0 + w, y0 + h);
		glTexCoord2f(0, 1); glVertex2f(x0, y0 + h);
		glEnd();
		glBindTexture(GL_TEXTURE_2D, 0);
		glDisable(GL_TEXTURE_2D);
	}

	void Color(const glm::vec4& c) { glColor4f(c.r, c.g, c.b, c.a); }
}

// =============================================================================
// 프레임
// =============================================================================
void UiBegin(int scrW, int scrH)
{
	g_scrW = scrW;
	g_scrH = scrH;
	glUseProgram(0);
	glBindVertexArray(0);
	glActiveTexture(GL_TEXTURE0);           // 3D 그리기가 다른 텍스처 칸을 남겨 둘 수 있음
	glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LINE_BIT | GL_COLOR_BUFFER_BIT);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_CULL_FACE);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(0, UI_W, UI_H, 0, -1, 1);      // 왼쪽 위 원점, 설계 해상도
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();
}

void UiEnd()
{
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glMatrixMode(GL_MODELVIEW);
	glPopAttrib();
	glColor4f(1, 1, 1, 1);
}

// =============================================================================
// 마우스·버튼 영역
// =============================================================================
void UiSetMouse(int winX, int winY, int scrW, int scrH)
{
	if (scrW <= 0 || scrH <= 0)
		return;
	g_mouse = { winX * UI_W / scrW, winY * UI_H / scrH };
}

glm::vec2 UiMouse() { return g_mouse; }
void UiClearHits() { g_hits.clear(); }
void UiAddHit(int id, const UiRect& r) { g_hits.push_back({ id, r }); }
bool UiIsHover(const UiRect& r) { return r.Contains(g_mouse.x, g_mouse.y); }

int UiHitTest(int winX, int winY, int scrW, int scrH)
{
	if (scrW <= 0 || scrH <= 0)
		return 0;
	const float x = winX * UI_W / scrW;
	const float y = winY * UI_H / scrH;
	for (auto it = g_hits.rbegin(); it != g_hits.rend(); ++it)   // 나중에 그린(위에 있는) 것부터
		if (it->r.Contains(x, y))
			return it->id;
	return 0;
}

// =============================================================================
// 도형
// =============================================================================
void UiImage(GLuint tex, const UiRect& r, float alpha)
{
	if (tex == 0)
	{
		UiFill(r, glm::vec4(0.1f, 0.1f, 0.12f, alpha));
		return;
	}
	glEnable(GL_TEXTURE_2D);
	glBindTexture(GL_TEXTURE_2D, tex);
	glColor4f(1, 1, 1, alpha);
	glBegin(GL_QUADS);                      // BMP 는 아래 줄부터 저장 → 위쪽이 t=1
	glTexCoord2f(0, 1); glVertex2f(r.x, r.y);
	glTexCoord2f(1, 1); glVertex2f(r.x + r.w, r.y);
	glTexCoord2f(1, 0); glVertex2f(r.x + r.w, r.y + r.h);
	glTexCoord2f(0, 0); glVertex2f(r.x, r.y + r.h);
	glEnd();
	glBindTexture(GL_TEXTURE_2D, 0);
	glDisable(GL_TEXTURE_2D);
}

void UiFill(const UiRect& r, const glm::vec4& c)
{
	Color(c);
	glBegin(GL_QUADS);
	glVertex2f(r.x, r.y);
	glVertex2f(r.x + r.w, r.y);
	glVertex2f(r.x + r.w, r.y + r.h);
	glVertex2f(r.x, r.y + r.h);
	glEnd();
}

void UiFillV(const UiRect& r, const glm::vec4& top, const glm::vec4& bottom)
{
	glBegin(GL_QUADS);
	Color(top);    glVertex2f(r.x, r.y);
	glVertex2f(r.x + r.w, r.y);
	Color(bottom); glVertex2f(r.x + r.w, r.y + r.h);
	glVertex2f(r.x, r.y + r.h);
	glEnd();
}

void UiPoly(const std::vector<glm::vec2>& pts, const glm::vec4& c)
{
	Color(c);
	glBegin(GL_POLYGON);
	for (const auto& p : pts) glVertex2f(p.x, p.y);
	glEnd();
}

void UiPolyV(const std::vector<glm::vec2>& pts, float yTop, float yBottom,
	const glm::vec4& top, const glm::vec4& bottom)
{
	const float span = (yBottom - yTop) != 0.0f ? (yBottom - yTop) : 1.0f;
	glBegin(GL_POLYGON);
	for (const auto& p : pts)
	{
		const float t = std::clamp((p.y - yTop) / span, 0.0f, 1.0f);
		Color(top + (bottom - top) * t);
		glVertex2f(p.x, p.y);
	}
	glEnd();
}

void UiLine(const std::vector<glm::vec2>& pts, const glm::vec4& c, float width, bool closed)
{
	glLineWidth((std::max)(1.0f, width * ScaleY()));
	Color(c);
	glBegin(closed ? GL_LINE_LOOP : GL_LINE_STRIP);
	for (const auto& p : pts) glVertex2f(p.x, p.y);
	glEnd();
	glLineWidth(1.0f);
}

void UiCircle(float cx, float cy, float r, const glm::vec4& c, int seg)
{
	Color(c);
	glBegin(GL_TRIANGLE_FAN);
	glVertex2f(cx, cy);
	for (int i = 0; i <= seg; ++i)
	{
		const float a = 6.2831853f * i / seg;
		glVertex2f(cx + std::cos(a) * r, cy + std::sin(a) * r);
	}
	glEnd();
}

void UiRing(float cx, float cy, float r, const glm::vec4& c, float width, float fromDeg, float toDeg, int seg)
{
	Color(c);
	const float r0 = r - width * 0.5f, r1 = r + width * 0.5f;
	glBegin(GL_TRIANGLE_STRIP);
	for (int i = 0; i <= seg; ++i)
	{
		const float a = (fromDeg + (toDeg - fromDeg) * i / seg) * 0.0174533f;
		const float s = std::sin(a), co = std::cos(a);
		glVertex2f(cx + s * r0, cy - co * r0);     // 0도 = 위쪽, 시계 방향
		glVertex2f(cx + s * r1, cy - co * r1);
	}
	glEnd();
}

std::vector<glm::vec2> UiChamfer(const UiRect& r, float cut)
{
	return {
		{ r.x + cut, r.y }, { r.x + r.w, r.y }, { r.x + r.w, r.y + r.h - cut },
		{ r.x + r.w - cut, r.y + r.h }, { r.x, r.y + r.h }, { r.x, r.y + cut } };
}

std::vector<glm::vec2> UiHexButton(const UiRect& r, float tip)
{
	const float cy = r.y + r.h * 0.5f;
	return {
		{ r.x + tip, r.y }, { r.x + r.w - tip, r.y }, { r.x + r.w, cy },
		{ r.x + r.w - tip, r.y + r.h }, { r.x + tip, r.y + r.h }, { r.x, cy } };
}

// =============================================================================
// 글자
// =============================================================================
void UiText(float x, float yCenter, const std::wstring& text, float size, const glm::vec4& color,
	UiAlign align, UiFont font, bool shadow)
{
	if (text.empty())
		return;
	const TextTex* t = GetText(text, font, PixelSize(size));
	if (!t)
		return;
	if (shadow)
	{
		const float off = (std::max)(1.5f, size * 0.05f);
		DrawTextQuad(*t, x + off, yCenter + off, glm::vec4(0, 0, 0, 0.65f * color.a), align);
	}
	DrawTextQuad(*t, x, yCenter, color, align);
}

float UiTextWidth(const std::wstring& text, float size, UiFont font)
{
	if (text.empty())
		return 0.0f;
	const TextTex* t = GetText(text, font, PixelSize(size));
	return t ? t->w / ScaleX() : 0.0f;
}

std::wstring UiWiden(const std::string& s)
{
	if (s.empty())
		return std::wstring();
	const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
	if (n <= 0)
		return std::wstring(s.begin(), s.end());
	std::wstring out(static_cast<std::size_t>(n), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), &out[0], n);
	return out;
}

void UiRelease()
{
	for (auto& entry : g_texts)
		glDeleteTextures(1, &entry.second.tex);
	g_texts.clear();
	for (auto& entry : g_fonts)
		DeleteObject(entry.second);
	g_fonts.clear();
}
