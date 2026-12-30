#include "src/card/AbstractCard.h"
#include "src/action/LambdaAction.h"
#include "src/engine/GameEngine.h"
#include <random>
#include <vector>

class MadnessCard final : public CloneableCard<MadnessCard> {
public:
    MadnessCard() : CloneableCard(CardId::MADNESS) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        // 对齐原版 MadnessAction：优先选本回合有效费用 > 0 的手牌，其次选基础费用 > 0 的手牌；排除 0/X/不可打出牌
        engine.actionManager.addAction(LambdaAction::make(
            combat.player, [](GameEngine& eng, Character*) {
                auto& c = *eng.combatState;
                std::vector<std::shared_ptr<AbstractCard>> turnCandidates;
                std::vector<std::shared_ptr<AbstractCard>> baseCandidates;
                for (const auto& card : c.hand) {
                    if (!card) continue;
                    if (card->getEffectiveCost() > 0) {
                        turnCandidates.push_back(card);
                    } else if (card->cost > 0) {
                        baseCandidates.push_back(card);
                    }
                }
                const auto& pool = !turnCandidates.empty() ? turnCandidates : baseCandidates;
                if (pool.empty()) return;
                size_t pick = std::uniform_int_distribution<size_t>(
                    0, pool.size() - 1)(c.combatRng.cardRandomRng);
                pool[pick]->cost = 0;
                pool[pick]->setCostForTurn(0);
            }));
    }
};

std::shared_ptr<AbstractCard> makeCard_MADNESS() {
    return std::make_shared<MadnessCard>();
}
