#include "UiScreens.h"

#include <cmath>
#include <cstdio>
#include <string>
#include <algorithm>
#include "Game/Progression.h"   // GAME_MAX_LEVEL, GAME_LEVEL_XP_TOTAL (서버와 같은 표)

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
	const glm::vec4 XP_CYAN_UI(0.30f, 0.86f, 0.95f, 1.0f);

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

// =============================================================================
// 전투 HUD (04_combat_hud.png)
//   왼쪽 아래 HP(초록) / 아래 가운데 레벨·경험치(청록) / 오른쪽 아래 대시(주황) / 위 가운데 보스 HP(빨강)
//   화면 가운데(조준 시야)는 비워 둔다
// =============================================================================
namespace
{
	const glm::vec4 HUD_FILL_TOP(0.08f, 0.09f, 0.10f, 0.82f);
	const glm::vec4 HUD_FILL_BOTTOM(0.04f, 0.05f, 0.06f, 0.88f);
	const glm::vec4 HUD_BORDER(0.55f, 0.58f, 0.62f, 0.75f);
	const glm::vec4 HP_GREEN(0.42f, 0.86f, 0.30f, 1.0f);
	const glm::vec4 XP_CYAN(0.30f, 0.86f, 0.95f, 1.0f);
	const glm::vec4 DASH_ORANGE(1.0f, 0.66f, 0.12f, 1.0f);
	const glm::vec4 BOSS_RED(0.90f, 0.20f, 0.18f, 1.0f);

	void HudPanel(const UiRect& r, const glm::vec4& border, float cut = 14.0f)
	{
		const auto shape = UiChamfer(r, cut);
		UiPolyV(shape, r.y, r.y + r.h, HUD_FILL_TOP, HUD_FILL_BOTTOM);
		UiLine(shape, border, 2.0f, true);
	}

	// 게이지: 어두운 홈 + 비율만큼 채움 (윗부분을 조금 밝게)
	void Gauge(const UiRect& r, float ratio, const glm::vec4& c)
	{
		ratio = std::clamp(ratio, 0.0f, 1.0f);
		UiFill(r, glm::vec4(0.0f, 0.0f, 0.0f, 0.55f));
		if (ratio > 0.0f)
		{
			const UiRect f{ r.x, r.y, r.w * ratio, r.h };
			UiFillV(f, glm::vec4((std::min)(1.0f, c.r + 0.25f), (std::min)(1.0f, c.g + 0.15f), (std::min)(1.0f, c.b + 0.15f), 1.0f), c);
		}
		UiLine(UiChamfer(r, 0), glm::vec4(1, 1, 1, 0.18f), 1.0f, true);
	}

	float SafeRatio(float a, float b) { return b > 0.0f ? a / b : 0.0f; }

	void HudHp(const UiHudView& v)
	{
		const UiRect panel{ 28, 962, 560, 90 };
		HudPanel(panel, HUD_BORDER);
		// 초록 십자 아이콘
		const float cx = panel.x + 42, cy = panel.y + 34;
		UiCircle(cx, cy, 18, HP_GREEN);
		UiFill({ cx - 9, cy - 3, 18, 6 }, glm::vec4(0.05f, 0.12f, 0.04f, 1));
		UiFill({ cx - 3, cy - 9, 6, 18 }, glm::vec4(0.05f, 0.12f, 0.04f, 1));

		const int hp = static_cast<int>(std::ceil((std::max)(0.0f, v.hp)));
		const int maxHp = static_cast<int>(std::ceil((std::max)(0.0f, v.maxHp)));
		UiText(panel.x + 76, cy, L"HP", 34, WHITE, UiAlign::Left, UiFont::Bold);
		const std::wstring cur = std::to_wstring(hp);
		const float curX = panel.x + 76 + UiTextWidth(L"HP", 34) + 12;
		UiText(curX, cy, cur, 34, HP_GREEN, UiAlign::Left, UiFont::Bold);
		UiText(curX + UiTextWidth(cur, 34), cy, L"/" + std::to_wstring(maxHp), 34, WHITE, UiAlign::Left, UiFont::Bold);

		Gauge({ panel.x + 24, panel.y + 62, panel.w - 48, 14 }, SafeRatio(v.hp, v.maxHp), HP_GREEN);
	}

