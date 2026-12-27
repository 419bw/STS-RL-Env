#include "src/card/AbstractCard.h"
#include "src/engine/GameEngine.h"
#include "src/action/Actions.h"
#include "src/utils/Logger.h"

class WhirlwindCard final : public CloneableCard<WhirlwindCard> {
public:
    WhirlwindCard() : CloneableCard(CardId::WHIRLWIND) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        auto& combat = *engine.combatState;
        int dmg = stats().damage;
        STS_LOG(combat, "打出了 旋风斩! 消耗了 " << energyOnUse << " 点 X 费用。\n");

        for (int i = 0; i < energyOnUse; ++i) {
            for (auto& monster : combat.monsters) {
                if (!monster->isDead()) {
                    engine.actionManager.addAction(std::make_unique<DamageAction>(
                        combat.player, monster, dmg, DamageType::ATTACK));
                }
            }
        }
    }
};

std::shared_ptr<AbstractCard> makeCard_WHIRLWIND() {
    return std::make_shared<WhirlwindCard>();
}
