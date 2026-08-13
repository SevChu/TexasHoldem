#include "GuiGame.h"

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>

namespace {

std::wstring categoryText(HandCategory category) {
    switch (category) {
        case HandCategory::RoyalFlush: return L"皇家同花顺";
        case HandCategory::StraightFlush: return L"同花顺";
        case HandCategory::FourOfAKind: return L"四条";
        case HandCategory::FullHouse: return L"葫芦";
        case HandCategory::Flush: return L"同花";
        case HandCategory::Straight: return L"顺子";
        case HandCategory::ThreeOfAKind: return L"三条";
        case HandCategory::TwoPair: return L"两对";
        case HandCategory::OnePair: return L"一对";
        default: return L"高牌";
    }
}

HandValue evaluateKnownCards(const std::vector<Card>& cards) {
    HandValue best;
    const int n = static_cast<int>(cards.size());
    if (n < 5) return best;

    for (int a = 0; a < n - 4; ++a) {
        for (int b = a + 1; b < n - 3; ++b) {
            for (int c = b + 1; c < n - 2; ++c) {
                for (int d = c + 1; d < n - 1; ++d) {
                    for (int e = d + 1; e < n; ++e) {
                        std::array<Card, 5> combo = {
                            cards[a], cards[b], cards[c], cards[d], cards[e]
                        };
                        HandValue value = evaluate5(combo);
                        if (value > best) best = value;
                    }
                }
            }
        }
    }
    return best;
}

} // namespace

GuiGame::GuiGame() {
    std::random_device rd;
    rng_.seed(rd());
}

void GuiGame::setMonteCarloIterations(int iterations) {
    monteCarloIterations_ = std::max(20, std::min(5000, iterations));
}

void GuiGame::configure(int playerCount, int startingChips, int humanCount) {
    playerCount = std::max(2, std::min(9, playerCount));
    humanCount = std::max(1, std::min(playerCount, humanCount));
    std::vector<bool> humanSeats(playerCount, false);
    for (int i = 0; i < humanCount; ++i) humanSeats[i] = true;
    configure(playerCount, startingChips, humanSeats);
}

void GuiGame::configure(int playerCount, int startingChips,
                        const std::vector<bool>& requestedHumanSeats) {
    playerCount = std::max(2, std::min(9, playerCount));
    std::vector<bool> humanSeats(playerCount, false);
    for (int i = 0; i < playerCount && i < static_cast<int>(requestedHumanSeats.size()); ++i) {
        humanSeats[i] = requestedHumanSeats[i];
    }
    if (std::none_of(humanSeats.begin(), humanSeats.end(), [](bool human) { return human; })) {
        humanSeats[0] = true;
    }
    // 限制引擎入口，避免极端外部参数使底池和边池的 int 运算溢出。
    startingChips_ = std::clamp(startingChips, 100, 1000000);
    bigBlind_ = std::max(2, startingChips_ / 100);
    if (bigBlind_ % 2 != 0) ++bigBlind_;
    smallBlind_ = std::max(1, bigBlind_ / 2);
    lastFullRaise_ = bigBlind_;

    players_.clear();
    players_.resize(playerCount);
    for (int i = 0; i < playerCount; ++i) {
        players_[i].isAI = !humanSeats[i];
        players_[i].name = players_[i].isAI
            ? L"电脑·座 " + std::to_wstring(i + 1)
            : L"玩家·座 " + std::to_wstring(i + 1);
        players_[i].chips = startingChips_;
    }
    dealerIndex_ = -1;
    handNumber_ = 0;
    activePlayersLastHand_ = 0;
    street_ = GuiStreet::HandOver;
    message_ = L"设置完成，点击“开始下一手”";
    lastAction_.clear();
    showdownLines_.clear();
}

int GuiGame::countAlive() const {
    int count = 0;
    for (const auto& player : players_) if (player.chips > 0) ++count;
    return count;
}

int GuiGame::countUnfolded() const {
    int count = 0;
    for (const auto& player : players_) {
        if (!player.folded && player.holeCards.size() == 2) ++count;
    }
    return count;
}

int GuiGame::countCanAct() const {
    int count = 0;
    for (int i = 0; i < playerCount(); ++i) if (validActor(i)) ++count;
    return count;
}

