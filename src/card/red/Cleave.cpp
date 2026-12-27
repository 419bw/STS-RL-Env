#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class CleaveCard final : public CloneableCard<CleaveCard> {
public:
    CleaveCard() : CloneableCard(CardId::CLEAVE) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        for (auto& monster : combat.monsters) {
            if (!monster->isDead()) {
                engine.actionManager.addAction(std::make_unique<DamageAction>(
                    combat.player, monster, stats().damage, DamageType::ATTACK));
            }
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_CLEAVE() {
    return std::make_shared<CleaveCard>();
}
