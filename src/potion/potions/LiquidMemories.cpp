#include "src/potion/AbstractPotion.h"
#include "src/action/CardPlayActions.h"
#include "src/engine/GameEngine.h"

class LiquidMemoriesPotion final : public AbstractPotion {
public:
    LiquidMemoriesPotion() : AbstractPotion(PotionId::LIQUID_MEMORIES) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        if (engine.combatState->discardPile.empty()) return;
        engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::DISCARD_PILE, SelectionPurpose::MOVE_TO_HAND_FREE,
            kLiquidMemoriesParams.cards, kLiquidMemoriesParams.cards));
    }
};

std::shared_ptr<AbstractPotion> makePotion_LIQUID_MEMORIES() {
    return std::make_shared<LiquidMemoriesPotion>();
}