	void HudXp(const UiHudView& v)
	{
		const UiRect panel{ 640, 984, 640, 62 };
		HudPanel(panel, glm::vec4(XP_CYAN.r, XP_CYAN.g, XP_CYAN.b, 0.55f), 12.0f);
		const float cy = panel.y + panel.h * 0.5f;

		const int level = std::clamp(v.level, 1, GAME_MAX_LEVEL);
		wchar_t lvBuf[16];
		swprintf_s(lvBuf, L"LV. %02d", level);
		UiText(panel.x + 24, cy, lvBuf, 30, glm::vec4(0.75f, 0.97f, 1.0f, 1.0f), UiAlign::Left, UiFont::Bold);

		float ratio = 1.0f;
		std::wstring right = L"MAX";
		if (level < GAME_MAX_LEVEL)
		{
			const int from = GAME_LEVEL_XP_TOTAL[level];
			const int to = GAME_LEVEL_XP_TOTAL[level + 1];
			const int cur = std::clamp(v.xp - from, 0, to - from);
			ratio = SafeRatio(static_cast<float>(cur), static_cast<float>(to - from));
			right = L"XP " + std::to_wstring(cur) + L"/" + std::to_wstring(to - from);   // 현재 레벨 구간
		}
		Gauge({ panel.x + 150, cy - 9, 330, 18 }, ratio, XP_CYAN);
		UiText(panel.x + panel.w - 22, cy, right, 24, WHITE, UiAlign::Right, UiFont::Bold);
	}

	void HudDash(const UiHudView& v)
	{
		const UiRect panel{ 1612, 958, 282, 92 };
		const bool locked = v.dashMaxCharges <= 0;
		const bool empty = !locked && v.dashCharges <= 0;
		const glm::vec4 border = locked ? glm::vec4(0.5f, 0.5f, 0.52f, 0.7f) : DASH_ORANGE;
		HudPanel(panel, border, 16.0f);

		// >> 아이콘
		const float cx = panel.x + 44, cy = panel.y + 36;
		const glm::vec4 iconC = locked ? glm::vec4(0.5f, 0.5f, 0.52f, 1) : DASH_ORANGE;
		for (int i = 0; i < 2; ++i)
		{
			const float x = cx - 14 + i * 14;
			UiPoly({ { x, cy - 14 }, { x + 8, cy - 14 }, { x + 20, cy }, { x + 8, cy + 14 }, { x, cy + 14 }, { x + 12, cy } }, iconC);
		}

		std::wstring label;
		glm::vec4 labelC = WHITE;
		if (locked) { label = L"대시 없음"; labelC = glm::vec4(0.65f, 0.65f, 0.68f, 1); }
		else if (empty) { label = L"충전 중"; labelC = glm::vec4(1.0f, 0.82f, 0.5f, 1); }
		else label = L"대시 " + std::to_wstring(v.dashCharges) + L"/" + std::to_wstring(v.dashMaxCharges);
		UiText(panel.x + 80, cy, label, 30, labelC, UiAlign::Left, UiFont::Bold);
		UiText(panel.x + panel.w - 18, panel.y + 18, L"SHIFT", 16, glm::vec4(1, 1, 1, 0.55f), UiAlign::Right, UiFont::Bold, false);

		// 충전 칸 (남은 것 주황, 쓴 것 어둡게)
		if (!locked)
		{
			const int n = (std::min)(v.dashMaxCharges, 6);
			const float gap = 8, w = (panel.w - 100 - gap * (n - 1)) / n;
			for (int i = 0; i < n; ++i)
				UiFill({ panel.x + 80 + i * (w + gap), panel.y + 66, w, 10 },
					i < v.dashCharges ? DASH_ORANGE : glm::vec4(0.25f, 0.22f, 0.18f, 0.9f));
		}
	}

	void HudBoss(const UiHudView& v)
	{
		const UiRect panel{ 560, 20, 800, 78 };
		HudPanel(panel, glm::vec4(BOSS_RED.r, BOSS_RED.g, BOSS_RED.b, 0.7f), 16.0f);
		// 붉은 뿔 아이콘
		const float cx = panel.x + 48, cy = panel.y + 39;
		UiPoly({ { cx - 18, cy - 8 }, { cx - 22, cy - 26 }, { cx - 6, cy - 14 } }, BOSS_RED);
		UiPoly({ { cx + 18, cy - 8 }, { cx + 22, cy - 26 }, { cx + 6, cy - 14 } }, BOSS_RED);
		UiCircle(cx, cy, 18, BOSS_RED);
		UiFill({ cx - 10, cy - 4, 7, 5 }, glm::vec4(0.1f, 0.0f, 0.0f, 1));
		UiFill({ cx + 3, cy - 4, 7, 5 }, glm::vec4(0.1f, 0.0f, 0.0f, 1));

		const float ratio = std::clamp(SafeRatio(v.bossHp, v.bossMaxHp), 0.0f, 1.0f);
		UiText(panel.x + 90, panel.y + 24, L"보스", 26, WHITE, UiAlign::Left, UiFont::Bold);
		Gauge({ panel.x + 90, panel.y + 46, 560, 16 }, ratio, BOSS_RED);
		wchar_t pct[16];
		swprintf_s(pct, L"%d%%", static_cast<int>(std::ceil(ratio * 100.0f)));
		UiText(panel.x + panel.w - 28, panel.y + 42, pct, 34, WHITE, UiAlign::Right, UiFont::Bold);
	}

