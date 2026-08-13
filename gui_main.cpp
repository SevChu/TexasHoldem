#include "GuiGame.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

extern "C" BOOL WINAPI SetProcessDPIAware(void);

namespace {

constexpr wchar_t kWindowClass[] = L"TexasHoldemVisualDemo";
constexpr UINT_PTR kAiTimer = 1;
constexpr double kPi = 3.14159265358979323846;

struct Button {
    RECT rect{};
    std::wstring label;
    int id = 0;
    bool enabled = true;
};

struct AppState {
    GuiGame game;
    int setupPlayers = 6;
    std::vector<bool> setupHumanSeats = {true, false, false, false, false,
                                         false, false, false, false};
    int setupChips = 1000;
    int raiseTarget = 0;
    int revealedHumanIndex = -1;
    bool showGallery = false;
    std::vector<Button> buttons;
};

AppState g_app;

COLORREF suitColor(Suit suit) {
    return (suit == Suit::Hearts || suit == Suit::Diamonds)
        ? RGB(195, 35, 45) : RGB(25, 30, 38);
}

std::wstring rankText(int rank) {
    switch (rank) {
        case 14: return L"A";
        case 13: return L"K";
        case 12: return L"Q";
        case 11: return L"J";
        default: return std::to_wstring(rank);
    }
}

HFONT makeFont(int px, int weight = FW_NORMAL, const wchar_t* face = L"Microsoft YaHei UI") {
    return CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
}

void textAt(HDC dc, const std::wstring& text, RECT rect, int size,
            COLORREF color, UINT flags = DT_CENTER | DT_VCENTER | DT_SINGLELINE,
            int weight = FW_NORMAL) {
    HFONT font = makeFont(size, weight);
    HGDIOBJ oldFont = font ? SelectObject(dc, font) : nullptr;
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &rect, flags);
    if (font) {
        if (oldFont && oldFont != HGDI_ERROR) SelectObject(dc, oldFont);
        DeleteObject(font);
    }
}

void fillRoundRect(HDC dc, RECT rect, int radius, COLORREF fill, COLORREF outline, int outlineWidth = 1) {
    HBRUSH brush = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, outlineWidth, outline);
    if (!brush || !pen) {
        if (brush) DeleteObject(brush);
        if (pen) DeleteObject(pen);
        return;
    }
    HGDIOBJ oldBrush = SelectObject(dc, brush);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    RoundRect(dc, rect.left, rect.top, rect.right, rect.bottom, radius, radius);
    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

void drawSuit(HDC dc, Suit suit, int cx, int cy, int size) {
    COLORREF color = suitColor(suit);
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    if (!brush || !pen) {
        if (brush) DeleteObject(brush);
        if (pen) DeleteObject(pen);
        return;
    }
    HGDIOBJ oldBrush = SelectObject(dc, brush);
    HGDIOBJ oldPen = SelectObject(dc, pen);

    int r = std::max(2, size / 4);
    if (suit == Suit::Diamonds) {
        POINT pts[4] = {{cx, cy - size / 2}, {cx + size / 3, cy},
                        {cx, cy + size / 2}, {cx - size / 3, cy}};
        Polygon(dc, pts, 4);
    } else if (suit == Suit::Hearts) {
        // 单一路径绘制心形，避免旧版两个圆和三角形之间出现接缝。
        POINT points[13] = {
            {cx, cy + size / 2},
            {cx - size / 2, cy + size / 7}, {cx - size / 2, cy - size / 4}, {cx - size / 4, cy - size / 3},
            {cx - size / 10, cy - size / 2}, {cx, cy - size / 3}, {cx, cy - size / 7},
            {cx, cy - size / 3}, {cx + size / 10, cy - size / 2}, {cx + size / 4, cy - size / 3},
            {cx + size / 2, cy - size / 4}, {cx + size / 2, cy + size / 7}, {cx, cy + size / 2}
        };
        BeginPath(dc);
        PolyBezier(dc, points, 13);
        EndPath(dc);
        FillPath(dc);
    } else if (suit == Suit::Clubs) {
        Ellipse(dc, cx - r, cy - size / 2, cx + r, cy);
        Ellipse(dc, cx - size / 2, cy - r / 2, cx, cy + 2 * r);
        Ellipse(dc, cx, cy - r / 2, cx + size / 2, cy + 2 * r);
        RECT stem{cx - r / 2, cy + r, cx + r / 2, cy + size / 2};
        FillRect(dc, &stem, brush);
    } else {
        // 黑桃是倒置心形加独立牌茎；旧版椭圆拼接会看起来像梅花。
        POINT points[13] = {
            {cx, cy - size / 2},
            {cx - size / 2, cy - size / 8}, {cx - size / 2, cy + size / 5}, {cx - size / 4, cy + size / 4},
            {cx - size / 10, cy + size / 3}, {cx, cy + size / 5}, {cx, cy + size / 10},
            {cx, cy + size / 5}, {cx + size / 10, cy + size / 3}, {cx + size / 4, cy + size / 4},
            {cx + size / 2, cy + size / 5}, {cx + size / 2, cy - size / 8}, {cx, cy - size / 2}
        };
        BeginPath(dc);
        PolyBezier(dc, points, 13);
        EndPath(dc);
        FillPath(dc);
        POINT stem[4] = {{cx - r / 2, cy + size / 6}, {cx + r / 2, cy + size / 6},
                         {cx + r, cy + size / 2}, {cx - r, cy + size / 2}};
        Polygon(dc, stem, 4);
    }

    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(brush);
    DeleteObject(pen);
}

