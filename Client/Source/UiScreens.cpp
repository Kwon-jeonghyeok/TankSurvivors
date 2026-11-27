#include "UiScreens.h"

#include <cmath>
#include <cstdio>
#include <string>

// =============================================================================
// UiScreens 구현 (11/27 권정혁)
//   좌표는 시안 PNG 를 1920x1080 으로 맞춘 위치 (UiKit 설계 좌표)
// =============================================================================

namespace
{
	const glm::vec4 WHITE(0.96f, 0.95f, 0.92f, 1.0f);
	const glm::vec4 GOLD(1.0f, 0.77f, 0.22f, 1.0f);
	const glm::vec4 RED(0.88f, 0.17f, 0.14f, 1.0f);
	const glm::vec4 DARK_TEXT(0.17f, 0.10f, 0.03f, 1.0f);
	const glm::vec4 PANEL_TOP(0.11f, 0.11f, 0.12f, 0.93f);
	const glm::vec4 PANEL_BOTTOM(0.06f, 0.06f, 0.07f, 0.95f);
	const glm::vec4 PANEL_BORDER(0.62f, 0.62f, 0.64f, 0.85f);

	std::wstring FormatTime(float seconds)
	{
		const int total = seconds > 0.0f ? static_cast<int>(seconds) : 0;
		wchar_t buf[32];
		if (total >= 3600)
			swprintf_s(buf, L"%d:%02d:%02d", total / 3600, (total / 60) % 60, total % 60);
		else
			swprintf_s(buf, L"%02d:%02d", total / 60, total % 60);
		return buf;
	}

	std::wstring FormatCount(std::uint32_t n)
	{
		std::wstring digits = std::to_wstring(n);
		std::wstring out;
		for (std::size_t i = 0; i < digits.size(); ++i)
		{
			if (i > 0 && (digits.size() - i) % 3 == 0)
				out += L',';
			out += digits[i];
		}
		return out;
	}

	// 주황 버튼 (시안의 '로비로'·'게임 시작'·'출격')
	void DrawPrimaryButton(int id, const UiRect& r, const std::wstring& label, float textSize)
	{
		const bool hover = UiIsHover(r);
		const auto shape = UiHexButton(r, r.h * 0.30f);
		const auto glow = UiHexButton({ r.x - 6, r.y - 6, r.w + 12, r.h + 12 }, (r.h + 12) * 0.30f);
		UiPoly(glow, glm::vec4(1.0f, 0.62f, 0.10f, hover ? 0.35f : 0.18f));
		UiPolyV(shape, r.y, r.y + r.h,
			hover ? glm::vec4(1.0f, 0.88f, 0.42f, 1.0f) : glm::vec4(1.0f, 0.80f, 0.26f, 1.0f),
			hover ? glm::vec4(1.0f, 0.68f, 0.16f, 1.0f) : glm::vec4(0.96f, 0.58f, 0.08f, 1.0f));
		UiLine(shape, glm::vec4(1.0f, 0.93f, 0.62f, 0.95f), 3.0f, true);
		UiText(r.x + r.w * 0.5f, r.y + r.h * 0.5f, label, textSize, DARK_TEXT, UiAlign::Center, UiFont::Bold, false);
		UiAddHit(id, r);
	}

	// 기록 패널 아이콘 (시안: 시계 / 해골 / 갈매기 두 개)
	void IconClock(float cx, float cy)
	{
		UiRing(cx, cy + 2, 17, GOLD, 4.0f);
		UiFill({ cx - 5, cy - 22, 10, 5 }, GOLD);                                    // 위 꼭지
		UiLine({ { cx, cy + 2 }, { cx, cy - 8 } }, GOLD, 3.0f, false);              // 분침
		UiLine({ { cx, cy + 2 }, { cx + 8, cy + 6 } }, GOLD, 3.0f, false);          // 시침
	}

	void IconSkull(float cx, float cy)
	{
		UiText(cx, cy, L"☠", 40, GOLD, UiAlign::Center, UiFont::Symbol, false);
	}