int GuiGame::nextAlive(int from) const {
    if (players_.empty()) return -1;
    for (int step = 1; step <= playerCount(); ++step) {
        int index = (from + step + playerCount()) % playerCount();
        if (players_[index].chips > 0) return index;
    }
    return -1;
}

bool GuiGame::validActor(int idx) const {
    if (idx < 0 || idx >= playerCount()) return false;
    const auto& player = players_[idx];
    return !player.folded && !player.allIn && player.chips > 0 && player.holeCards.size() == 2;
}

int GuiGame::nextCanAct(int from) const {
    if (players_.empty()) return -1;
    for (int step = 1; step <= playerCount(); ++step) {
        int index = (from + step + playerCount()) % playerCount();
        if (validActor(index)) return index;
    }
    return -1;
}

void GuiGame::startNewHand() {
    if (players_.size() < 2) return;
    if (countAlive() <= 1) {
        street_ = GuiStreet::GameOver;
        for (const auto& player : players_) {
            if (player.chips > 0) message_ = player.name + L" 获得冠军";
        }
        return;
    }

    const int aliveNow = countAlive();
    const int previousBigBlind = bigBlindIndex_;
    ++handNumber_;

    if (aliveNow == 2) {
        if (activePlayersLastHand_ != 2 && previousBigBlind >= 0
            && previousBigBlind < playerCount() && players_[previousBigBlind].chips > 0) {
            // 从多人桌进入单挑时，上一手大盲改任按钮/小盲，避免连续两手大盲。
            dealerIndex_ = previousBigBlind;
        } else {
            dealerIndex_ = nextAlive(dealerIndex_);
        }
    } else {
        // TDA 锦标赛采用死按钮：按物理座位移动一格，允许按钮停在空座。
        dealerIndex_ = (dealerIndex_ + 1 + playerCount()) % playerCount();
    }
    activePlayersLastHand_ = aliveNow;
    deck_.reset();
    communityCards_.clear();
    pot_ = 0;
    currentBet_ = 0;
    lastFullRaise_ = bigBlind_;
    showdownLines_.clear();
    lastAction_.clear();

    for (auto& player : players_) {
        player.folded = player.chips <= 0;
        player.allIn = false;
        player.hasActed = false;
        player.canRaise = true;
        player.currentRoundBet = 0;
        player.totalBetThisHand = 0;
        player.chipsAtHandStart = player.chips;
        player.payoutThisHand = 0;
        player.lastBetFaced = 0;
        player.holeCards.clear();
    }

    dealHoleCards();
    postBlinds();
    street_ = GuiStreet::PreFlop;
    currentPlayer_ = nextCanAct(bigBlindIndex_);
    message_ = L"翻牌前";

    if (currentPlayer_ < 0) advanceStreetOrShowdown();
}

void GuiGame::dealHoleCards() {
    // 正式牌序：每轮每人一张，共两轮。
    for (int round = 0; round < 2; ++round) {
        int index = dealerIndex_;
        for (int dealt = 0; dealt < playerCount(); ++dealt) {
            index = (index + 1) % playerCount();
            if (players_[index].chips > 0) {
                players_[index].holeCards.push_back(deck_.dealCard());
            }
        }
    }
}

void GuiGame::postBlinds() {
    if (countAlive() == 2) {
        smallBlindIndex_ = dealerIndex_;
        bigBlindIndex_ = nextAlive(dealerIndex_);
    } else {
        smallBlindIndex_ = nextAlive(dealerIndex_);
        bigBlindIndex_ = nextAlive(smallBlindIndex_);
    }

    auto post = [this](int idx, int amount) {
        int paid = std::min(amount, players_[idx].chips);
        players_[idx].chips -= paid;
        players_[idx].currentRoundBet += paid;
        players_[idx].totalBetThisHand += paid;
        pot_ += paid;
        if (players_[idx].chips == 0) players_[idx].allIn = true;
    };
    post(smallBlindIndex_, smallBlind_);
    post(bigBlindIndex_, bigBlind_);

    // 无限注中短码大盲不会降低完整大盲的 bring-in。
    currentBet_ = bigBlind_;
    lastFullRaise_ = bigBlind_;
}

void GuiGame::dealCommunity(int count) {
    deck_.dealCard(); // 烧牌
    for (int i = 0; i < count; ++i) communityCards_.push_back(deck_.dealCard());
}