std::vector<POINT> pipPositions(int rank, int x, int y, int w, int h) {
    int left = x + w * 30 / 100;
    int mid = x + w / 2;
    int right = x + w * 70 / 100;
    int top = y + h * 27 / 100;
    int upper = y + h * 39 / 100;
    int center = y + h / 2;
    int lower = y + h * 61 / 100;
    int bottom = y + h * 73 / 100;
    std::vector<POINT> points;
    auto add = [&](int px, int py) { points.push_back({px, py}); };

    if (rank == 2) { add(mid, top); add(mid, bottom); }
    if (rank == 3) { add(mid, top); add(mid, center); add(mid, bottom); }
    if (rank == 4) { add(left, top); add(right, top); add(left, bottom); add(right, bottom); }
    if (rank == 5) { add(left, top); add(right, top); add(mid, center); add(left, bottom); add(right, bottom); }
    if (rank == 6) { add(left, top); add(right, top); add(left, center); add(right, center); add(left, bottom); add(right, bottom); }
    if (rank == 7) { add(left, top); add(right, top); add(mid, upper); add(left, center); add(right, center); add(left, bottom); add(right, bottom); }
    if (rank == 8) { add(left, top); add(right, top); add(left, upper); add(right, upper); add(left, lower); add(right, lower); add(left, bottom); add(right, bottom); }
    if (rank == 9) { add(left, top); add(right, top); add(left, upper); add(right, upper); add(mid, center); add(left, lower); add(right, lower); add(left, bottom); add(right, bottom); }
    if (rank == 10) { add(left, top); add(right, top); add(mid, y + h * 34 / 100); add(left, upper); add(right, upper); add(left, lower); add(right, lower); add(mid, y + h * 66 / 100); add(left, bottom); add(right, bottom); }
    return points;
}

void drawCardBack(HDC dc, int x, int y, int w, int h) {
    RECT outer{x, y, x + w, y + h};
    fillRoundRect(dc, outer, std::max(6, w / 8), RGB(245, 244, 236), RGB(25, 31, 42), 2);
    RECT inner{x + 4, y + 4, x + w - 4, y + h - 4};
    fillRoundRect(dc, inner, std::max(4, w / 10), RGB(37, 76, 145), RGB(232, 236, 245), 1);
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(112, 151, 207));
    if (!pen) return;
    HGDIOBJ oldPen = SelectObject(dc, pen);
    for (int d = -h; d < w; d += std::max(6, w / 7)) {
        MoveToEx(dc, x + 5 + std::max(0, d), y + 5 + std::max(0, -d), nullptr);
        LineTo(dc, x + 5 + std::min(w - 10, h + d), y + 5 + std::min(h - 10, h));
    }
    SelectObject(dc, oldPen);
    DeleteObject(pen);
}

