/**
 * Card.cpp - 牌面表示与牌组管理 实现
 *
 * 洗牌: 使用 Windows 系统密码学随机数源 BCryptGenRandom，并以拒绝采样
 *   消除取模偏差；随机源失败时停止发牌，不回退到可预测伪随机数。
 * 显示: 自动检测 Unicode 支持, 失败则回退中文格式
 */

#include "Card.h"
#include <iostream>
#include <cstdint>
#include <limits>
#include <stdexcept>

// Windows 高精度性能计数器
#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#endif

// 全局 Unicode 标志 (默认 false, 启动时检测)
bool g_useUnicode = false;

// ========== 安全随机数 ==========

namespace {

std::uint32_t secureRandom32() {
    std::uint32_t value = 0;
    const NTSTATUS status = BCryptGenRandom(nullptr,
        reinterpret_cast<PUCHAR>(&value), sizeof(value), BCRYPT_USE_SYSTEM_PREFERRED_RNG);
    if (!BCRYPT_SUCCESS(status)) {
        throw std::runtime_error("Windows secure random generator failed");
    }
    return value;
}

std::uint32_t secureRandomBelow(std::uint32_t upperExclusive) {
    if (upperExclusive <= 1) return 0;
    const std::uint64_t range = static_cast<std::uint64_t>(
        std::numeric_limits<std::uint32_t>::max()) + 1ULL;
    const std::uint64_t acceptedRange = range - (range % upperExclusive);
    std::uint32_t value;
    do {
        value = secureRandom32();
    } while (static_cast<std::uint64_t>(value) >= acceptedRange);
    return value % upperExclusive;
}

} // anonymous namespace

// ========== Deck 类实现 ==========

Deck::Deck() : nextIndex_(0) {
    reset();
}

void Deck::reset() {
    cards_.clear();
    // 构建52张牌: 4种花色 x 13种点数 (2~14)
    for (int suit = 0; suit < 4; ++suit) {
        for (int rank = 2; rank <= 14; ++rank) {
            cards_.emplace_back(static_cast<Suit>(suit), rank);
        }
    }
    shuffle();
}

void Deck::shuffle() {
    // 密码学安全 Fisher-Yates；拒绝采样保证每个位置等概率。
    for (std::size_t i = cards_.size(); i > 1; --i) {
        const std::size_t j = secureRandomBelow(static_cast<std::uint32_t>(i));
        std::swap(cards_[i - 1], cards_[j]);
    }
    nextIndex_ = 0;
}

Card Deck::dealCard() {
    if (nextIndex_ >= cards_.size()) {
        throw std::out_of_range("Cannot deal from an empty deck");
    }
    return cards_[nextIndex_++];
}

int Deck::remaining() const {
    return static_cast<int>(cards_.size() - nextIndex_);
}

// ========== Unicode 检测 ==========

bool checkUnicodeSupport() {
    std::cout << "\n========================================\n";
    std::cout << "  检测 Unicode 显示支持...\n";
    std::cout << "  请观察下方花色符号是否正常显示:\n\n";
    std::cout << "    Unicode 模式:  A♠  K♥  Q♦  J♣  10♠\n";
    std::cout << "    中文回退模式: 黑桃A 红心K 方片Q 梅花J 黑桃10\n\n";
    std::cout << "  上面的 Unicode 花色符号显示正常吗? (Y/N): ";

    char answer;
    std::cin >> answer;
    std::cin.ignore(10000, '\n');

    if (answer == 'Y' || answer == 'y') {
        std::cout << "  已选择 Unicode 模式\n";
        std::cout << "========================================\n\n";
        return true;
    } else {
        std::cout << "  已选择中文回退模式\n";
        std::cout << "========================================\n\n";
        return false;
    }
}

// ========== 牌面字符串转换 ==========

std::string rankToString(int rank) {
    switch (rank) {
        case 14: return "A";
        case 13: return "K";
        case 12: return "Q";
        case 11: return "J";
        default: return std::to_string(rank);
    }
}

std::string cardToString(const Card& card) {
    std::string rankStr = rankToString(card.rank);

    if (g_useUnicode) {
        const char* suitSymbol = "";
        switch (card.suit) {
            case Suit::Spades:   suitSymbol = "♠"; break;
            case Suit::Hearts:   suitSymbol = "♥"; break;
            case Suit::Diamonds: suitSymbol = "♦"; break;
            case Suit::Clubs:    suitSymbol = "♣"; break;
        }
        return rankStr + suitSymbol;
    } else {
        // 中文回退: 方片4, 梅花6 等格式
        const char* suitName = "";
        switch (card.suit) {
            case Suit::Spades:   suitName = "黑桃"; break;
            case Suit::Hearts:   suitName = "红心"; break;
            case Suit::Diamonds: suitName = "方片"; break;
            case Suit::Clubs:    suitName = "梅花"; break;
        }
        return std::string(suitName) + rankStr;
    }
}

std::string cardBackString() {
    if (g_useUnicode) {
        return "[--]";
    } else {
        return "[？]";
    }
}