void GuiGame::beginBettingRound() {
    currentBet_ = 0;
    lastFullRaise_ = bigBlind_;
    for (auto& player : players_) {
        player.currentRoundBet = 0;
        player.hasActed = false;
        player.canRaise = true;
        player.lastBetFaced = 0;
    }
    currentPlayer_ = nextCanAct(dealerIndex_);
}

int GuiGame::callAmountFor(int idx) const {
    if (idx < 0 || idx >= playerCount()) return 0;
    return std::max(0, currentBet_ - players_[idx].currentRoundBet);
}

int GuiGame::callAmount() const {
    return callAmountFor(currentPlayer_);
}

bool GuiGame::raiseRightsOpen(int idx) const {
    if (!validActor(idx)) return false;
    const auto& player = players_[idx];
    if (player.canRaise) return true;
    // 多个不足额全下累计达到一次完整加注时，重新开放加注权。
    return currentBet_ - player.lastBetFaced >= lastFullRaise_;
}

int GuiGame::minimumRaiseTo() const {
    if (currentPlayer_ < 0) return 0;
    if (currentBet_ == 0) return bigBlind_;
    return currentBet_ + lastFullRaise_;
}

int GuiGame::maximumRaiseTo() const {
    if (currentPlayer_ < 0) return 0;
    const auto& player = players_[currentPlayer_];
    return player.currentRoundBet + player.chips;
}

bool GuiGame::canHumanRaise() const {
    return waitingForHuman() && raiseRightsOpen(currentPlayer_)
        && maximumRaiseTo() > currentBet_;
}

bool GuiGame::waitingForHuman() const {
    return currentPlayer_ >= 0 && validActor(currentPlayer_)
        && !players_[currentPlayer_].isAI
        && street_ >= GuiStreet::PreFlop && street_ <= GuiStreet::River;
}

bool GuiGame::roundComplete() const {
    for (const auto& player : players_) {
        if (player.folded || player.allIn || player.chips <= 0 || player.holeCards.size() != 2) continue;
        if (!player.hasActed || player.currentRoundBet < currentBet_) return false;
    }
    return true;
}

bool GuiGame::act(GuiActionType action, int raiseTo) {
    if (!validActor(currentPlayer_)) return false;
    GuiPlayer& player = players_[currentPlayer_];
    const int actor = currentPlayer_;
    const int oldCurrentBet = currentBet_;
    const int call = callAmountFor(actor);
    const int maxTo = player.currentRoundBet + player.chips;

    if (action == GuiActionType::Fold) {
        player.folded = true;
        player.hasActed = true;
        player.canRaise = false;
        player.lastBetFaced = oldCurrentBet;
        lastAction_ = player.name + L" 弃牌";
        advanceAfterAction();
        return true;
    }

    if (action == GuiActionType::CheckCall) {
        int target = std::min(currentBet_, maxTo);
        int paid = std::max(0, target - player.currentRoundBet);
        player.chips -= paid;
        player.currentRoundBet += paid;
        player.totalBetThisHand += paid;
        pot_ += paid;
        player.hasActed = true;
        player.canRaise = false;
        player.lastBetFaced = oldCurrentBet;
        if (player.chips == 0) player.allIn = true;
        if (call == 0) lastAction_ = player.name + L" 过牌";
        else if (player.allIn && player.currentRoundBet < currentBet_)
            lastAction_ = player.name + L" 全下跟注 " + std::to_wstring(paid);
        else lastAction_ = player.name + L" 跟注 " + std::to_wstring(paid);
        advanceAfterAction();
        return true;
    }

    if (action == GuiActionType::AllIn) raiseTo = maxTo;
    if (action != GuiActionType::RaiseTo && action != GuiActionType::AllIn) return false;
    if (!raiseRightsOpen(actor) && raiseTo > currentBet_) return false;
    if (raiseTo <= player.currentRoundBet || raiseTo > maxTo) return false;

    const bool isAllIn = (raiseTo == maxTo);
    if (raiseTo <= currentBet_) {
        // 短码全下跟注。
        if (!isAllIn) return false;
        return act(GuiActionType::CheckCall);
    }

    const int raiseSize = raiseTo - currentBet_;
    const int required = (currentBet_ == 0) ? bigBlind_ : lastFullRaise_;
    if (raiseSize < required && !isAllIn) return false;

    int paid = raiseTo - player.currentRoundBet;
    player.chips -= paid;
    player.currentRoundBet = raiseTo;
    player.totalBetThisHand += paid;
    pot_ += paid;
    player.hasActed = true;
    player.canRaise = false;
    player.lastBetFaced = raiseTo;
    if (player.chips == 0) player.allIn = true;

    currentBet_ = raiseTo;
    if (raiseSize >= required) {
        lastFullRaise_ = raiseSize;
        for (int i = 0; i < playerCount(); ++i) {
            if (i == actor || !validActor(i)) continue;
            players_[i].hasActed = false;
            players_[i].canRaise = true;
        }
    }

    lastAction_ = player.name + (player.allIn ? L" 全下至 " : L" 加注至 ")
        + std::to_wstring(raiseTo);
    advanceAfterAction();
    return true;
}

