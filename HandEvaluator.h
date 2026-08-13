/**
 * HandEvaluator.h - 手牌评估
 *
 * 功能:
 *   - 从5张牌中识别牌型 (evaluate5)
 *   - 从7张牌(2手牌+5公共牌)中找到最佳5张组合 (evaluateBest)
 *   - 手牌比较: 先比牌型, 再依次比决胜牌
 *
 * 牌型从高到低:
 *   RoyalFlush(9) > StraightFlush(8) > FourOfAKind(7) > FullHouse(6)
 *   > Flush(5) > Straight(4) > ThreeOfAKind(3) > TwoPair(2)
 *   > OnePair(1) > HighCard(0)
 */

#ifndef HANDEVALUATOR_H
#define HANDEVALUATOR_H

#include "Card.h"
#include <array>
#include <vector>
#include <string>

// 牌型枚举 (数值越大牌型越强)
enum class HandCategory : int {
    HighCard      = 0,
    OnePair       = 1,
    TwoPair       = 2,
    ThreeOfAKind  = 3,
    Straight      = 4,
    Flush         = 5,
    FullHouse     = 6,
    FourOfAKind   = 7,
    StraightFlush = 8,
    RoyalFlush    = 9
};

// 手牌价值: 牌型 + 5个决胜值
// 比较规则: 先比 category, 再依次比较 tiebreaker[0..4]
struct HandValue {
    HandCategory category;
    std::array<int, 5> tiebreaker;  // 决胜值, 从最重要的开始

    HandValue();

    bool operator>(const HandValue& other) const;
    bool operator<(const HandValue& other) const;
    bool operator==(const HandValue& other) const;

    // 返回中文牌型描述, 例如 "同花, A-K-Q-J-9"
    std::string describe() const;
};

// 评估5张牌的牌型 (cards 必须恰好5张)
HandValue evaluate5(const std::array<Card, 5>& cards);

// 从7张牌中找出最佳5张组合 (遍历 C(7,5) = 21 种组合)
HandValue evaluateBest(const std::vector<Card>& sevenCards);

// 牌型转中文名称
std::string categoryToString(HandCategory cat);

#endif // HANDEVALUATOR_H
