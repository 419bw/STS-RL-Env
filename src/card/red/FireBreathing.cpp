#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class FireBreathingCard final : public CloneableCard<FireBreathingCard> {
public:
    FireBreathingCard() : CloneableCard(CardId::FIRE_BREATHING) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::FIRE_BREATHING, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_FIRE_BREATHING() {
    return std::make_shared<FireBreathingCard>();
}