	void IconChevrons(float cx, float cy)
	{
		for (int i = 0; i < 2; ++i)
		{
			const float y = cy - 4 + i * 12;
			UiPoly({ { cx - 16, y + 6 }, { cx, y - 8 }, { cx + 16, y + 6 }, { cx + 16, y + 12 }, { cx, y - 2 }, { cx - 16, y + 12 } }, GOLD);
		}
	}

	// 머리글 뒤의 빗금 3개 (시안 '///')
	void Slashes(float x, float yc, const glm::vec4& c)
	{
		for (int i = 0; i < 3; ++i)
		{
			const float x0 = x + i * 24.0f;
			UiPoly({ { x0 + 10, yc - 13 }, { x0 + 22, yc - 13 }, { x0 + 12, yc + 13 }, { x0, yc + 13 } }, c);
		}
	}
}

// =============================================================================
// 결과 화면 (03_clear.png / 05_failure.png)
//   제목·휘장·탱크는 배경 그림, 기록 패널과 버튼은 여기서 그린다 (클리어·실패가 같은 배치)
// =============================================================================
void UiDrawResult(GLuint background, const UiResultView& v, int scrW, int scrH)
{
	UiBegin(scrW, scrH);
	UiClearHits();
	UiImage(background, { 0, 0, UI_W, UI_H });

	const glm::vec4 accent = v.clear ? GOLD : RED;

	// ---- 기록 패널 ----
	const UiRect panel{ 1080, 402, 746, 366 };
	const auto shape = UiChamfer(panel, 22);
	UiPolyV(shape, panel.y, panel.y + panel.h, PANEL_TOP, PANEL_BOTTOM);
	UiLine(shape, PANEL_BORDER, 2.0f, true);

	const std::wstring header = v.clear ? L"임무 완료" : L"전투 기록";
	const float headerY = panel.y + 50;
	UiText(panel.x + 40, headerY, header, 40, GOLD, UiAlign::Left, UiFont::Bold);
	Slashes(panel.x + 40 + UiTextWidth(header, 40) + 18, headerY, accent);
	UiLine({ { panel.x + 24, panel.y + 92 }, { panel.x + panel.w - 24, panel.y + 92 } },
		glm::vec4(accent.r, accent.g, accent.b, 0.55f), 2.0f, false);

	struct Row { int icon; std::wstring label; std::wstring value; };
	std::vector<Row> rows;
	if (v.hasTime)  rows.push_back({ 0, v.clear ? L"플레이 시간" : L"생존 시간", FormatTime(v.seconds) });
	if (v.hasKills) rows.push_back({ 1, L"처치한 적", FormatCount(v.kills) });
	if (v.hasLevel)
	{
		wchar_t buf[16];
		swprintf_s(buf, L"Lv. %02d", v.level);
		rows.push_back({ 2, L"도달 레벨", buf });
	}

	float y = panel.y + 150;
	for (std::size_t i = 0; i < rows.size(); ++i)
	{
		const Row& row = rows[i];
		const float iconX = panel.x + 78;
		if (row.icon == 0) IconClock(iconX, y);
		else if (row.icon == 1) IconSkull(iconX, y);
		else IconChevrons(iconX, y);
		UiText(panel.x + 130, y, row.label, 34, WHITE, UiAlign::Left, UiFont::Regular);
		UiText(panel.x + panel.w - 50, y, row.value, 46, WHITE, UiAlign::Right, UiFont::Bold);
		if (i + 1 < rows.size())
			UiLine({ { panel.x + 30, y + 40 }, { panel.x + panel.w - 30, y + 40 } },
				glm::vec4(1, 1, 1, 0.12f), 1.5f, false);
		y += 80;
	}
	if (rows.empty())
		UiText(panel.x + panel.w * 0.5f, panel.y + 230, L"기록 없음", 32, glm::vec4(1, 1, 1, 0.6f), UiAlign::Center);

	// ---- 복귀 버튼 (Space 와 같은 동작) ----
	const UiRect button{ 1222, 812, 474, 112 };
	DrawPrimaryButton(UI_BTN_RESULT_RETURN, button, v.toLobby ? L"←  로비로" : L"←  메인으로", 48);
	UiText(button.x + button.w * 0.5f, 960, L"SPACE  복귀        Q  종료", 22,
		glm::vec4(1, 1, 1, 0.72f), UiAlign::Center, UiFont::Regular);

	UiEnd();
}
