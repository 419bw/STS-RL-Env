#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/power/Powers.h"
#include "src/utils/Logger.h"

class BashCard final : public CloneableCard<BashCard> {
public:
    BashCard() : CloneableCard(CardId::BASH) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        STS_LOG(combat, "打出了 痛击!\n");
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, stats().damage, DamageType::ATTACK));
        engine.actionManager.addAction(std::make_unique<ApplyPowerAction>(
            combat.player, target, std::make_shared<VulnerablePower>(stats().magic)));
    }
};

std::shared_ptr<AbstractCard> makeCard_BASH() {
    return std::make_shared<BashCard>();
}
