#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class RageCard final : public CloneableCard<RageCard> {
public:
    RageCard() : CloneableCard(CardId::RAGE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::RAGE, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_RAGE() {
    return std::make_shared<RageCard>();
}
