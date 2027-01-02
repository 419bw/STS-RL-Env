#include "src/potion/AbstractPotion.h"
#include "src/action/CardPlayActions.h"
#include "src/engine/GameEngine.h"

class ElixirPotion final : public AbstractPotion {
public:
    ElixirPotion() : AbstractPotion(PotionId::ELIXIR) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& hand = engine.combatState->hand;
        if (hand.empty()) return;
        engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::HAND, SelectionPurpose::EXHAUST_FROM_HAND,
            0, static_cast<int>(hand.size())));
    }
};

std::shared_ptr<AbstractPotion> makePotion_ELIXIR() {
    return std::make_shared<ElixirPotion>();
}
