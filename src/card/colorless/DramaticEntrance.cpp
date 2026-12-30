#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class DramaticEntranceCard final : public CloneableCard<DramaticEntranceCard> {
public:
    DramaticEntranceCard() : CloneableCard(CardId::DRAMATIC_ENTRANCE) {}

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

std::shared_ptr<AbstractCard> makeCard_DRAMATIC_ENTRANCE() {
    return std::make_shared<DramaticEntranceCard>();
}
