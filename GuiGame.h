#ifndef GUI_GAME_H
#define GUI_GAME_H

#include "Card.h"
#include "HandEvaluator.h"

#include <array>
#include <random>
#include <string>
#include <vector>

enum class GuiStreet {
    Setup,
    PreFlop,
    Flop,
    Turn,
    River,
    Showdown,
    HandOver,
    GameOver
};

enum class GuiActionType {
    Fold,
    CheckCall,
    RaiseTo,
    AllIn
};

struct GuiPlayer {
    std::wstring name;
    int chips = 0;
    bool isAI = true;
    bool folded = false;
    bool allIn = false;
    bool hasActed = false;
    bool canRaise = true;
    int currentRoundBet = 0;
    int totalBetThisHand = 0;
    int chipsAtHandStart = 0;
    int payoutThisHand = 0;
    int lastBetFaced = 0;
    std::vector<Card> holeCards;
};

struct GuiPot {
    int amount = 0;
    std::vector<int> eligible;
    std::vector<int> contributors;
};

class GuiGame {
public:
    GuiGame();

    void configure(int playerCount, int startingChips, int humanCount = 1);
    void configure(int playerCount, int startingChips, const std::vector<bool>& humanSeats);
    void startNewHand();
    bool act(GuiActionType action, int raiseTo = 0);
    bool runOneAIAction();
    void setMonteCarloIterations(int iterations);

    bool waitingForHuman() const;
    bool canHumanRaise() const;
    int minimumRaiseTo() const;
    int maximumRaiseTo() const;
    int callAmount() const;

    const std::vector<GuiPlayer>& players() const { return players_; }
    const std::vector<Card>& communityCards() const { return communityCards_; }
    GuiStreet street() const { return street_; }
    int currentPlayer() const { return currentPlayer_; }
    int dealerIndex() const { return dealerIndex_; }
    int smallBlindIndex() const { return smallBlindIndex_; }
    int bigBlindIndex() const { return bigBlindIndex_; }
    int pot() const { return pot_; }
    int currentBet() const { return currentBet_; }
    int bigBlind() const { return bigBlind_; }
    int smallBlind() const { return smallBlind_; }
    int handNumber() const { return handNumber_; }
    int playerCount() const { return static_cast<int>(players_.size()); }
    const std::wstring& message() const { return message_; }
    const std::wstring& lastAction() const { return lastAction_; }
    const std::vector<std::wstring>& showdownLines() const { return showdownLines_; }

private:
    friend struct GuiGameTestAccess;
    void postBlinds();
    void dealHoleCards();
    void dealCommunity(int count);
    void beginBettingRound();
    void advanceAfterAction();
    void advanceStreetOrShowdown();
    void showdown();
    void awardLastPlayer();

    int nextAlive(int from) const;
    int nextCanAct(int from) const;
    int countAlive() const;
    int countUnfolded() const;
    int countCanAct() const;
    bool roundComplete() const;
    bool validActor(int idx) const;
    bool raiseRightsOpen(int idx) const;
    int callAmountFor(int idx) const;

    int classifyPreflop(const GuiPlayer& player) const;
    double estimateEquityMonteCarlo(int idx, int iterations);
    GuiActionType chooseAIAction(int idx, int& raiseTo);
    HandValue evaluatePlayer(int idx) const;
    std::vector<GuiPot> calculatePots() const;
    std::vector<int> clockwiseWinnerOrder(const std::vector<int>& winners) const;

    std::vector<GuiPlayer> players_;
    Deck deck_;
    std::vector<Card> communityCards_;
    GuiStreet street_ = GuiStreet::Setup;
    int dealerIndex_ = -1;
    int smallBlindIndex_ = -1;
    int bigBlindIndex_ = -1;
    int currentPlayer_ = -1;
    int bigBlind_ = 10;
    int smallBlind_ = 5;
    int currentBet_ = 0;
    int lastFullRaise_ = 10;
    int pot_ = 0;
    int handNumber_ = 0;
    int activePlayersLastHand_ = 0;
    int startingChips_ = 1000;
    std::wstring message_;
    std::wstring lastAction_;
    std::vector<std::wstring> showdownLines_;
    std::mt19937 rng_;
    int monteCarloIterations_ = 600;
    double lastAiEquityEstimate_ = 0.0;
};

#endif
