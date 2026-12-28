#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class InflameCard final : public CloneableCard<InflameCard> {
public:
    InflameCard() : CloneableCard(CardId::INFLAME) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            player, player, createPower(PowerId::STRENGTH, stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_INFLAME() {
    return std::make_shared<InflameCard>();
}
