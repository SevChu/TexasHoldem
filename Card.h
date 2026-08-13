/**
 * Card.h - 牌面表示与牌组管理
 *
 * 功能:
 *   - 定义花色枚举和牌面结构体
 *   - Deck 牌组类: 创建52张牌、真随机洗牌、按序发牌、重置
 *   - 牌面显示: Unicode花色符号 或 中文回退 (黑桃A, 红心K...)
 *   - Unicode 支持检测
 */

#ifndef CARD_H
#define CARD_H

#include <vector>
#include <string>
#include <array>

// 花色枚举
enum class Suit {
    Spades   = 0,  // 黑桃
    Hearts   = 1,  // 红心
    Diamonds = 2,  // 方片
    Clubs    = 3   // 梅花
};

// 单张牌
struct Card {
    Suit suit;
    int  rank;  // 2~14, 其中 11=J, 12=Q, 13=K, 14=A

    Card() : suit(Suit::Spades), rank(2) {}
    Card(Suit s, int r) : suit(s), rank(r) {}
};

// 牌组: 52张标准扑克牌
class Deck {
public:
    Deck();                      // 构造并洗牌
    void reset();                // 重建52张牌并重新洗牌
    void shuffle();              // 真随机 Fisher-Yates 洗牌
    Card dealCard();             // 发出下一张牌
    int  remaining() const;      // 剩余牌数

private:
    std::vector<Card> cards_;    // 52张牌
    std::size_t nextIndex_;      // 下一张待发牌的索引
};

// ========== 牌面显示函数 ==========

// 全局标志: 控制台是否支持 Unicode 花色符号
extern bool g_useUnicode;

// 检测控制台 Unicode 支持 (启动时调用一次)
bool checkUnicodeSupport();

// 将 rank 转为字符串: "2"~"10", "J", "Q", "K", "A"
std::string rankToString(int rank);

// 将单张牌转为显示字符串
// Unicode 模式: "A♠"  "K♥"  "10♦"  "5♣"
// 中文回退模式: "黑桃A"  "红心K"  "方片10"  "梅花5"
std::string cardToString(const Card& card);

// 牌背 (未翻开的牌)
std::string cardBackString();

#endif // CARD_H