void drawCard(HDC dc, const Card& card, int x, int y, int w, int h) {
    RECT shadow{x + 3, y + 4, x + w + 3, y + h + 4};
    fillRoundRect(dc, shadow, std::max(6, w / 8), RGB(20, 55, 43), RGB(20, 55, 43));
    RECT outer{x, y, x + w, y + h};
    fillRoundRect(dc, outer, std::max(6, w / 8), RGB(250, 249, 242), RGB(30, 33, 38), 2);

    COLORREF color = suitColor(card.suit);
    RECT rankRect{x + 3, y + 2, x + w / 2, y + h / 4};
    textAt(dc, rankText(card.rank), rankRect, std::max(11, w / 4), color,
           DT_LEFT | DT_TOP | DT_SINGLELINE, FW_BOLD);
    drawSuit(dc, card.suit, x + std::max(9, w / 7),
             y + std::clamp(h * 25 / 100, 18, 34), std::max(7, w / 8));

    if (card.rank >= 2 && card.rank <= 10) {
        int pipSize = card.rank >= 7 ? std::max(7, w / 6) : std::max(8, w / 5);
        for (const auto& point : pipPositions(card.rank, x, y, w, h)) {
            drawSuit(dc, card.suit, point.x, point.y, pipSize);
        }
    } else if (card.rank == 14) {
        drawSuit(dc, card.suit, x + w / 2, y + h / 2, std::max(22, w / 2));
    } else {
        // 人头牌色块与下方花色分区显示，避免旧版两者在 3/4 高度处重叠。
        RECT portrait{x + w / 4, y + h * 27 / 100,
                      x + 3 * w / 4, y + h * 67 / 100};
        fillRoundRect(dc, portrait, 8, card.rank == 13 ? RGB(232, 196, 72) :
            (card.rank == 12 ? RGB(192, 83, 120) : RGB(65, 117, 168)), RGB(90, 62, 34), 1);
        textAt(dc, rankText(card.rank), portrait, std::max(18, w / 3), RGB(250, 246, 226),
               DT_CENTER | DT_VCENTER | DT_SINGLELINE, FW_BOLD);
        drawSuit(dc, card.suit, x + w / 2, y + h * 81 / 100, std::max(9, w / 6));
    }
}

void drawButton(HDC dc, const Button& button) {
    bool seatButton = button.id >= 300 && button.id < 309;
    bool humanSeat = seatButton && button.label.find(L"真人") != std::wstring::npos;
    COLORREF fill = button.enabled
        ? (seatButton ? (humanSeat ? RGB(49, 154, 104) : RGB(54, 84, 128))
                      : RGB(225, 178, 62))
        : RGB(82, 91, 93);
    COLORREF outline = button.enabled
        ? (seatButton ? RGB(224, 210, 144) : RGB(115, 75, 18))
        : RGB(65, 70, 72);
    fillRoundRect(dc, button.rect, 10, fill, outline, 2);
    textAt(dc, button.label, button.rect, seatButton ? 14 : 16,
           button.enabled ? (seatButton ? RGB(247, 245, 228) : RGB(33, 29, 22))
                          : RGB(145, 150, 150),
           DT_CENTER | DT_VCENTER | DT_SINGLELINE, FW_BOLD);
}

void addButton(int id, int x, int y, int w, int h, const std::wstring& label, bool enabled = true) {
    g_app.buttons.push_back({RECT{x, y, x + w, y + h}, label, id, enabled});
}

bool pointIn(const RECT& rect, int x, int y) {
    POINT point{x, y};
    return PtInRect(&rect, point) != FALSE;
}

std::wstring streetText(GuiStreet street) {
    switch (street) {
        case GuiStreet::Setup: return L"设置";
        case GuiStreet::PreFlop: return L"翻牌前";
        case GuiStreet::Flop: return L"翻牌";
        case GuiStreet::Turn: return L"转牌";
        case GuiStreet::River: return L"河牌";
        case GuiStreet::Showdown: return L"摊牌";
        case GuiStreet::HandOver: return L"本手结束";
        case GuiStreet::GameOver: return L"游戏结束";
        default: return L"";
    }
}

POINT seatCenter(int index, int count, RECT table);

