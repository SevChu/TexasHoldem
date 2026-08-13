#include "GuiGame.h"

#include <array>
#include <cassert>
#include <iostream>
#include <numeric>
#include <set>
#include <vector>

struct GuiGameTestAccess {
    static void settle(GuiGame& game, std::vector<GuiPlayer> players,
                       const std::vector<Card>& board, int dealerIndex) {
        game.players_ = std::move(players);
        game.communityCards_ = board;
        game.dealerIndex_ = dealerIndex;
        game.pot_ = 0;
        for (const auto& player : game.players_) game.pot_ += player.totalBetThisHand;
        game.street_ = GuiStreet::River;
        game.showdown();
    }

    static void awardFoldWin(GuiGame& game, std::vector<GuiPlayer> players, int pot) {
        game.players_ = std::move(players);
        game.pot_ = pot;
        game.awardLastPlayer();
    }

    static void setRotationState(GuiGame& game, int dealerIndex, int bigBlindIndex,
                                 int activePlayersLastHand, int handNumber,
                                 const std::vector<int>& stacks) {
        game.dealerIndex_ = dealerIndex;
        game.bigBlindIndex_ = bigBlindIndex;
        game.activePlayersLastHand_ = activePlayersLastHand;
        game.handNumber_ = handNumber;
        for (int i = 0; i < static_cast<int>(stacks.size()); ++i) {
            game.players_[i].chips = stacks[i];
        }
    }

    static void setBettingState(GuiGame& game, int currentPlayer, int currentBet,
                                int lastFullRaise, const std::vector<GuiPlayer>& players) {
        game.players_ = players;
        game.currentPlayer_ = currentPlayer;
        game.currentBet_ = currentBet;
        game.lastFullRaise_ = lastFullRaise;
        game.street_ = GuiStreet::Flop;
        game.pot_ = 0;
        for (const auto& player : players) game.pot_ += player.totalBetThisHand;
    }
};

