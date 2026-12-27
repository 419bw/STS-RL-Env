#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/action/LambdaAction.h"
#include <random>

class TrueGritCard final : public CloneableCard<TrueGritCard> {
public:
    TrueGritCard() : CloneableCard(CardId::TRUE_GRIT) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(
            combat.player, stats().block));
        if (upgraded) {
            engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
                PileType::HAND, SelectionPurpose::EXHAUST_FROM_HAND, 1, 1));
        } else {
            engine.actionManager.addAction(LambdaAction::make(
                combat.player, [](GameEngine& eng, Character*) {
                auto& hand = eng.combatState->hand;
                if (hand.empty()) return;
                std::uniform_int_distribution<size_t> dist(0, hand.size() - 1);
                auto card = hand[dist(eng.combatState->combatRng.cardRandomRng)];
                eng.actionManager.addActionToFront(std::make_unique<SpecificCardExhaustAction>(card));
            }));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_TRUE_GRIT() {
    return std::make_shared<TrueGritCard>();
}
