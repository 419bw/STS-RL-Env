#include "src/potion/AbstractPotion.h"
#include "src/action/LambdaAction.h"
#include "src/engine/GameEngine.h"

class SmokeBombPotion final : public AbstractPotion {
public:
    SmokeBombPotion() : AbstractPotion(PotionId::SMOKE_BOMB) {}

    bool canUse(const GameEngine& engine) const override {
        return engine.combatState
            && (!engine.runState || engine.runState->currentNodeType != NodeType::BOSS);
    }

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(LambdaAction::make(
            engine.combatState->player, [](GameEngine& eng, Character*) {
                if (eng.combatState) {
                    eng.combatState->isPlayerEscaped = true;
                }
            }));
    }
};

std::shared_ptr<AbstractPotion> makePotion_SMOKE_BOMB() {
    return std::make_shared<SmokeBombPotion>();
}
