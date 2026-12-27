#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"

class PerfectedStrikeCard final : public CloneableCard<PerfectedStrikeCard> {
public:
    PerfectedStrikeCard() : CloneableCard(CardId::PERFECTED_STRIKE) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto& combat = *engine.combatState;
        int strikeCount = 0;
        auto countPile = [&](const std::vector<std::shared_ptr<AbstractCard>>& pile) {
            for (const auto& c : pile) {
                if (c->isStrike) strikeCount++;
            }
        };
        countPile(combat.hand);
        countPile(combat.drawPile);
        countPile(combat.discardPile);
        // 出牌期间卡牌本身位于 limbo，原版会计入自身
        countPile(combat.limbo);

        int dmg = stats().damage + stats().magic * strikeCount;
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            combat.player, target, dmg, DamageType::ATTACK));
    }
};

std::shared_ptr<AbstractCard> makeCard_PERFECTED_STRIKE() {
    return std::make_shared<PerfectedStrikeCard>();
}
