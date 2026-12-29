#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class GhostlyArmorCard final : public CloneableCard<GhostlyArmorCard> {
public:
    GhostlyArmorCard() : CloneableCard(CardId::GHOSTLY_ARMOR) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(GainBlockAction::fromCard(
            engine.combatState->player, stats().block));
    }
};

std::shared_ptr<AbstractCard> makeCard_GHOSTLY_ARMOR() {
    return std::make_shared<GhostlyArmorCard>();
}
