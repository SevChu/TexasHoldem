/**
 * HandEvaluator.cpp - 手牌评估 实现
 *
 * 核心算法:
 *   1. evaluate5: 5张牌排序 → 检测同花/顺子 → 统计点数频次 → 匹配牌型
 *      特殊处理: A-2-3-4-5 轮子顺子 (Ace 在顺子中算1, 高牌记作5)
 *   2. evaluateBest: 遍历 C(7,5)=21 种组合, 取最高牌型
 *
 * 牌型判定优先级 (从高到低):
 *   同花顺 > 四条 > 葫芦 > 同花 > 顺子 > 三条 > 两对 > 一对 > 高牌
 */

#include "HandEvaluator.h"
#include <algorithm>
#include <stdexcept>

// ========== HandValue ==========

HandValue::HandValue()
    : category(HandCategory::HighCard)
    , tiebreaker{0, 0, 0, 0, 0} {}

bool HandValue::operator>(const HandValue& other) const {
    int c1 = static_cast<int>(category);
    int c2 = static_cast<int>(other.category);
    if (c1 != c2) return c1 > c2;
    // 牌型相同, 依次比较决胜值
    for (int i = 0; i < 5; ++i) {
        if (tiebreaker[i] != other.tiebreaker[i])
            return tiebreaker[i] > other.tiebreaker[i];
    }
    return false;  // 完全相等
}

bool HandValue::operator<(const HandValue& other) const {
    return other > *this;
}

bool HandValue::operator==(const HandValue& other) const {
    return category == other.category && tiebreaker == other.tiebreaker;
}

std::string HandValue::describe() const {
    // 返回中文牌型 + 关键牌信息
    std::string cat = categoryToString(category);
    std::string detail;
    switch (category) {
        case HandCategory::RoyalFlush:
            detail = "";
            break;
        case HandCategory::StraightFlush:
        case HandCategory::Straight:
            detail = ", 高点 " + rankToString(tiebreaker[0]);
            break;
        case HandCategory::FourOfAKind:
            detail = " " + rankToString(tiebreaker[0]) + ", 踢脚 " + rankToString(tiebreaker[1]);
            break;
        case HandCategory::FullHouse:
            detail = " " + rankToString(tiebreaker[0]) + "带" + rankToString(tiebreaker[1]);
            break;
        case HandCategory::Flush:
        case HandCategory::HighCard:
            detail = " " + rankToString(tiebreaker[0]) + "-" + rankToString(tiebreaker[1])
                   + "-" + rankToString(tiebreaker[2]) + "-" + rankToString(tiebreaker[3])
                   + "-" + rankToString(tiebreaker[4]);
            break;
        case HandCategory::ThreeOfAKind:
            detail = " " + rankToString(tiebreaker[0]);
            break;
        case HandCategory::TwoPair:
            detail = " " + rankToString(tiebreaker[0]) + "和" + rankToString(tiebreaker[1]);
            break;
        case HandCategory::OnePair:
            detail = " " + rankToString(tiebreaker[0]);
            break;
    }
    return cat + detail;
}

// ========== 牌型名称 ==========

std::string categoryToString(HandCategory cat) {
    switch (cat) {
        case HandCategory::RoyalFlush:    return "皇家同花顺";
        case HandCategory::StraightFlush: return "同花顺";
        case HandCategory::FourOfAKind:   return "四条";
        case HandCategory::FullHouse:     return "葫芦";
        case HandCategory::Flush:         return "同花";
        case HandCategory::Straight:      return "顺子";
        case HandCategory::ThreeOfAKind:  return "三条";
        case HandCategory::TwoPair:       return "两对";
        case HandCategory::OnePair:       return "一对";
        case HandCategory::HighCard:      return "高牌";
        default:                          return "未知";
    }
}

// ========== 5张牌评估 ==========