	void HudTimer(const UiHudView& v)
	{
		const UiRect panel{ 28, 24, 180, 56 };
		HudPanel(panel, HUD_BORDER, 10.0f);
		IconClock(panel.x + 34, panel.y + 26);
		UiText(panel.x + 64, panel.y + 28, FormatTime(v.time), 30, WHITE, UiAlign::Left, UiFont::Bold);
	}
}

void UiDrawHud(const UiHudView& v, int scrW, int scrH)
{
	UiBegin(scrW, scrH);
	HudTimer(v);
	if (v.hasBoss)
		HudBoss(v);
	HudHp(v);
	if (v.hasXp)
		HudXp(v);
	if (v.hasDash)
		HudDash(v);
	UiEnd();
}

// =============================================================================
// 메인 (01_main.png)
//   로고·탱크는 배경 그림. 왼쪽 세로 메뉴(게임 시작·설정·종료)와 작전 준비·조작 안내 패널을 그린다
//   모든 동작은 클릭 (Enter·Space·Esc 단축키 없음). 닉네임만 키보드로 입력
// =============================================================================
namespace
{
	const wchar_t* NoticeText(UiNotice n)
	{
		switch (n)
		{
		case UiNotice::NotConnected: return L"서버에 연결되지 않았습니다.";
		case UiNotice::NeedNickname: return L"닉네임을 먼저 입력해 주세요.";
		case UiNotice::InvalidServerIp: return L"서버 IP 형식 오류 (예: 127.0.0.1)";
		case UiNotice::DuplicateName: return L"이미 사용 중인 닉네임입니다. 다른 이름을 입력해 주세요.";
		case UiNotice::VersionMismatch: return L"서버와 버전이 다릅니다. 같은 버전으로 실행해 주세요.";
		case UiNotice::LobbyFull: return L"로비 정원이 가득 차 있어 접속을 종료했습니다.";
		case UiNotice::InvalidName: return L"잘못된 닉네임으로 접속이 거절됐습니다.";
		case UiNotice::InvalidSession: return L"접속 상태가 올바르지 않아 종료했습니다.";
		case UiNotice::ServerError: return L"서버 오류로 로비 입장을 처리하지 못했습니다.";
		case UiNotice::Disconnected: return L"서버와 연결이 끊겼어요. (인원 초과·버전 불일치·서버 종료)";
		case UiNotice::UdpNotReady:  return L"UDP 연결 중이에요. 잠시 후 다시 눌러 주세요.";
		case UiNotice::SoloStarting: return L"혼자 플레이를 준비하고 있어요... (서버 1인 판)";
		case UiNotice::TimedOut:     return L"서버 응답이 없어 연결을 끊었습니다. 다시 실행해 같은 닉네임으로 재접속할 수 있어요.";
		case UiNotice::LeftRound:    return L"진행 중인 판에서 나왔어요. 탱크는 판이 끝날 때까지 그 자리에 남아요.";
		default: return L"";
		}
	}

	// 어두운 버튼 (시안의 '설정'·'종료')
	void DrawSecondaryButton(int id, const UiRect& r, const std::wstring& label, float textSize, float textX = -1.0f)
	{
		const bool hover = UiIsHover(r);
		const auto shape = UiHexButton(r, r.h * 0.22f);
		UiPolyV(shape, r.y, r.y + r.h,
			hover ? glm::vec4(0.20f, 0.21f, 0.23f, 0.92f) : glm::vec4(0.13f, 0.14f, 0.15f, 0.88f),
			hover ? glm::vec4(0.12f, 0.12f, 0.13f, 0.95f) : glm::vec4(0.07f, 0.07f, 0.08f, 0.92f));
		UiLine(shape, hover ? glm::vec4(1.0f, 0.80f, 0.35f, 0.95f) : glm::vec4(0.72f, 0.72f, 0.75f, 0.85f), 2.5f, true);
		if (textX < 0.0f)
			UiText(r.x + r.w * 0.5f, r.y + r.h * 0.5f, label, textSize, WHITE, UiAlign::Center, UiFont::Bold);
		else
			UiText(textX, r.y + r.h * 0.5f, label, textSize, WHITE, UiAlign::Left, UiFont::Bold);
		UiAddHit(id, r);
	}

