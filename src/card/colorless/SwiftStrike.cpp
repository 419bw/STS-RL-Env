#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class SwiftStrikeCard final : public CloneableCard<SwiftStrikeCard> {
public:
    SwiftStrikeCard() : CloneableCard(CardId::SWIFT_STRIKE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, stats().damage, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_SWIFT_STRIKE() {
    return std::make_shared<SwiftStrikeCard>();
}
