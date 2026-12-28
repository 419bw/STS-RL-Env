#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class DemonFormCard final : public CloneableCard<DemonFormCard> {
public:
    DemonFormCard() : CloneableCard(CardId::DEMON_FORM) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::DEMON_FORM, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_DEMON_FORM() {
    return std::make_shared<DemonFormCard>();
}