	void IconPlay(float cx, float cy, const glm::vec4& c)
	{
		UiPoly({ { cx - 12, cy - 18 }, { cx + 16, cy }, { cx - 12, cy + 18 } }, c);
	}

	void IconGear(float cx, float cy, const glm::vec4& c)
	{
		for (int i = 0; i < 8; ++i)
		{
			const float a = i * 0.785398f;
			const float s = std::sin(a), co = std::cos(a);
			auto P = [&](float along, float side) { return glm::vec2(cx + co * along - s * side, cy + s * along + co * side); };
			UiPoly({ P(12, -5), P(24, -5), P(24, 5), P(12, 5) }, c);
		}
		UiCircle(cx, cy, 17, c);
		UiCircle(cx, cy, 7, glm::vec4(0.1f, 0.1f, 0.11f, 1));
	}

	void IconPower(float cx, float cy, const glm::vec4& c)
	{
		UiRing(cx, cy, 18, c, 5.0f, 40.0f, 320.0f);
		UiFill({ cx - 2.5f, cy - 26, 5, 22 }, c);
	}

	void PanelBox(const UiRect& r, const std::wstring& title, const glm::vec4& accent)
	{
		const auto shape = UiChamfer(r, 22);
		UiPolyV(shape, r.y, r.y + r.h, PANEL_TOP, PANEL_BOTTOM);
		UiLine(shape, PANEL_BORDER, 2.0f, true);
		UiText(r.x + 40, r.y + 48, title, 40, GOLD, UiAlign::Left, UiFont::Bold);
		Slashes(r.x + 40 + UiTextWidth(title, 40) + 18, r.y + 48, accent);
		UiLine({ { r.x + 24, r.y + 88 }, { r.x + r.w - 24, r.y + 88 } },
			glm::vec4(accent.r, accent.g, accent.b, 0.55f), 2.0f, false);
	}

	void TitleMenu()
	{
		const UiRect start{ 118, 470, 580, 126 };
		DrawPrimaryButton(UI_BTN_MAIN_START, start, L"", 52);
		IconPlay(start.x + 105, start.y + start.h * 0.5f, DARK_TEXT);
		UiText(start.x + 150, start.y + start.h * 0.5f, L"게임 시작", 52, DARK_TEXT, UiAlign::Left, UiFont::Bold, false);

		const UiRect settings{ 118, 625, 555, 118 };
		DrawSecondaryButton(UI_BTN_MAIN_SETTINGS, settings, L"설정", 50, settings.x + 150);
		IconGear(settings.x + 100, settings.y + settings.h * 0.5f, WHITE);

		const UiRect quit{ 118, 772, 545, 118 };
		DrawSecondaryButton(UI_BTN_MAIN_QUIT, quit, L"종료", 50, quit.x + 150);
		IconPower(quit.x + 100, quit.y + quit.h * 0.5f + 3, WHITE);
	}

	void TitleInputField(int id, const UiRect& field, const std::string& value,
		bool active, const UiTitleView& v)
	{
		const bool editable = !v.busy;
		const bool focused = active && editable;
		const glm::vec4 border = focused ? XP_CYAN_UI : glm::vec4(1, 1, 1, 0.35f);
		UiFill(field, glm::vec4(0, 0, 0, 0.55f));
		UiLine(UiChamfer(field, 0), border, focused ? 2.5f : 1.5f, true);

		const std::wstring text = UiWiden(value);
		const float textX = field.x + 18;
		const float textY = field.y + field.h * 0.5f;
		const float textWidth = UiTextWidth(text, 30);
		if (focused && v.selectAll && !text.empty())
			UiFill({ textX - 2, textY - 18, textWidth + 4, 36 },
				glm::vec4(0.1f, 0.5f, 0.8f, 0.65f));

		UiText(textX, textY, text, 30,
			editable ? WHITE : glm::vec4(1, 1, 1, 0.55f), UiAlign::Left, UiFont::Bold, false);
		if (focused && v.caret && !v.selectAll)
			UiFill({ textX + textWidth + 2, field.y + 10, 3, field.h - 20 }, WHITE);

		if (editable)
			UiAddHit(id, field);
	}

