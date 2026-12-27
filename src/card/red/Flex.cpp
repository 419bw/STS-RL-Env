#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"

class FlexCard final : public CloneableCard<FlexCard> {
public:
    FlexCard() : CloneableCard(CardId::FLEX) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            combat.player, combat.player, createPower(PowerId::STRENGTH, stats().magic)));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            combat.player, combat.player, createPower(PowerId::LOSE_STRENGTH, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_FLEX() {
    return std::make_shared<FlexCard>();
}
