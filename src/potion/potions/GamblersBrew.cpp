#include "src/potion/AbstractPotion.h"
#include "src/action/CardPlayActions.h"
#include "src/engine/GameEngine.h"

class GamblersBrewPotion final : public AbstractPotion {
public:
    GamblersBrewPotion() : AbstractPotion(PotionId::GAMBLERS_BREW) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& hand = engine.combatState->hand;
        if (hand.empty()) return;
        engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::DISCARD_AND_DRAW,
            0, static_cast<int>(hand.size())));
    }
};

std::shared_ptr<AbstractPotion> makePotion_GAMBLERS_BREW() {
    return std::make_shared<GamblersBrewPotion>();
}