void GuiGame::advanceAfterAction() {
    if (countUnfolded() <= 1) {
        awardLastPlayer();
        return;
    }
    if (roundComplete()) {
        advanceStreetOrShowdown();
        return;
    }

    int next = nextCanAct(currentPlayer_);
    if (next < 0) {
        advanceStreetOrShowdown();
        return;
    }
    currentPlayer_ = next;
}

void GuiGame::advanceStreetOrShowdown() {
    currentPlayer_ = -1;

    // 所有未弃牌玩家都全下时，直接补齐公共牌。
    if (countCanAct() <= 1) {
        while (communityCards_.size() < 5) {
            dealCommunity(communityCards_.empty() ? 3 : 1);
        }
        showdown();
        return;
    }

    switch (street_) {
        case GuiStreet::PreFlop:
            dealCommunity(3);
            street_ = GuiStreet::Flop;
            message_ = L"翻牌";
            beginBettingRound();
            break;
        case GuiStreet::Flop:
            dealCommunity(1);
            street_ = GuiStreet::Turn;
            message_ = L"转牌";
            beginBettingRound();
            break;
        case GuiStreet::Turn:
            dealCommunity(1);
            street_ = GuiStreet::River;
            message_ = L"河牌";
            beginBettingRound();
            break;
        case GuiStreet::River:
            showdown();
            break;
        default:
            break;
    }

    // 一名可行动玩家面对全下时仍需响应；已跟平则直接跑牌。
    if (currentPlayer_ >= 0 && roundComplete()) advanceStreetOrShowdown();
}

void GuiGame::awardLastPlayer() {
    showdownLines_.clear();
    int winner = -1;
    for (int i = 0; i < playerCount(); ++i) {
        if (!players_[i].folded && players_[i].holeCards.size() == 2) {
            winner = i;
            break;
        }
    }

    if (winner >= 0) {
        int refunded = 0;
        int won = 0;
        showdownLines_.push_back(L"其他玩家均弃牌");
        for (const auto& layer : calculatePots()) {
            if (layer.contributors.size() == 1) {
                const int recipient = layer.contributors.front();
                players_[recipient].chips += layer.amount;
                players_[recipient].payoutThisHand += layer.amount;
                refunded += layer.amount;
                showdownLines_.push_back(L"未跟注筹码 " + std::to_wstring(layer.amount)
                    + L" → 退回 " + players_[recipient].name);
            } else {
                players_[winner].chips += layer.amount;
                players_[winner].payoutThisHand += layer.amount;
                won += layer.amount;
            }
        }
        message_ = players_[winner].name + L" 赢得已跟注底池 " + std::to_wstring(won);
        if (refunded > 0) message_ += L"，另退回 " + std::to_wstring(refunded);
        lastAction_ = message_;
        showdownLines_.push_back(message_);
    }
    for (const auto& player : players_) {
        if (player.holeCards.size() != 2) continue;
        int net = player.chips - player.chipsAtHandStart;
        showdownLines_.push_back(player.name + L"：本手 "
            + (net >= 0 ? L"+" : L"") + std::to_wstring(net));
    }
    pot_ = 0;
    currentPlayer_ = -1;
    street_ = GuiStreet::HandOver;
}

HandValue GuiGame::evaluatePlayer(int idx) const {
    std::vector<Card> cards = players_[idx].holeCards;
    cards.insert(cards.end(), communityCards_.begin(), communityCards_.end());
    return evaluateKnownCards(cards);
}

