#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class DisarmCard final : public CloneableCard<DisarmCard> {
public:
    DisarmCard() : CloneableCard(CardId::DISARM) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            engine.combatState->player, target,
            createPower(PowerId::STRENGTH, -stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_DISARM() {
    return std::make_shared<DisarmCard>();
}
