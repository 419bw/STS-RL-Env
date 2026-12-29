#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class EvolveCard final : public CloneableCard<EvolveCard> {
public:
    EvolveCard() : CloneableCard(CardId::EVOLVE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::EVOLVE, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_EVOLVE() {
    return std::make_shared<EvolveCard>();
}
