#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/LambdaAction.h"
#include "src/engine/GameEngine.h"

class ReaperCard final : public CloneableCard<ReaperCard> {
public:
    ReaperCard() : CloneableCard(CardId::REAPER) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        auto player = combat.player;
        auto totalHpLost = std::make_shared<int>(0);

        for (auto& monster : combat.monsters) {
            if (!monster->isDead()) {
                engine.actionManager.addAction(std::make_unique<DamageAction>(
                    player, monster, stats().damage, DamageType::ATTACK, totalHpLost));
            }
        }

        engine.actionManager.addAction(LambdaAction::make(player,
            [totalHpLost](GameEngine& eng, Character* src) {
                if (*totalHpLost > 0) {
                    eng.actionManager.addActionToFront(std::make_unique<HealAction>(
                        src->shared_from_this(), *totalHpLost));
                }
            }));
    }
};

std::shared_ptr<AbstractCard> makeCard_REAPER() {
    return std::make_shared<ReaperCard>();
}