	void TitleStart(const UiTitleView& v)
	{
		const UiRect panel{ 110, 430, 650, 620 };
		PanelBox(panel, L"작전 준비", GOLD);
		const glm::vec4 gray(1, 1, 1, 0.62f);

		UiText(panel.x + 44, panel.y + 120, L"서버 IP", 25, gray, UiAlign::Left, UiFont::Regular);
		UiText(panel.x + panel.w - 44, panel.y + 120, L"IPv4 예: 127.0.0.1", 18, gray,
			UiAlign::Right, UiFont::Regular, false);
		TitleInputField(UI_INPUT_SERVER_IP, { panel.x + 40, panel.y + 142, panel.w - 80, 50 },
			v.serverIp, v.activeInput == UiTitleInput::ServerIp, v);

		UiText(panel.x + 44, panel.y + 238, L"닉네임", 25, gray, UiAlign::Left, UiFont::Regular);
		UiText(panel.x + panel.w - 44, panel.y + 238, L"영문·숫자·_ - 최대 15자", 18, gray,
			UiAlign::Right, UiFont::Regular, false);
		TitleInputField(UI_INPUT_NICKNAME, { panel.x + 40, panel.y + 260, panel.w - 80, 50 },
			v.nickname, v.activeInput == UiTitleInput::Nickname, v);
		UiText(panel.x + 44, panel.y + 333, L"클릭 / Tab: 입력칸 이동    Ctrl+A: 전체 선택", 17, gray,
			UiAlign::Left, UiFont::Regular, false);

		const float sy = panel.y + 366;
		UiText(panel.x + 44, sy, UiWiden(v.server), 24, WHITE, UiAlign::Left, UiFont::Bold);
		const wchar_t* status = v.busy ?
			(v.connected ? L"입장 확인 중" : L"서버 연결 중") :
			(v.connected ? L"연결됨" : L"연결 안 됨");
		const glm::vec4 dot = v.busy ? GOLD :
			(v.connected ? glm::vec4(0.40f, 0.90f, 0.35f, 1) : glm::vec4(0.95f, 0.30f, 0.25f, 1));
		const float rx = panel.x + panel.w - 44;
		UiText(rx, sy, status, 24, dot, UiAlign::Right, UiFont::Bold);
		UiCircle(rx - UiTextWidth(status, 24) - 14, sy, 7, dot);

		if (v.notice != UiNotice::None)
			UiText(panel.x + 44, panel.y + 403, NoticeText(v.notice), 19,
				glm::vec4(1.0f, 0.55f, 0.35f, 1), UiAlign::Left, UiFont::Bold);

		DrawPrimaryButton(UI_BTN_JOIN_LOBBY, { panel.x + 40, panel.y + 435, panel.w - 80, 74 },
			v.busy ? L"접속 확인 중..." : L"로비 참가", 36);
		const float half = (panel.w - 80 - 20) * 0.5f;
		DrawSecondaryButton(UI_BTN_PLAY_SOLO, { panel.x + 40, panel.y + 530, half, 62 }, L"혼자 플레이", 28);
		DrawSecondaryButton(UI_BTN_BACK, { panel.x + 60 + half, panel.y + 530, half, 62 }, L"뒤로", 28);
	}

	void TitleControls()
	{
		const UiRect panel{ 110, 430, 650, 560 };
		PanelBox(panel, L"조작 안내", GOLD);
		struct KeyRow { const wchar_t* key; const wchar_t* action; };
		// [11/30] ESC 메뉴 추가, 전투 중 Q 종료 삭제 (종료는 ESC 메뉴의 '게임 종료')
		static const KeyRow rows[] = {
			{ L"W A S D", L"이동" },
			{ L"Space", L"점프" },
			{ L"마우스", L"카메라 회전 (조준은 자동)" },
			{ L"왼쪽 클릭", L"발사" },
			{ L"Shift", L"대시 (대시 증강 후)" },
			{ L"1 / 2 / 3", L"레벨업 증강 선택" },
			{ L"ESC", L"메뉴: 게임 재개·로비로 복귀·게임 종료" },
			{ L"Alt + 클릭", L"마우스 고정 켜기·끄기" },
			{ L"R / Enter", L"로비에서 준비 전환" },
			{ L"Q", L"결과 화면에서 종료" },
		};
		float y = panel.y + 122;
		for (const KeyRow& r : rows)
		{
			const float kw = (std::max)(UiTextWidth(r.key, 22) + 24, 120.0f);
			const UiRect key{ panel.x + 44, y - 17, kw, 34 };
			UiFill(key, glm::vec4(1.0f, 0.77f, 0.22f, 0.16f));
			UiLine(UiChamfer(key, 0), glm::vec4(1.0f, 0.77f, 0.22f, 0.8f), 1.5f, true);
			UiText(key.x + key.w * 0.5f, y, r.key, 22, GOLD, UiAlign::Center, UiFont::Bold, false);
			UiText(panel.x + 200, y, r.action, 24, WHITE, UiAlign::Left, UiFont::Regular);
			y += 38;
		}
		DrawSecondaryButton(UI_BTN_BACK, { panel.x + panel.w - 250, panel.y + panel.h - 72, 210, 56 }, L"뒤로", 28);
	}
}

