#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/utils/Logger.h"

class StrikeCard final : public CloneableCard<StrikeCard> {
public:
    StrikeCard() : CloneableCard(CardId::STRIKE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        STS_LOG(combat, "打出了 打击!\n");
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, stats().damage, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_STRIKE() {
    return std::make_shared<StrikeCard>();
}
