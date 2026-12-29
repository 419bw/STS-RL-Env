#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class DoubleTapCard final : public CloneableCard<DoubleTapCard> {
public:
    DoubleTapCard() : CloneableCard(CardId::DOUBLE_TAP) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::DOUBLE_TAP, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_DOUBLE_TAP() {
    return std::make_shared<DoubleTapCard>();
}