std::vector<GuiPot> GuiGame::calculatePots() const {
    std::set<int> uniqueLevels;
    for (const auto& player : players_) {
        if (player.totalBetThisHand > 0) uniqueLevels.insert(player.totalBetThisHand);
    }

    std::vector<GuiPot> pots;
    int previous = 0;
    for (int level : uniqueLevels) {
        std::vector<int> contributors;
        std::vector<int> eligible;
        for (int i = 0; i < playerCount(); ++i) {
            if (players_[i].totalBetThisHand >= level) {
                contributors.push_back(i);
                if (!players_[i].folded && players_[i].holeCards.size() == 2) eligible.push_back(i);
            }
        }
        int amount = (level - previous) * static_cast<int>(contributors.size());
        if (amount > 0) pots.push_back({amount, eligible, contributors});
        previous = level;
    }
    return pots;
}

std::vector<int> GuiGame::clockwiseWinnerOrder(const std::vector<int>& winners) const {
    std::vector<int> ordered = winners;
    std::sort(ordered.begin(), ordered.end(), [this](int a, int b) {
        int da = (a - dealerIndex_ + playerCount()) % playerCount();
        int db = (b - dealerIndex_ + playerCount()) % playerCount();
        if (da == 0) da = playerCount();
        if (db == 0) db = playerCount();
        return da < db;
    });
    return ordered;
}

void GuiGame::showdown() {
    street_ = GuiStreet::Showdown;
    currentPlayer_ = -1;
    showdownLines_.clear();

    for (int i = 0; i < playerCount(); ++i) {
        if (players_[i].folded || players_[i].holeCards.size() != 2) continue;
        HandValue value = evaluatePlayer(i);
        showdownLines_.push_back(players_[i].name + L"：" + categoryText(value.category));
    }

    const auto settlementPots = calculatePots();
    int calculatedPotTotal = 0;
    for (const auto& layer : settlementPots) calculatedPotTotal += layer.amount;
    if (calculatedPotTotal != pot_) {
        showdownLines_.push_back(L"结算校验：底池显示 " + std::to_wstring(pot_)
            + L"，贡献分层 " + std::to_wstring(calculatedPotTotal)
            + L"；以实际贡献分层为准");
    }

    int contestedPotIndex = 0;
    for (const auto& sidePot : settlementPots) {
        // 只有一人达到该贡献层级，说明超出的下注没有被任何人跟注，必须原路退回。
        if (sidePot.contributors.size() == 1) {
            int recipient = sidePot.contributors[0];
            players_[recipient].chips += sidePot.amount;
            players_[recipient].payoutThisHand += sidePot.amount;
            showdownLines_.push_back(L"未跟注筹码 " + std::to_wstring(sidePot.amount)
                + L" → 退回 " + players_[recipient].name);
            continue;
        }

        // 正常行动中不会出现“多人贡献但无人有资格”的层；保守处理为按最后贡献者退回，
        // 避免异常状态下筹码凭空消失。
        if (sidePot.eligible.empty()) {
            int recipient = sidePot.contributors.back();
            players_[recipient].chips += sidePot.amount;
            players_[recipient].payoutThisHand += sidePot.amount;
            showdownLines_.push_back(L"异常无资格层 " + std::to_wstring(sidePot.amount)
                + L" → 退回 " + players_[recipient].name);
            continue;
        }

        std::vector<int> winners;
        HandValue best;
        for (int idx : sidePot.eligible) {
            HandValue value = evaluatePlayer(idx);
            if (winners.empty() || value > best) {
                winners.assign(1, idx);
                best = value;
            } else if (value == best) {
                winners.push_back(idx);
            }
        }
        winners = clockwiseWinnerOrder(winners);
        int share = sidePot.amount / static_cast<int>(winners.size());
        int remainder = sidePot.amount % static_cast<int>(winners.size());
        std::vector<int> awards(winners.size(), 0);
        for (size_t i = 0; i < winners.size(); ++i) {
            int award = share + (static_cast<int>(i) < remainder ? 1 : 0);
            awards[i] = award;
            players_[winners[i]].chips += award;
            players_[winners[i]].payoutThisHand += award;
        }

        std::wstring potName = contestedPotIndex == 0
            ? L"主池"
            : L"边池 " + std::to_wstring(contestedPotIndex);
        ++contestedPotIndex;
        if (sidePot.eligible.size() == 1) potName += L"（无竞争）";
        std::wstring line = potName + L" " + std::to_wstring(sidePot.amount) + L" → ";
        for (size_t i = 0; i < winners.size(); ++i) {
            if (i) line += L"、";
            line += players_[winners[i]].name + L" +" + std::to_wstring(awards[i]);
        }
        showdownLines_.push_back(line);
    }

    showdownLines_.push_back(L"—— 本手净变化 ——");
    for (const auto& player : players_) {
        if (player.holeCards.size() != 2) continue;
        int net = player.chips - player.chipsAtHandStart;
        showdownLines_.push_back(player.name + L"：投入 "
            + std::to_wstring(player.totalBetThisHand) + L"，收回/赢得 "
            + std::to_wstring(player.payoutThisHand) + L"，净变化 "
            + (net >= 0 ? L"+" : L"") + std::to_wstring(net));
    }

    pot_ = 0;
    message_ = L"摊牌完成";
    street_ = GuiStreet::HandOver;
}