void UiDrawTitle(GLuint background, const UiTitleView& v, int scrW, int scrH)
{
	UiBegin(scrW, scrH);
	UiClearHits();
	UiImage(background, { 0, 0, UI_W, UI_H });
	switch (v.page)
	{
	case UiTitlePage::Menu:     TitleMenu(); break;
	case UiTitlePage::Start:    TitleStart(v); break;
	case UiTitlePage::Controls: TitleControls(); break;
	}
	UiEnd();
}

// =============================================================================
// 로비 (02_lobby.png)
//   '출격 로비' 제목과 격납고·탱크는 배경 그림. 인원수·이름판·준비 상태·큰 버튼을 그린다
//   빈 칸은 격납고를 어둡게 덮고 '참가 대기'
// =============================================================================
namespace
{
	static_assert(GAME_MAX_PLAYERS == 3, "로비 시안은 격납고 3칸 기준");
	const glm::vec4 READY_GREEN(0.40f, 0.88f, 0.32f, 1.0f);
	constexpr float BAY_X[3] = { 109, 689, 1274 };      // 격납고 칸 (배경 그림 기준)
	constexpr float BAY_W[3] = { 580, 563, 586 };
	constexpr float PLATE_X[3] = { 115, 709, 1315 };    // 이름판 시작 위치

	void IconPeople(float cx, float cy, const glm::vec4& c)
	{
		UiCircle(cx - 16, cy - 6, 6, c); UiCircle(cx + 16, cy - 6, 6, c); UiCircle(cx, cy - 9, 8, c);
		UiPoly({ { cx - 26, cy + 14 }, { cx - 22, cy + 2 }, { cx - 10, cy + 2 }, { cx - 8, cy + 14 } }, c);
		UiPoly({ { cx + 8, cy + 14 }, { cx + 10, cy + 2 }, { cx + 22, cy + 2 }, { cx + 26, cy + 14 } }, c);
		UiPoly({ { cx - 13, cy + 16 }, { cx - 9, cy }, { cx + 9, cy }, { cx + 13, cy + 16 } }, c);
	}

	void IconCheck(float cx, float cy)
	{
		UiCircle(cx, cy, 17, READY_GREEN);
		UiLine({ { cx - 8, cy }, { cx - 2, cy + 7 }, { cx + 9, cy - 7 } }, glm::vec4(1, 1, 1, 1), 4.0f, false);
	}

	void IconWait(float cx, float cy)
	{
		UiRing(cx, cy, 16, glm::vec4(0.7f, 0.7f, 0.72f, 1), 3.0f);
		UiFill({ cx - 1.5f, cy - 10, 3, 11 }, glm::vec4(0.7f, 0.7f, 0.72f, 1));
		UiFill({ cx - 1.5f, cy - 1.5f, 9, 3 }, glm::vec4(0.7f, 0.7f, 0.72f, 1));
	}

	// [12/03] 게임 중: 표적 모양 (금색 고리 + 십자 + 가운데 점)
	void IconPlaying(float cx, float cy)
	{
		UiRing(cx, cy, 16, GOLD, 3.0f);
		UiFill({ cx - 1.5f, cy - 22, 3, 10 }, GOLD);
		UiFill({ cx - 1.5f, cy + 12, 3, 10 }, GOLD);
		UiFill({ cx - 22, cy - 1.5f, 10, 3 }, GOLD);
		UiFill({ cx + 12, cy - 1.5f, 10, 3 }, GOLD);
		UiCircle(cx, cy, 5, GOLD);
	}

