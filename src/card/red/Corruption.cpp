#include "src/card/AbstractCard.h"
#include "src/action/PowerActions.h"
#include "src/engine/GameEngine.h"
#include "src/power/Powers.h"

class CorruptionCard final : public CloneableCard<CorruptionCard> {
public:
    CorruptionCard() : CloneableCard(CardId::CORRUPTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto player = engine.combatState->player;
        if (!player->hasPower(PowerId::CORRUPTION)) {
            engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
                player, player, createPower(PowerId::CORRUPTION, 1)));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_CORRUPTION() {
    return std::make_shared<CorruptionCard>();
}
