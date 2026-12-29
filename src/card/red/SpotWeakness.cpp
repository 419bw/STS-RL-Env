#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"
#include "src/intent/Intent.h"
#include "src/power/Powers.h"

class SpotWeaknessCard final : public CloneableCard<SpotWeaknessCard> {
public:
    SpotWeaknessCard() : CloneableCard(CardId::SPOT_WEAKNESS) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto* monster = static_cast<Monster*>(target.get());
        if (hasAttack(monster->getRealIntent().type)) {
            auto player = engine.combatState->player;
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                player, player, createPower(PowerId::STRENGTH, stats().magic)));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_SPOT_WEAKNESS() {
    return std::make_shared<SpotWeaknessCard>();
}