int GuiGame::classifyPreflop(const GuiPlayer& player) const {
    if (player.holeCards.size() != 2) return 5;
    int high = std::max(player.holeCards[0].rank, player.holeCards[1].rank);
    int low = std::min(player.holeCards[0].rank, player.holeCards[1].rank);
    bool pair = high == low;
    bool suited = player.holeCards[0].suit == player.holeCards[1].suit;
    if ((pair && high >= 12) || (high == 14 && low == 13 && suited)) return 1;
    if ((pair && high >= 10) || (high == 14 && low >= 12) || (high == 13 && low == 12 && suited)) return 2;
    if ((pair && high >= 8) || (suited && high >= 13 && low >= 10)) return 3;
    if (pair || (suited && high == 14) || (suited && high - low == 1 && high >= 7)) return 4;
    return 5;
}

double GuiGame::estimateEquityMonteCarlo(int idx, int iterations) {
    if (idx < 0 || idx >= playerCount() || players_[idx].holeCards.size() != 2) return 0.0;

    std::vector<int> opponents;
    for (int i = 0; i < playerCount(); ++i) {
        if (i != idx && !players_[i].folded && players_[i].holeCards.size() == 2) {
            opponents.push_back(i);
        }
    }
    if (opponents.empty()) return 1.0;

    auto isKnown = [this, idx](Suit suit, int rank) {
        for (const auto& card : players_[idx].holeCards) {
            if (card.suit == suit && card.rank == rank) return true;
        }
        for (const auto& card : communityCards_) {
            if (card.suit == suit && card.rank == rank) return true;
        }
        return false;
    };

    std::vector<Card> unseen;
    unseen.reserve(52);
    for (int suit = 0; suit < 4; ++suit) {
        for (int rank = 2; rank <= 14; ++rank) {
            Suit cardSuit = static_cast<Suit>(suit);
            if (!isKnown(cardSuit, rank)) unseen.emplace_back(cardSuit, rank);
        }
    }

    const int missingBoard = 5 - static_cast<int>(communityCards_.size());
    const int required = missingBoard + static_cast<int>(opponents.size()) * 2;
    if (required > static_cast<int>(unseen.size())) return 0.0;

    double equityTotal = 0.0;
    for (int simulation = 0; simulation < iterations; ++simulation) {
        std::shuffle(unseen.begin(), unseen.end(), rng_);
        int cursor = 0;

        std::vector<Card> board = communityCards_;
        for (int i = 0; i < missingBoard; ++i) board.push_back(unseen[cursor++]);

        std::vector<Card> heroCards = players_[idx].holeCards;
        heroCards.insert(heroCards.end(), board.begin(), board.end());
        HandValue heroValue = evaluateKnownCards(heroCards);

        bool heroBest = true;
        int tiedWinners = 1;
        for (size_t opponent = 0; opponent < opponents.size(); ++opponent) {
            std::vector<Card> opponentCards = {unseen[cursor], unseen[cursor + 1]};
            cursor += 2;
            opponentCards.insert(opponentCards.end(), board.begin(), board.end());
            HandValue opponentValue = evaluateKnownCards(opponentCards);
            if (opponentValue > heroValue) {
                heroBest = false;
                break;
            }
            if (opponentValue == heroValue) ++tiedWinners;
        }
        if (heroBest) equityTotal += 1.0 / tiedWinners;
    }
    return equityTotal / iterations;
}

