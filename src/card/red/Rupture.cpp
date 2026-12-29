#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class RuptureCard final : public CloneableCard<RuptureCard> {
public:
    RuptureCard() : CloneableCard(CardId::RUPTURE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::RUPTURE, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_RUPTURE() {
    return std::make_shared<RuptureCard>();
}
