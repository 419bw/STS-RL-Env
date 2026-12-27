#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/utils/Logger.h"

class DeadlyPoisonCard final : public CloneableCard<DeadlyPoisonCard> {
public:
    DeadlyPoisonCard() : CloneableCard(CardId::DEADLY_POISON) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        STS_LOG(combat, "打出了 致命毒药!\n");
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            combat.player, target, std::make_shared<PoisonPower>(stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_DEADLY_POISON() {
    return std::make_shared<DeadlyPoisonCard>();
}
