#include "src/card/AbstractCard.h"
#include "src/action/CombatActions.h"
#include "src/action/LambdaAction.h"
#include "src/character/Character.h"
#include "src/engine/GameEngine.h"

class FeedCard final : public CloneableCard<FeedCard> {
public:
    FeedCard() : CloneableCard(CardId::FEED) {}

    void use(GameEngine& engine, std::shared_ptr<Character> target) override {
        auto player = engine.combatState->player;
        bool wasAlive = !target->isDead();
        engine.actionManager.addAction(std::make_unique<DamageAction>(
            player, target, stats().damage, DamageType::ATTACK));

        int maxHpGain = stats().magic;
        std::weak_ptr<Character> weakTarget = target;
        engine.actionManager.addAction(LambdaAction::make(player,
            [weakTarget, wasAlive, maxHpGain](GameEngine&, Character* src) {
                auto tgt = weakTarget.lock();
                // 未来接入 Minion Power 后需排除随从（!tgt->hasPower(PowerId::MINION)）
                if (wasAlive && tgt && tgt->current_hp <= 0) {
                    src->increaseMaxHp(maxHpGain);
                }
            }));
    }
};

std::shared_ptr<AbstractCard> makeCard_FEED() {
    return std::make_shared<FeedCard>();
}
