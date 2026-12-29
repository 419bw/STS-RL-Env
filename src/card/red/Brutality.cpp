#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class BrutalityCard final : public CloneableCard<BrutalityCard> {
public:
    BrutalityCard() : CloneableCard(CardId::BRUTALITY) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::BRUTALITY, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_BRUTALITY() {
    return std::make_shared<BrutalityCard>();
}