void drawSetup(HDC dc, RECT client) {
    int cx = (client.right - client.left) / 2;
    RECT title{0, 18, client.right, 72};
    textAt(dc, L"德州扑克", title, 38, RGB(240, 205, 100),
           DT_CENTER | DT_VCENTER | DT_SINGLELINE, FW_BOLD);
    RECT subtitle{0, 67, client.right, 98};
    textAt(dc, L"点击座位切换真人 / 电脑；座次将直接决定位置与行动顺序",
           subtitle, 17, RGB(213, 224, 219));

    RECT playersLabel{cx - 310, 108, cx - 90, 150};
    textAt(dc, L"玩家人数：" + std::to_wstring(g_app.setupPlayers), playersLabel, 23, RGB(245, 242, 225),
           DT_CENTER | DT_VCENTER | DT_SINGLELINE, FW_BOLD);
    RECT chipsLabel{cx + 90, 108, cx + 310, 150};
    textAt(dc, L"初始筹码：" + std::to_wstring(g_app.setupChips), chipsLabel, 23, RGB(245, 242, 225),
           DT_CENTER | DT_VCENTER | DT_SINGLELINE, FW_BOLD);

    addButton(101, cx - 390, 110, 70, 38, L"−", g_app.setupPlayers > 2);
    addButton(102, cx - 80, 110, 70, 38, L"+", g_app.setupPlayers < 9);
    addButton(103, cx + 10, 110, 70, 38, L"−100", g_app.setupChips > 100);
    addButton(104, cx + 320, 110, 70, 38, L"+100", g_app.setupChips < 100000);

    int humanCount = 0;
    for (int i = 0; i < g_app.setupPlayers; ++i) {
        if (g_app.setupHumanSeats[i]) ++humanCount;
    }
    RECT miniTable{cx - 375, 175, cx + 375, client.bottom - 120};
    fillRoundRect(dc, miniTable, 170, RGB(16, 91, 65), RGB(120, 77, 32), 8);
    RECT centerText{cx - 170, (miniTable.top + miniTable.bottom) / 2 - 35,
                    cx + 170, (miniTable.top + miniTable.bottom) / 2 + 35};
    textAt(dc, L"真人 " + std::to_wstring(humanCount) + L"  ·  电脑 "
           + std::to_wstring(g_app.setupPlayers - humanCount), centerText, 22,
           RGB(246, 214, 94), DT_CENTER | DT_VCENTER | DT_SINGLELINE, FW_BOLD);

    for (int i = 0; i < g_app.setupPlayers; ++i) {
        POINT seat = seatCenter(i, g_app.setupPlayers, miniTable);
        std::wstring role = g_app.setupHumanSeats[i] ? L"真人" : L"电脑";
        addButton(300 + i, seat.x - 58, seat.y - 22, 116, 44,
                  L"座 " + std::to_wstring(i + 1) + L" · " + role);
    }

    addButton(105, cx - 250, client.bottom - 88, 230, 50, L"按当前座次开始");
    addButton(106, cx + 20, client.bottom - 88, 230, 50, L"审查 52 张牌面");
}

POINT seatCenter(int index, int count, RECT table) {
    double angle = kPi / 2.0 + 2.0 * kPi * index / std::max(1, count);
    int cx = (table.left + table.right) / 2;
    int cy = (table.top + table.bottom) / 2;
    int rx = std::max(160, static_cast<int>((table.right - table.left) / 2 - 95));
    int ry = std::max(120, static_cast<int>((table.bottom - table.top) / 2 - 68));
    return {cx + static_cast<int>(rx * std::cos(angle)),
            cy + static_cast<int>(ry * std::sin(angle))};
}

void drawPlayer(HDC dc, const GuiPlayer& player, POINT center, int clientHeight,
                bool current, bool dealer, bool smallBlind, bool bigBlind,
                bool reveal, bool largeCards) {
    RECT panel{center.x - 64, center.y - 31, center.x + 64, center.y + 31};
    COLORREF fill = player.folded ? RGB(63, 71, 69) :
        (current ? RGB(142, 105, 31) : RGB(19, 54, 47));
    fillRoundRect(dc, panel, 14, fill, current ? RGB(255, 216, 91) : RGB(111, 143, 129), current ? 3 : 1);
    RECT nameRect{panel.left + 5, panel.top + 2, panel.right - 5, panel.top + 27};
    textAt(dc, player.name, nameRect, 15, RGB(246, 244, 231),
           DT_CENTER | DT_VCENTER | DT_SINGLELINE, FW_BOLD);
    std::wstring status = L"筹码 " + std::to_wstring(player.chips);
    if (player.folded) status += L" · 弃牌";
    else if (player.allIn) status += L" · ALL IN";
    else if (player.currentRoundBet > 0) status += L" · 注 " + std::to_wstring(player.currentRoundBet);
    RECT statusRect{panel.left + 3, panel.top + 27, panel.right - 3, panel.bottom - 2};
    textAt(dc, status, statusRect, 12, RGB(211, 222, 215));

    int badgeX = panel.right - 4;
    auto badge = [&](const std::wstring& label, COLORREF color) {
        RECT rect{badgeX, panel.top - 9, badgeX + 25, panel.top + 14};
        fillRoundRect(dc, rect, 12, color, RGB(235, 229, 203), 1);
        textAt(dc, label, rect, 11, RGB(25, 29, 28), DT_CENTER | DT_VCENTER | DT_SINGLELINE, FW_BOLD);
        badgeX += 27;
    };
    if (dealer) badge(L"D", RGB(246, 207, 71));
    if (smallBlind) badge(L"SB", RGB(190, 209, 218));
    if (bigBlind) badge(L"BB", RGB(221, 177, 101));

    if (player.holeCards.size() == 2) {
        int cw = largeCards ? std::clamp(clientHeight / 8, 82, 108)
                            : std::clamp(clientHeight / 18, 38, 54);
        int ch = cw * 145 / 100;
        int firstX = largeCards ? panel.left - cw - 8 : center.x - cw + 3;
        int secondX = largeCards ? panel.right + 8 : firstX + cw - 6;
        int cardY = largeCards ? center.y - ch / 2 : panel.top - ch - 4;
        if (reveal) {
            drawCard(dc, player.holeCards[0], firstX, cardY, cw, ch);
            drawCard(dc, player.holeCards[1], secondX, cardY, cw, ch);
        } else {
            drawCardBack(dc, firstX, cardY, cw, ch);
            drawCardBack(dc, secondX, cardY, cw, ch);
        }
    }
}

