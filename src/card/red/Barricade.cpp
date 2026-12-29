#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class BarricadeCard final : public CloneableCard<BarricadeCard> {
public:
    BarricadeCard() : CloneableCard(CardId::BARRICADE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::BARRICADE, -1)));
    }
};

std::shared_ptr<AbstractCard> makeCard_BARRICADE() {
    return std::make_shared<BarricadeCard>();
}
