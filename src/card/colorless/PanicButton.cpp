#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class PanicButtonCard final : public CloneableCard<PanicButtonCard> {
public:
    PanicButtonCard() : CloneableCard(CardId::PANIC_BUTTON) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(GainBlockAction::fromCard(combat.player, stats().block));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            combat.player, combat.player, createPower(PowerId::NO_BLOCK, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_PANIC_BUTTON() {
    return std::make_shared<PanicButtonCard>();
}
