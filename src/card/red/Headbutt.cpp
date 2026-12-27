#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class HeadbuttCard final : public CloneableCard<HeadbuttCard> {
public:
    HeadbuttCard() : CloneableCard(CardId::HEADBUTT) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, stats().damage, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<RequestCardSelectionAction>(
            PileType::DISCARD_PILE, SelectionPurpose::PUT_ON_TOP_OF_DRAW, 1, 1));
    }
};

std::shared_ptr<AbstractCard> makeCard_HEADBUTT() {
    return std::make_shared<HeadbuttCard>();
}