void drawTable(HDC dc, RECT client) {
    RECT table{45, 54, client.right - 45, client.bottom - 132};
    fillRoundRect(dc, table, 150, RGB(16, 91, 65), RGB(120, 77, 32), 12);
    RECT rail{table.left + 12, table.top + 12, table.right - 12, table.bottom - 12};
    HBRUSH railBrush = CreateHatchBrush(HS_DIAGCROSS, RGB(24, 112, 79));
    HPEN transparent = CreatePen(PS_NULL, 0, RGB(0, 0, 0));
    if (railBrush && transparent) {
        HGDIOBJ oldBrush = SelectObject(dc, railBrush);
        HGDIOBJ oldPen = SelectObject(dc, transparent);
        RoundRect(dc, rail.left, rail.top, rail.right, rail.bottom, 140, 140);
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
    }
    if (railBrush) DeleteObject(railBrush);
    if (transparent) DeleteObject(transparent);

    int cx = (table.left + table.right) / 2;
    int cy = (table.top + table.bottom) / 2;
    RECT info{cx - 180, cy - 86, cx + 180, cy - 52};
    textAt(dc, L"底池  " + std::to_wstring(g_app.game.pot()), info, 20, RGB(246, 214, 94),
           DT_CENTER | DT_VCENTER | DT_SINGLELINE, FW_BOLD);

    int cw = 68, ch = 98, gap = 10;
    int totalWidth = 5 * cw + 4 * gap;
    int startX = cx - totalWidth / 2;
    int cardY = cy - 42;
    for (int i = 0; i < 5; ++i) {
        if (i < static_cast<int>(g_app.game.communityCards().size())) {
            drawCard(dc, g_app.game.communityCards()[i], startX + i * (cw + gap), cardY, cw, ch);
        } else {
            RECT slot{startX + i * (cw + gap), cardY,
                      startX + i * (cw + gap) + cw, cardY + ch};
            fillRoundRect(dc, slot, 9, RGB(14, 71, 53), RGB(76, 132, 108), 1);
        }
    }

    const auto& players = g_app.game.players();
    bool showdownReveal = !g_app.game.showdownLines().empty();
    for (int i = 0; i < static_cast<int>(players.size()); ++i) {
        POINT center = seatCenter(i, static_cast<int>(players.size()), table);
        bool activeHumanReveal = !players[i].isAI
            && i == g_app.game.currentPlayer()
            && i == g_app.revealedHumanIndex;
        bool showCards = activeHumanReveal || showdownReveal;
        drawPlayer(dc, players[i], center, client.bottom - client.top,
                   i == g_app.game.currentPlayer(),
                   i == g_app.game.dealerIndex(), i == g_app.game.smallBlindIndex(),
                   i == g_app.game.bigBlindIndex(), showCards, activeHumanReveal);
    }
}

