#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class MetallicizeCard final : public CloneableCard<MetallicizeCard> {
public:
    MetallicizeCard() : CloneableCard(CardId::METALLICIZE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::METALLICIZE, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_METALLICIZE() {
    return std::make_shared<MetallicizeCard>();
}