	void LobbySlot(int i, const UiLobbySlot& s)
	{
		if (!s.used)                                      // 빈 격납고: 어둡게 덮기
		{
			const UiRect bay{ BAY_X[i] + 18, 272, BAY_W[i] - 36, 400 };
			UiFillV(bay, glm::vec4(0.02f, 0.02f, 0.03f, 0.55f), glm::vec4(0.02f, 0.02f, 0.03f, 0.80f));
		}

		const UiRect name{ PLATE_X[i], 688, 282, 78 };
		const auto nameShape = UiChamfer(name, 16);
		UiPolyV(nameShape, name.y, name.y + name.h, PANEL_TOP, PANEL_BOTTOM);
		UiLine(nameShape, s.me ? glm::vec4(1.0f, 0.77f, 0.22f, 0.95f) : PANEL_BORDER, 2.0f, true);

		if (!s.used)
		{
			UiText(name.x + name.w * 0.5f, name.y + name.h * 0.5f, L"참가 대기", 32,
				glm::vec4(1, 1, 1, 0.5f), UiAlign::Center, UiFont::Bold);
			return;
		}

		// 이름: 긴 닉네임은 칸에 맞게 글자 크기를 줄인다 (최대 15자)
		const std::wstring nick = UiWiden(s.nickname.empty() ? std::string("P") + std::to_string(s.playerId) : s.nickname);
		float size = 36;
		while (size > 20 && UiTextWidth(nick, size) > name.w - 40)
			size -= 2;
		UiText(name.x + name.w * 0.5f, name.y + name.h * 0.5f, nick, size, WHITE, UiAlign::Center, UiFont::Bold);

		if (s.me)                                          // '나' 꼬리표 (시안의 '호스트' 자리)
		{
			const UiRect tag{ name.x + 24, name.y + name.h - 4, 78, 34 };
			UiPoly(UiHexButton(tag, 10), GOLD);
			UiText(tag.x + tag.w * 0.5f, tag.y + tag.h * 0.5f, L"나", 22, DARK_TEXT, UiAlign::Center, UiFont::Bold, false);
		}

		const UiRect ready{ PLATE_X[i] + 292, 694, 228, 66 };
		const auto readyShape = UiChamfer(ready, 14);
		UiPolyV(readyShape, ready.y, ready.y + ready.h, PANEL_TOP, PANEL_BOTTOM);
		// [12/03] 상태 3가지: 준비 완료(초록) / 게임 중(금색) / 대기 중(회색)
		const glm::vec4 border =
			s.status == LOBBY_READY  ? glm::vec4(READY_GREEN.r, READY_GREEN.g, READY_GREEN.b, 0.8f) :
			s.status == LOBBY_INGAME ? glm::vec4(GOLD.r, GOLD.g, GOLD.b, 0.8f) : PANEL_BORDER;
		UiLine(readyShape, border, 2.0f, true);
		const float cy = ready.y + ready.h * 0.5f;
		if (s.status == LOBBY_READY)
		{
			IconCheck(ready.x + 38, cy);
			UiText(ready.x + 66, cy, L"준비 완료", 28, READY_GREEN, UiAlign::Left, UiFont::Bold);
		}
		else if (s.status == LOBBY_INGAME)
		{
			IconPlaying(ready.x + 38, cy);
			UiText(ready.x + 66, cy, L"게임 중", 28, GOLD, UiAlign::Left, UiFont::Bold);
		}
		else
		{
			IconWait(ready.x + 38, cy);
			UiText(ready.x + 66, cy, L"대기 중", 28, glm::vec4(0.78f, 0.78f, 0.8f, 1), UiAlign::Left, UiFont::Bold);
		}
	}

	void DisabledButton(const UiRect& r, const std::wstring& label, float textSize)
	{
		const auto shape = UiHexButton(r, r.h * 0.30f);
		UiPolyV(shape, r.y, r.y + r.h, glm::vec4(0.38f, 0.36f, 0.33f, 0.92f), glm::vec4(0.25f, 0.24f, 0.22f, 0.95f));
		UiLine(shape, glm::vec4(0.6f, 0.58f, 0.55f, 0.8f), 2.5f, true);
		UiText(r.x + r.w * 0.5f, r.y + r.h * 0.5f, label, textSize, glm::vec4(0.85f, 0.83f, 0.8f, 1), UiAlign::Center, UiFont::Bold, false);
	}
}