GuiActionType GuiGame::chooseAIAction(int idx, int& raiseTo) {
    const GuiPlayer& player = players_[idx];
    int call = callAmountFor(idx);
    int maxTo = player.currentRoundBet + player.chips;
    bool mayRaise = raiseRightsOpen(idx) && maxTo > currentBet_;
    std::uniform_real_distribution<double> chance(0.0, 1.0);

    int opponents = 0;
    for (int i = 0; i < playerCount(); ++i) {
        if (i != idx && !players_[i].folded && players_[i].holeCards.size() == 2) ++opponents;
    }
    int iterations = monteCarloIterations_;
    if (street_ == GuiStreet::Turn || street_ == GuiStreet::River) iterations = iterations * 5 / 4;
    lastAiEquityEstimate_ = estimateEquityMonteCarlo(idx, iterations);

    const double baseline = 1.0 / std::max(2, opponents + 1);
    const double potOdds = call > 0 ? static_cast<double>(call) / (pot_ + call) : 0.0;
    int distance = (idx - dealerIndex_ + playerCount()) % playerCount();
    bool latePosition = distance == 0 || distance >= std::max(1, playerCount() - 2);
    double positionBonus = latePosition ? 0.025 : 0.0;
    int tier = classifyPreflop(player);

    auto valueRaise = [&]() -> GuiActionType {
        int fraction = street_ == GuiStreet::PreFlop ? 2 * bigBlind_
                                                     : std::max(bigBlind_, pot_ * 3 / 5);
        int desired = currentBet_ + std::max(lastFullRaise_, fraction);
        raiseTo = std::min(maxTo, std::max(minimumRaiseTo(), desired));
        return raiseTo == maxTo ? GuiActionType::AllIn : GuiActionType::RaiseTo;
    };

    // 顶部强度区间：价值下注或再加注。多人底池会自动要求更高的绝对胜率。
    double strongThreshold = std::max(0.48, baseline + 0.27) - positionBonus;
    double veryStrongThreshold = std::max(0.64, baseline + 0.38) - positionBonus;
    if (street_ == GuiStreet::PreFlop && tier == 1) strongThreshold -= 0.06;

    if (mayRaise && lastAiEquityEstimate_ >= (call > 0 ? veryStrongThreshold : strongThreshold)) {
        return valueRaise();
    }

    if (call > 0) {
        // 胜率超过底池赔率并保留小幅安全边际时跟注。
        double safetyMargin = street_ == GuiStreet::PreFlop ? 0.045 : 0.025;
        if (latePosition) safetyMargin -= 0.01;
        if (lastAiEquityEstimate_ + 1e-9 >= potOdds + safetyMargin) {
            if (mayRaise && lastAiEquityEstimate_ >= strongThreshold
                && chance(rng_) < 0.22) return valueRaise();
            return GuiActionType::CheckCall;
        }
        return GuiActionType::Fold;
    }

    // 无人下注：中上胜率牌主动下注；弱牌只在后位进行低频诈唬。
    if (mayRaise && lastAiEquityEstimate_ >= baseline + 0.12 - positionBonus) {
        if (street_ != GuiStreet::PreFlop || tier <= 3 || latePosition) return valueRaise();
    }
    double bluffFrequency = latePosition && opponents <= 2 ? 0.09 : 0.025;
    if (mayRaise && chance(rng_) < bluffFrequency) return valueRaise();
    return GuiActionType::CheckCall;
}

bool GuiGame::runOneAIAction() {
    if (currentPlayer_ < 0 || !validActor(currentPlayer_) || !players_[currentPlayer_].isAI) return false;
    int raiseTo = 0;
    GuiActionType action = chooseAIAction(currentPlayer_, raiseTo);
    bool result = act(action, raiseTo);
    if (result) {
        int percent = static_cast<int>(lastAiEquityEstimate_ * 100.0 + 0.5);
        lastAction_ += L" · MC胜率 " + std::to_wstring(percent) + L"%";
    }
    return result;
}
