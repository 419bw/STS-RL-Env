#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class PummelCard final : public CloneableCard<PummelCard> {
public:
    PummelCard() : CloneableCard(CardId::PUMMEL) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto player = engine.combatState->player;
        for (int i = 0; i < stats().magic; ++i) {
            engine.actionManager.addAction(std::make_unique<DamageAction>(
                player, target, stats().damage, DamageType::ATTACK));
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_PUMMEL() {
    return std::make_shared<PummelCard>();
}