namespace {

Card c(Suit suit, int rank) { return Card(suit, rank); }

GuiPlayer settlementPlayer(const std::wstring& name, int startingChips,
                           int contribution, Card first, Card second,
                           bool folded = false) {
    GuiPlayer player;
    player.name = name;
    player.chipsAtHandStart = startingChips;
    player.chips = startingChips - contribution;
    player.totalBetThisHand = contribution;
    player.folded = folded;
    player.holeCards = {first, second};
    return player;
}

void testHandEvaluator() {
    std::array<Card, 5> wheel = {c(Suit::Spades, 14), c(Suit::Hearts, 2),
        c(Suit::Clubs, 3), c(Suit::Diamonds, 4), c(Suit::Spades, 5)};
    HandValue wheelValue = evaluate5(wheel);
    assert(wheelValue.category == HandCategory::Straight);
    assert(wheelValue.tiebreaker[0] == 5);

    std::array<Card, 5> fullHouse = {c(Suit::Spades, 13), c(Suit::Hearts, 13),
        c(Suit::Clubs, 13), c(Suit::Diamonds, 9), c(Suit::Spades, 9)};
    HandValue fullHouseValue = evaluate5(fullHouse);
    assert(fullHouseValue.category == HandCategory::FullHouse);
    assert(fullHouseValue.tiebreaker[0] == 13);
    assert(fullHouseValue.tiebreaker[1] == 9);

    std::vector<Card> seven = {c(Suit::Spades, 14), c(Suit::Spades, 13),
        c(Suit::Spades, 12), c(Suit::Spades, 11), c(Suit::Spades, 10),
        c(Suit::Hearts, 2), c(Suit::Clubs, 2)};
    assert(evaluateBest(seven).category == HandCategory::RoyalFlush);
}

void testFullDeck() {
    Deck deck;
    std::set<std::pair<int, int>> uniqueCards;
    for (int i = 0; i < 52; ++i) {
        Card card = deck.dealCard();
        assert(card.rank >= 2 && card.rank <= 14);
        int suit = static_cast<int>(card.suit);
        assert(suit >= 0 && suit < 4);
        uniqueCards.insert({suit, card.rank});
    }
    assert(uniqueCards.size() == 52);
    assert(deck.remaining() == 0);
    bool exhaustedDeckRejected = false;
    try {
        (void)deck.dealCard();
    } catch (const std::out_of_range&) {
        exhaustedDeckRejected = true;
    }
    assert(exhaustedDeckRejected);
}

void testInvalidEvaluatorInputIsRejected() {
    std::array<Card, 5> invalid = {c(Suit::Spades, 15), c(Suit::Hearts, 2),
        c(Suit::Clubs, 3), c(Suit::Diamonds, 4), c(Suit::Spades, 5)};
    bool invalidCardRejected = false;
    try {
        (void)evaluate5(invalid);
    } catch (const std::invalid_argument&) {
        invalidCardRejected = true;
    }
    assert(invalidCardRejected);

    bool wrongCountRejected = false;
    try {
        (void)evaluateBest(std::vector<Card>(6));
    } catch (const std::invalid_argument&) {
        wrongCountRejected = true;
    }
    assert(wrongCountRejected);
}

void testAllFiveCardHandCategoryFrequencies() {
    std::vector<Card> deck;
    deck.reserve(52);
    for (int suit = 0; suit < 4; ++suit) {
        for (int rank = 2; rank <= 14; ++rank) {
            deck.emplace_back(static_cast<Suit>(suit), rank);
        }
    }

    std::array<long long, 10> counts{};
    for (int a = 0; a < 48; ++a) {
        for (int b = a + 1; b < 49; ++b) {
            for (int cIndex = b + 1; cIndex < 50; ++cIndex) {
                for (int d = cIndex + 1; d < 51; ++d) {
                    for (int e = d + 1; e < 52; ++e) {
                        std::array<Card, 5> hand = {
                            deck[a], deck[b], deck[cIndex], deck[d], deck[e]
                        };
                        ++counts[static_cast<int>(evaluate5(hand).category)];
                    }
                }
            }
        }
    }

    // 52选5的标准组合频数；同花顺不含单列的4种皇家同花顺。
    const std::array<long long, 10> expected = {
        1302540, 1098240, 123552, 54912, 10200,
        5108, 3744, 624, 36, 4
    };
    assert(counts == expected);
    assert(std::accumulate(counts.begin(), counts.end(), 0LL) == 2598960LL);
}

void testExactHumanSeats() {
    GuiGame game;
    std::vector<bool> humanSeats = {false, true, false, false, true, false};
    game.configure(6, 1000, humanSeats);
    assert(game.players().size() == 6);
    for (int i = 0; i < 6; ++i) {
        assert(game.players()[i].isAI == !humanSeats[i]);
    }
    assert(game.players()[1].name.find(L"座 2") != std::wstring::npos);
    assert(game.players()[4].name.find(L"座 5") != std::wstring::npos);

    game.startNewHand();
    // 第一手庄家在座 1；发牌或行动开始后座位数组不得重排。
    assert(game.dealerIndex() == 0);
    assert(!game.players()[1].isAI);
    assert(!game.players()[4].isAI);
}

void testMainAndSidePotsWithDeadMoney() {
    GuiGame game;
    std::vector<Card> board = {c(Suit::Clubs, 2), c(Suit::Diamonds, 3),
        c(Suit::Hearts, 4), c(Suit::Spades, 9), c(Suit::Clubs, 13)};
    std::vector<GuiPlayer> players;
    players.push_back(settlementPlayer(L"P0", 500, 50,
        c(Suit::Spades, 14), c(Suit::Spades, 5)));       // 顺子，赢主池 200
    players.push_back(settlementPlayer(L"P1", 500, 100,
        c(Suit::Hearts, 13), c(Suit::Diamonds, 13)));    // 三条K，赢边池 150
    players.push_back(settlementPlayer(L"P2", 500, 200,
        c(Suit::Hearts, 9), c(Suit::Diamonds, 9)));      // 三条9，赢无竞争边池 200
    players.push_back(settlementPlayer(L"P3", 500, 200,
        c(Suit::Spades, 12), c(Suit::Hearts, 12), true));// 弃牌死钱

    GuiGameTestAccess::settle(game, players, board, 0);
    assert(game.players()[0].chips == 650);
    assert(game.players()[1].chips == 550);
    assert(game.players()[2].chips == 500);
    assert(game.players()[3].chips == 300);
    assert(game.players()[0].payoutThisHand == 200);
    assert(game.players()[1].payoutThisHand == 150);
    assert(game.players()[2].payoutThisHand == 200);
}

void testUncalledBetIsRefunded() {
    GuiGame game;
    std::vector<Card> board = {c(Suit::Clubs, 2), c(Suit::Diamonds, 3),
        c(Suit::Hearts, 4), c(Suit::Spades, 9), c(Suit::Clubs, 13)};
    std::vector<GuiPlayer> players;
    players.push_back(settlementPlayer(L"P0", 500, 100,
        c(Suit::Spades, 14), c(Suit::Spades, 5)));       // 赢主池 200
    players.push_back(settlementPlayer(L"P1", 500, 250,
        c(Suit::Hearts, 13), c(Suit::Diamonds, 13)));    // 退回未跟注 150

    GuiGameTestAccess::settle(game, players, board, 0);
    assert(game.players()[0].chips == 600);
    assert(game.players()[1].chips == 400);
    assert(game.players()[0].payoutThisHand == 200);
    assert(game.players()[1].payoutThisHand == 150);
    bool foundRefund = false;
    for (const auto& line : game.showdownLines()) {
        if (line.find(L"未跟注筹码 150") != std::wstring::npos) foundRefund = true;
    }
    assert(foundRefund);
}

void testSplitPotOddChipOrder() {
    GuiGame game;
    std::vector<Card> board = {c(Suit::Spades, 14), c(Suit::Diamonds, 13),
        c(Suit::Clubs, 12), c(Suit::Hearts, 11), c(Suit::Spades, 2)};
    std::vector<GuiPlayer> players;
    players.push_back(settlementPlayer(L"P0", 100, 5,
        c(Suit::Clubs, 10), c(Suit::Clubs, 3)));         // A高顺子
    players.push_back(settlementPlayer(L"P1", 100, 5,
        c(Suit::Clubs, 9), c(Suit::Diamonds, 9)));       // 一对
    players.push_back(settlementPlayer(L"P2", 100, 5,
        c(Suit::Diamonds, 10), c(Suit::Diamonds, 4)));   // 同A高顺子

    GuiGameTestAccess::settle(game, players, board, 0);
    // 底池15平分，余下1枚从庄家左侧第一个赢家开始；庄家是P0，因此P2先得零头。
    assert(game.players()[0].chips == 102);
    assert(game.players()[1].chips == 95);
    assert(game.players()[2].chips == 103);
}

void testEveryoneFoldsAward() {
    GuiGame game;
    std::vector<GuiPlayer> players;
    players.push_back(settlementPlayer(L"P0", 500, 50,
        c(Suit::Clubs, 2), c(Suit::Clubs, 3), true));
    players.push_back(settlementPlayer(L"P1", 500, 50,
        c(Suit::Hearts, 14), c(Suit::Hearts, 13)));
    GuiGameTestAccess::awardFoldWin(game, players, 100);
    assert(game.players()[0].chips == 450);
    assert(game.players()[1].chips == 550);
    assert(game.players()[1].payoutThisHand == 100);
}

void testFoldWinReturnsUncalledExcess() {
    GuiGame game;
    std::vector<GuiPlayer> players;
    players.push_back(settlementPlayer(L"P0", 500, 100,
        c(Suit::Clubs, 2), c(Suit::Clubs, 3), true));
    players.push_back(settlementPlayer(L"P1", 500, 250,
        c(Suit::Hearts, 14), c(Suit::Hearts, 13)));
    GuiGameTestAccess::awardFoldWin(game, players, 350);

    assert(game.players()[0].chips == 400);
    assert(game.players()[1].chips == 600);
    assert(game.players()[1].payoutThisHand == 350);
    bool foundRefund = false;
    for (const auto& line : game.showdownLines()) {
        if (line.find(L"未跟注筹码 150") != std::wstring::npos) foundRefund = true;
    }
    assert(foundRefund);
}

void testTournamentDeadButtonAndHeadsUpTransition() {
    GuiGame deadButtonGame;
    deadButtonGame.configure(5, 1000, 5);
    // 上一手按钮座1；座2已淘汰。多人桌下一手按钮仍移动到物理座2（死按钮）。
    GuiGameTestAccess::setRotationState(deadButtonGame, 0, 2, 4, 1,
                                        {1000, 0, 1000, 1000, 1000});
    deadButtonGame.startNewHand();
    assert(deadButtonGame.dealerIndex() == 1);
    assert(deadButtonGame.smallBlindIndex() == 2);
    assert(deadButtonGame.bigBlindIndex() == 3);
    assert(deadButtonGame.currentPlayer() == 4);

    GuiGame headsUpGame;
    headsUpGame.configure(3, 1000, 3);
    // 从三人转入单挑：上一手大盲座3仍在，因此座3改任按钮/小盲，不能再次下大盲。
    GuiGameTestAccess::setRotationState(headsUpGame, 0, 2, 3, 1,
                                        {1000, 0, 1000});
    headsUpGame.startNewHand();
    assert(headsUpGame.dealerIndex() == 2);
    assert(headsUpGame.smallBlindIndex() == 2);
    assert(headsUpGame.bigBlindIndex() == 0);
    assert(headsUpGame.currentPlayer() == 2);
}

void testNoLimitMinimumRaiseAndArbitraryAmount() {
    GuiGame game;
    game.configure(2, 1000, std::vector<bool>{true, true});
    game.startNewHand();

    // 盲注5/10：首次最低加注到20，但23也是合法的任意整数加注。
    assert(game.currentBet() == 10);
    assert(game.minimumRaiseTo() == 20);
    assert(game.act(GuiActionType::RaiseTo, 23));

    // 上一笔完整加注幅度为13（23-10），所以下次最低到36，而不是23的两倍46。
    assert(game.currentBet() == 23);
    assert(game.minimumRaiseTo() == 36);
    assert(!game.act(GuiActionType::RaiseTo, 35));
    assert(game.act(GuiActionType::RaiseTo, 36));
}

void testShortAllInAndRaiseReopening() {
    GuiGame game;
    game.configure(3, 1000, 3);

    std::vector<GuiPlayer> players(3);
    for (int i = 0; i < 3; ++i) {
        players[i].name = L"P" + std::to_wstring(i);
        players[i].isAI = false;
        players[i].chips = 900;
        players[i].holeCards = {c(Suit::Spades, 2 + i), c(Suit::Hearts, 5 + i)};
    }
    // P0 已对100完整下注行动；短全下只把总注推到150，未达到一次100完整加注。
    players[0].currentRoundBet = 100;
    players[0].totalBetThisHand = 100;
    players[0].hasActed = true;
    players[0].canRaise = false;
    players[0].lastBetFaced = 100;
    GuiGameTestAccess::setBettingState(game, 0, 150, 100, players);
    assert(!game.canHumanRaise());
    assert(!game.act(GuiActionType::RaiseTo, 250));

    // 多个短全下累计使其面对的增量达到100后，加注权重新开放；最低仍加100至300。
    GuiGameTestAccess::setBettingState(game, 0, 200, 100, players);
    assert(game.canHumanRaise());
    assert(game.minimumRaiseTo() == 300);
    assert(!game.act(GuiActionType::RaiseTo, 299));
    assert(game.act(GuiActionType::RaiseTo, 300));
}

void testShortBigBlindKeepsFullBringIn() {
    GuiGame game;
    game.configure(3, 1000, 3);
    GuiGameTestAccess::setRotationState(game, -1, -1, 0, 0, {1000, 1000, 3});
    game.startNewHand();
    assert(game.bigBlindIndex() == 2);
    assert(game.players()[2].currentRoundBet == 3);
    assert(game.currentBet() == 10);
    assert(game.callAmount() == 10);
    assert(game.minimumRaiseTo() == 20);
}

void testPostFlopMinimumOpeningBet() {
    GuiGame game;
    game.configure(2, 1000, 2);
    std::vector<GuiPlayer> players(2);
    for (int i = 0; i < 2; ++i) {
        players[i].name = L"P" + std::to_wstring(i);
        players[i].chips = 100;
        players[i].holeCards = {c(Suit::Clubs, 2 + i), c(Suit::Diamonds, 4 + i)};
    }
    GuiGameTestAccess::setBettingState(game, 0, 0, 10, players);
    assert(game.minimumRaiseTo() == 10);
    assert(!game.act(GuiActionType::RaiseTo, 9));
    assert(game.act(GuiActionType::RaiseTo, 10));

    players[0].chips = 7;
    GuiGameTestAccess::setBettingState(game, 0, 0, 10, players);
    assert(game.act(GuiActionType::AllIn));
    assert(game.currentBet() == 7);
}

void simulateTable(int playerCount, int humanCount, int maxHands) {
    GuiGame game;
    game.setMonteCarloIterations(40);
    const int startingChips = 1000;
    const int expectedTotal = playerCount * startingChips;
    game.configure(playerCount, startingChips, humanCount);
    int actualHumans = 0;
    for (const auto& player : game.players()) if (!player.isAI) ++actualHumans;
    assert(actualHumans == humanCount);

    for (int hand = 0; hand < maxHands && game.street() != GuiStreet::GameOver; ++hand) {
        game.startNewHand();
        int actions = 0;
        while (game.street() != GuiStreet::HandOver && game.street() != GuiStreet::GameOver) {
            bool advanced = false;
            if (game.waitingForHuman()) {
                advanced = game.act(GuiActionType::CheckCall);
            } else {
                advanced = game.runOneAIAction();
            }
            assert(advanced);
            assert(++actions < 1000);
        }

        int total = 0;
        for (const auto& player : game.players()) {
            assert(player.chips >= 0);
            total += player.chips;
        }
        assert(total == expectedTotal);
    }
}

} // namespace

int main() {
    testFullDeck();
    testInvalidEvaluatorInputIsRejected();
    testAllFiveCardHandCategoryFrequencies();
    testExactHumanSeats();
    testHandEvaluator();
    testMainAndSidePotsWithDeadMoney();
    testUncalledBetIsRefunded();
    testSplitPotOddChipOrder();
    testEveryoneFoldsAward();
    testFoldWinReturnsUncalledExcess();
    testTournamentDeadButtonAndHeadsUpTransition();
    testNoLimitMinimumRaiseAndArbitraryAmount();
    testShortAllInAndRaiseReopening();
    testShortBigBlindKeepsFullBringIn();
    testPostFlopMinimumOpeningBet();
    simulateTable(2, 1, 250);
    simulateTable(6, 3, 250);
    simulateTable(9, 9, 250);
    std::cout << "GuiGame tests passed\n";
    return 0;
}
