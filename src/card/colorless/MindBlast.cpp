#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class MindBlastCard final : public CloneableCard<MindBlastCard> {
public:
    MindBlastCard() : CloneableCard(CardId::MIND_BLAST) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        int dmg = static_cast<int>(combat.drawPile.size());
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, dmg, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_MIND_BLAST() {
    return std::make_shared<MindBlastCard>();
}