void drawGallery(HDC dc, RECT client) {
    RECT title{20, 8, client.right - 170, 48};
    textAt(dc, L"52 张牌面审查 · 四行依次为黑桃、红心、方片、梅花",
           title, 20, RGB(242, 215, 112), DT_LEFT | DT_VCENTER | DT_SINGLELINE, FW_BOLD);
    addButton(201, client.right - 145, 9, 120, 38, L"返回");

    const int margin = 20;
    const int gap = 6;
    const int top = 58;
    int cardWidth = (client.right - 2 * margin - 12 * gap) / 13;
    cardWidth = std::clamp(cardWidth, 54, 90);
    int cardHeight = cardWidth * 145 / 100;
    int rowGap = std::max(10, static_cast<int>((client.bottom - top - 4 * cardHeight) / 3));
    Suit suits[4] = {Suit::Spades, Suit::Hearts, Suit::Diamonds, Suit::Clubs};

    for (int row = 0; row < 4; ++row) {
        int y = top + row * (cardHeight + rowGap);
        for (int col = 0; col < 13; ++col) {
            int rank = col + 2;
            int x = margin + col * (cardWidth + gap);
            drawCard(dc, Card(suits[row], rank), x, y, cardWidth, cardHeight);
        }
    }
}

void drawGame(HDC dc, RECT client) {
    RECT header{22, 5, client.right - 22, 45};
    std::wstring title = L"第 " + std::to_wstring(g_app.game.handNumber()) + L" 手牌  ·  "
        + streetText(g_app.game.street()) + L"  ·  盲注 "
        + std::to_wstring(g_app.game.smallBlind()) + L"/" + std::to_wstring(g_app.game.bigBlind());
    textAt(dc, title, header, 19, RGB(238, 229, 191), DT_LEFT | DT_VCENTER | DT_SINGLELINE, FW_BOLD);
    RECT action{client.right / 2, 5, client.right - 25, 45};
    textAt(dc, g_app.game.lastAction(), action, 16, RGB(236, 204, 91), DT_RIGHT | DT_VCENTER | DT_SINGLELINE, FW_BOLD);

    drawTable(dc, client);

    int y = client.bottom - 108;
    if (g_app.game.waitingForHuman()) {
        if (g_app.revealedHumanIndex != g_app.game.currentPlayer()) {
            const auto& player = g_app.game.players()[g_app.game.currentPlayer()];
            addButton(8, client.right / 2 - 210, y, 420, 52,
                      L"交给 " + player.name + L" · 点击查看手牌");
        } else {
            int call = g_app.game.callAmount();
            addButton(1, 25, y, 95, 48, L"弃牌");
            addButton(2, 128, y, 120, 48, call == 0 ? L"过牌" : L"跟注 " + std::to_wstring(std::min(call, g_app.game.maximumRaiseTo())));

            int minTo = g_app.game.minimumRaiseTo();
            int maxTo = g_app.game.maximumRaiseTo();
            bool canRaise = g_app.game.canHumanRaise() && maxTo >= minTo;
            if (canRaise) {
                if (g_app.raiseTarget < minTo || g_app.raiseTarget > maxTo) g_app.raiseTarget = std::min(minTo, maxTo);
            }
            int presetY = y - 38;
            addButton(11, 256, presetY, 90, 32, L"最小 " + std::to_wstring(minTo), canRaise);
            addButton(12, 354, presetY, 82, 32, L"2×当前", canRaise);
            addButton(13, 444, presetY, 82, 32, L"3×当前", canRaise);
            addButton(14, 534, presetY, 82, 32, L"半池", canRaise);
            addButton(15, 624, presetY, 82, 32, L"满池", canRaise);

            addButton(3, 256, y, 58, 48, L"−BB", canRaise && g_app.raiseTarget > minTo);
            addButton(9, 322, y, 48, 48, L"−1", canRaise && g_app.raiseTarget > minTo);
            addButton(10, 378, y, 48, 48, L"+1", canRaise && g_app.raiseTarget < maxTo);
            addButton(4, 434, y, 58, 48, L"+BB", canRaise && g_app.raiseTarget < maxTo);
            addButton(5, 500, y, 170, 48, L"加注至 " + std::to_wstring(g_app.raiseTarget), canRaise);
            addButton(6, 678, y, 135, 48, L"全下 " + std::to_wstring(maxTo), maxTo > 0);
        }
    } else if (g_app.game.street() == GuiStreet::HandOver || g_app.game.street() == GuiStreet::GameOver) {
        addButton(7, client.right / 2 - 115, y, 230, 50,
                  g_app.game.street() == GuiStreet::GameOver ? L"重新开始" : L"开始下一手");
    } else {
        RECT waiting{0, y, client.right, y + 50};
        textAt(dc, g_app.game.message(), waiting, 19, RGB(235, 224, 190),
               DT_CENTER | DT_VCENTER | DT_SINGLELINE, FW_BOLD);
    }

    if (!g_app.game.showdownLines().empty()) {
        int panelW = std::min(500, static_cast<int>(client.right / 2 - 35));
        int panelH = std::min(static_cast<int>(client.bottom - 175),
                              42 + static_cast<int>(g_app.game.showdownLines().size()) * 21);
        RECT panel{client.right - panelW - 25, 58, client.right - 25, 58 + panelH};
        fillRoundRect(dc, panel, 12, RGB(15, 48, 41), RGB(218, 183, 76), 2);
        RECT panelTitle{panel.left + 10, panel.top + 5, panel.right - 10, panel.top + 30};
        textAt(dc, L"本手结算明细", panelTitle, 15, RGB(246, 214, 94),
               DT_LEFT | DT_VCENTER | DT_SINGLELINE, FW_BOLD);
        int lineY = panel.top + 31;
        for (const auto& line : g_app.game.showdownLines()) {
            RECT lineRect{panel.left + 10, lineY, panel.right - 10, lineY + 20};
            textAt(dc, line, lineRect, 12, RGB(238, 235, 218), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            lineY += 20;
            if (lineY + 20 > panel.bottom) break;
        }
    }
}

void paint(HWND window) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(window, &ps);
    RECT client{};
    GetClientRect(window, &client);
    int width = std::max(1L, client.right - client.left);
    int height = std::max(1L, client.bottom - client.top);
    HDC memory = CreateCompatibleDC(dc);
    if (!memory) {
        EndPaint(window, &ps);
        return;
    }
    HBITMAP bitmap = CreateCompatibleBitmap(dc, width, height);
    if (!bitmap) {
        DeleteDC(memory);
        EndPaint(window, &ps);
        return;
    }
    HGDIOBJ oldBitmap = SelectObject(memory, bitmap);
    if (!oldBitmap || oldBitmap == HGDI_ERROR) {
        DeleteObject(bitmap);
        DeleteDC(memory);
        EndPaint(window, &ps);
        return;
    }

    HBRUSH background = CreateSolidBrush(RGB(8, 35, 29));
    if (background) {
        FillRect(memory, &client, background);
        DeleteObject(background);
    }
    g_app.buttons.clear();

    if (g_app.showGallery) drawGallery(memory, client);
    else if (g_app.game.street() == GuiStreet::Setup) drawSetup(memory, client);
    else drawGame(memory, client);
    for (const auto& button : g_app.buttons) drawButton(memory, button);

    BitBlt(dc, 0, 0, width, height, memory, 0, 0, SRCCOPY);
    SelectObject(memory, oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(memory);
    EndPaint(window, &ps);
}

void clickButton(HWND window, int id) {
    if (id == 201) {
        g_app.showGallery = false;
        InvalidateRect(window, nullptr, FALSE);
        return;
    }
    if (g_app.game.street() == GuiStreet::Setup) {
        if (id == 101) {
            g_app.setupPlayers = std::max(2, g_app.setupPlayers - 1);
            bool hasHuman = false;
            for (int i = 0; i < g_app.setupPlayers; ++i) {
                if (g_app.setupHumanSeats[i]) hasHuman = true;
            }
            if (!hasHuman) g_app.setupHumanSeats[0] = true;
        }
        if (id == 102) g_app.setupPlayers = std::min(9, g_app.setupPlayers + 1);
        if (id == 103) g_app.setupChips = std::max(100, g_app.setupChips - 100);
        if (id == 104) g_app.setupChips = std::min(100000, g_app.setupChips + 100);
        if (id >= 300 && id < 300 + g_app.setupPlayers) {
            int seat = id - 300;
            if (g_app.setupHumanSeats[seat]) {
                int humanCount = 0;
                for (int i = 0; i < g_app.setupPlayers; ++i) {
                    if (g_app.setupHumanSeats[i]) ++humanCount;
                }
                if (humanCount > 1) g_app.setupHumanSeats[seat] = false;
            } else {
                g_app.setupHumanSeats[seat] = true;
            }
        }
        if (id == 105) {
            std::vector<bool> selectedSeats(g_app.setupHumanSeats.begin(),
                                            g_app.setupHumanSeats.begin() + g_app.setupPlayers);
            g_app.game.configure(g_app.setupPlayers, g_app.setupChips, selectedSeats);
            g_app.game.startNewHand();
            g_app.revealedHumanIndex = -1;
        }
        if (id == 106) g_app.showGallery = true;
        InvalidateRect(window, nullptr, FALSE);
        return;
    }

    if (id == 8) g_app.revealedHumanIndex = g_app.game.currentPlayer();
    if (id == 1) { g_app.game.act(GuiActionType::Fold); g_app.revealedHumanIndex = -1; }
    if (id == 2) { g_app.game.act(GuiActionType::CheckCall); g_app.revealedHumanIndex = -1; }
    if (id == 3) g_app.raiseTarget = std::max(g_app.game.minimumRaiseTo(), g_app.raiseTarget - g_app.game.bigBlind());
    if (id == 4) g_app.raiseTarget = std::min(g_app.game.maximumRaiseTo(), g_app.raiseTarget + g_app.game.bigBlind());
    if (id == 9) g_app.raiseTarget = std::max(g_app.game.minimumRaiseTo(), g_app.raiseTarget - 1);
    if (id == 10) g_app.raiseTarget = std::min(g_app.game.maximumRaiseTo(), g_app.raiseTarget + 1);
    if (id == 11) g_app.raiseTarget = std::min(g_app.game.minimumRaiseTo(), g_app.game.maximumRaiseTo());
    if (id == 12) {
        int base = g_app.game.currentBet() > 0 ? g_app.game.currentBet() : g_app.game.bigBlind();
        g_app.raiseTarget = std::clamp(base * 2, g_app.game.minimumRaiseTo(), g_app.game.maximumRaiseTo());
    }
    if (id == 13) {
        int base = g_app.game.currentBet() > 0 ? g_app.game.currentBet() : g_app.game.bigBlind();
        g_app.raiseTarget = std::clamp(base * 3, g_app.game.minimumRaiseTo(), g_app.game.maximumRaiseTo());
    }
    if (id == 14 || id == 15) {
        int fractionNumerator = (id == 14) ? 1 : 2;
        int fractionDenominator = 2;
        int desired;
        if (g_app.game.currentBet() == 0) {
            desired = g_app.game.pot() * fractionNumerator / fractionDenominator;
        } else {
            int potAfterCall = g_app.game.pot() + g_app.game.callAmount();
            int raiseIncrement = potAfterCall * fractionNumerator / fractionDenominator;
            desired = g_app.game.currentBet() + raiseIncrement;
        }
        g_app.raiseTarget = std::clamp(desired, g_app.game.minimumRaiseTo(), g_app.game.maximumRaiseTo());
    }
    if (id == 5) { g_app.game.act(GuiActionType::RaiseTo, g_app.raiseTarget); g_app.revealedHumanIndex = -1; }
    if (id == 6) { g_app.game.act(GuiActionType::AllIn); g_app.revealedHumanIndex = -1; }
    if (id == 7) {
        if (g_app.game.street() == GuiStreet::GameOver) {
            g_app = AppState{};
        } else {
            g_app.game.startNewHand();
            g_app.revealedHumanIndex = -1;
        }
    }
    InvalidateRect(window, nullptr, FALSE);
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_CREATE:
            SetTimer(window, kAiTimer, 520, nullptr);
            return 0;
        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
            info->ptMinTrackSize.x = 1000;
            info->ptMinTrackSize.y = 720;
            return 0;
        }
        case WM_TIMER:
            if (wParam == kAiTimer && g_app.game.runOneAIAction()) {
                InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONUP: {
            int x = static_cast<short>(LOWORD(lParam));
            int y = static_cast<short>(HIWORD(lParam));
            for (const auto& button : g_app.buttons) {
                if (button.enabled && pointIn(button.rect, x, y)) {
                    clickButton(window, button.id);
                    break;
                }
            }
            return 0;
        }
        case WM_KEYDOWN:
            if (wParam == VK_F2) {
                g_app.showGallery = !g_app.showGallery;
                InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
            paint(window);
            return 0;
        case WM_DESTROY:
            KillTimer(window, kAiTimer);
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int showCommand) {
    // 避免 Windows 在 125%/150% 缩放下对窗口做位图放大并裁切控件。
    SetProcessDPIAware();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) return 1;

    HWND window = CreateWindowExW(0, kWindowClass,
        L"德州扑克 - 图形演示版", WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, 1280, 820,
        nullptr, nullptr, instance, nullptr);
    if (!window) return 1;

    ShowWindow(window, showCommand);
    UpdateWindow(window);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}