void UiDrawLobby(GLuint background, const UiLobbyView& v, int scrW, int scrH)
{
	UiBegin(scrW, scrH);
	UiClearHits();
	UiImage(background, { 0, 0, UI_W, UI_H });

	// 인원수 (시안 '3/3')
	const UiRect counter{ 824, 172, 304, 76 };
	const auto counterShape = UiHexButton(counter, 26);
	UiPoly(counterShape, glm::vec4(0.06f, 0.06f, 0.07f, 0.88f));
	UiLine(counterShape, GOLD, 2.5f, true);
	IconPeople(counter.x + 104, counter.y + 38, WHITE);
	UiText(counter.x + 150, counter.y + 38, std::to_wstring(v.count) + L"/" + std::to_wstring(GAME_MAX_PLAYERS),
		42, WHITE, UiAlign::Left, UiFont::Bold);

	for (int i = 0; i < GAME_MAX_PLAYERS; ++i)
		LobbySlot(i, v.slots[i]);

	// 큰 버튼 = R·Enter 와 같은 준비 토글. 2~3명이 모두 준비하면 서버가 출격시킨다
	const UiRect button{ 631, 838, 644, 150 };
	if (!v.welcomed)
		DisabledButton(button, L"접속 중...", 50);
	else if (!v.myReady && !v.udpBound)
		DisabledButton(button, L"UDP 연결 중...", 50);
	else if (v.rejoin)                                   // [11/30] 진행 중인 판으로 돌아가기
		DrawPrimaryButton(UI_BTN_LOBBY_REJOIN, button, L"\u00BB  재접속", 60);
	else
		DrawPrimaryButton(UI_BTN_LOBBY_READY, button, v.myReady ? L"준비 취소" : L"\u00BB  출격 준비", 60);

	const wchar_t* hint = (v.notice != UiNotice::None) ? NoticeText(v.notice)
		: v.rejoin ? L"진행 중인 판이 있어요. 재접속하면 원래 탱크로 돌아가요.      R / Enter : 재접속"
		: L"2~3명이 모두 준비하면 출격합니다      R / Enter : 준비 전환      Esc : 종료";
	UiText(UI_W * 0.5f, 1034, hint, 22,
		v.notice != UiNotice::None ? glm::vec4(1.0f, 0.55f, 0.35f, 1) : glm::vec4(1, 1, 1, 0.75f), UiAlign::Center, UiFont::Bold);
	UiText(28, 34, L"서버 " + UiWiden(v.server), 20, glm::vec4(1, 1, 1, 0.6f), UiAlign::Left, UiFont::Regular);

	UiEnd();
}

// =============================================================================
// 전투 ESC 메뉴 (11/30)
//   전투 화면을 어둡게 덮고 가운데 패널: 게임 재개 / 로비로 복귀 / 게임 종료
//   서버 판은 멈추지 않는다 (로비로 복귀·게임 종료해도 탱크는 판이 끝날 때까지 남음)
// =============================================================================
void UiDrawPauseMenu(int scrW, int scrH)
{
	UiBegin(scrW, scrH);
	UiClearHits();
	UiFill({ 0, 0, UI_W, UI_H }, glm::vec4(0.0f, 0.0f, 0.0f, 0.55f));

	const UiRect panel{ 660, 270, 600, 520 };
	PanelBox(panel, L"메뉴", GOLD);
	const float bx = panel.x + 50, bw = panel.w - 100;
	DrawPrimaryButton(UI_BTN_MENU_RESUME, { bx, panel.y + 125, bw, 100 }, L"게임 재개", 42);
	DrawSecondaryButton(UI_BTN_MENU_LOBBY, { bx, panel.y + 245, bw, 88 }, L"로비로 복귀", 36);
	DrawSecondaryButton(UI_BTN_MENU_QUIT, { bx, panel.y + 350, bw, 88 }, L"게임 종료", 36);
	UiText(panel.x + panel.w * 0.5f, panel.y + 475, L"ESC  게임 재개      메뉴를 열어도 게임은 멈추지 않아요", 20,
		glm::vec4(1, 1, 1, 0.7f), UiAlign::Center, UiFont::Regular);
	UiEnd();
}

// =============================================================================
// [11/30] 통신 상태 표시 (오른쪽 위)
// =============================================================================
void UiDrawNetBadge(const std::wstring& text, bool warn, int scrW, int scrH)
{
	if (text.empty())
		return;
	UiBegin(scrW, scrH);
	const float w = UiTextWidth(text, 20, UiFont::Bold) + 28;
	const UiRect r{ UI_W - w - 20, 108, w, 34 };
	UiFill(r, glm::vec4(0.0f, 0.0f, 0.0f, 0.55f));
	UiText(r.x + 14, r.y + r.h * 0.5f, text, 20,
		warn ? glm::vec4(1.0f, 0.45f, 0.35f, 1.0f) : glm::vec4(0.75f, 0.95f, 0.75f, 1.0f), UiAlign::Left, UiFont::Bold);
	UiEnd();
}