HandValue evaluate5(const std::array<Card, 5>& cards) {
    HandValue result;

    for (const auto& card : cards) {
        const int suit = static_cast<int>(card.suit);
        if (card.rank < 2 || card.rank > 14 || suit < 0 || suit > 3) {
            throw std::invalid_argument("Card rank or suit is outside a standard 52-card deck");
        }
    }

    // 第1步: 将牌按点数降序排列
    std::array<Card, 5> sorted = cards;
    std::sort(sorted.begin(), sorted.end(),
              [](const Card& a, const Card& b) { return a.rank > b.rank; });

    // 第2步: 检测同花 (5张牌同一花色)
    bool isFlush = true;
    Suit firstSuit = sorted[0].suit;
    for (int i = 1; i < 5; ++i) {
        if (sorted[i].suit != firstSuit) {
            isFlush = false;
            break;
        }
    }

    // 第3步: 检测顺子 (含轮子 A-2-3-4-5)
    bool isStraight = false;
    int straightHigh = 0;  // 顺子最高牌点

    // 正常顺子: 降序排列后每张递减1
    bool normalStraight = true;
    for (int i = 0; i < 4; ++i) {
        if (sorted[i].rank != sorted[i + 1].rank + 1) {
            normalStraight = false;
            break;
        }
    }
    if (normalStraight) {
        isStraight = true;
        straightHigh = sorted[0].rank;
    }

    // 轮子顺子 A-2-3-4-5: 降序排列后为 {14, 5, 4, 3, 2}
    if (!normalStraight
        && sorted[0].rank == 14
        && sorted[1].rank == 5
        && sorted[2].rank == 4
        && sorted[3].rank == 3
        && sorted[4].rank == 2) {
        isStraight = true;
        straightHigh = 5;  // 轮子顺子高牌是5不是Ace
    }

    // 第4步: 统计点数频次
    // freqByCount[count][rank], count 从1到4
    int freq[15] = {0};  // 索引2~14对应点数
    for (const auto& c : sorted) {
        freq[c.rank]++;
    }

    // 收集 (频次, 点数) 并按 "频次降序, 同频次点数降序" 排列
    struct FreqPair { int count; int rank; };
    std::vector<FreqPair> freqPairs;
    for (int r = 14; r >= 2; --r) {  // 先按点数降序加入, 便于同频次时保留降序
        if (freq[r] > 0) {
            freqPairs.push_back({freq[r], r});
        }
    }
    // 按频次降序稳定排序 (频次相同时保持点数降序)
    std::stable_sort(freqPairs.begin(), freqPairs.end(),
                     [](const FreqPair& a, const FreqPair& b) {
                         return a.count > b.count;
                     });

    // 第5步: 按优先级匹配牌型, 填充决胜值

    // 皇家同花顺: 同花 + 顺子 + 最高牌是Ace
    if (isFlush && isStraight && straightHigh == 14) {
        result.category = HandCategory::RoyalFlush;
        result.tiebreaker = {14, 0, 0, 0, 0};
        return result;
    }

    // 同花顺: 同花 + 顺子 (最高牌不是Ace)
    if (isFlush && isStraight) {
        result.category = HandCategory::StraightFlush;
        result.tiebreaker = {straightHigh, 0, 0, 0, 0};
        return result;
    }

    // 四条: 4张同点数
    if (freqPairs[0].count == 4) {
        result.category = HandCategory::FourOfAKind;
        int quadRank = freqPairs[0].rank;
        int kicker = freqPairs[1].rank;
        result.tiebreaker = {quadRank, kicker, 0, 0, 0};
        return result;
    }

    // 葫芦: 3+2
    if (freqPairs[0].count == 3 && freqPairs[1].count == 2) {
        result.category = HandCategory::FullHouse;
        result.tiebreaker = {freqPairs[0].rank, freqPairs[1].rank, 0, 0, 0};
        return result;
    }

    // 同花 (非顺子)
    if (isFlush) {
        result.category = HandCategory::Flush;
        for (int i = 0; i < 5; ++i)
            result.tiebreaker[i] = sorted[i].rank;
        return result;
    }

    // 顺子 (非同花)
    if (isStraight) {
        result.category = HandCategory::Straight;
        result.tiebreaker = {straightHigh, 0, 0, 0, 0};
        return result;
    }

    // 三条
    if (freqPairs[0].count == 3) {
        result.category = HandCategory::ThreeOfAKind;
        result.tiebreaker = {freqPairs[0].rank, freqPairs[1].rank, freqPairs[2].rank, 0, 0};
        return result;
    }

    // 两对
    if (freqPairs[0].count == 2 && freqPairs.size() >= 2 && freqPairs[1].count == 2) {
        result.category = HandCategory::TwoPair;
        int highPair = std::max(freqPairs[0].rank, freqPairs[1].rank);
        int lowPair  = std::min(freqPairs[0].rank, freqPairs[1].rank);
        int kicker   = freqPairs[2].rank;
        result.tiebreaker = {highPair, lowPair, kicker, 0, 0};
        return result;
    }

    // 一对
    if (freqPairs[0].count == 2) {
        result.category = HandCategory::OnePair;
        result.tiebreaker = {freqPairs[0].rank,
                             freqPairs[1].rank,
                             freqPairs[2].rank,
                             freqPairs[3].rank,
                             0};
        return result;
    }

    // 高牌: 按降序排列即可
    result.category = HandCategory::HighCard;
    for (int i = 0; i < 5; ++i)
        result.tiebreaker[i] = sorted[i].rank;
    return result;
}

// ========== 7选5最佳手牌 ==========

HandValue evaluateBest(const std::vector<Card>& sevenCards) {
    if (sevenCards.size() != 7) {
        throw std::invalid_argument("Texas Hold'em evaluation requires exactly seven cards");
    }
    // 从7张牌中枚举所有 C(7,5) = 21 种组合, 取最大牌型
    HandValue best;
    // 用5重循环遍历所有5牌组合, 索引 0≤a<b<c<d<e≤6
    for (int a = 0; a < 3; ++a) {
        for (int b = a + 1; b < 4; ++b) {
            for (int c = b + 1; c < 5; ++c) {
                for (int d = c + 1; d < 6; ++d) {
                    for (int e = d + 1; e < 7; ++e) {
                        std::array<Card, 5> combo = {
                            sevenCards[a], sevenCards[b], sevenCards[c],
                            sevenCards[d], sevenCards[e]
                        };
                        HandValue hv = evaluate5(combo);
                        if (hv > best) best = hv;
                    }
                }
            }
        }
    }
    return best;
}
