#include "src/potion/AbstractPotion.h"
#include "src/action/CombatActions.h"
#include "src/engine/GameEngine.h"

class BlockPotion final : public AbstractPotion {
public:
    BlockPotion() : AbstractPotion(PotionId::BLOCK_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        engine.actionManager.addAction(std::make_unique<GainBlockAction>(
            engine.combatState->player, kBlockPotionParams.block));
    }
};

std::shared_ptr<AbstractPotion> makePotion_BLOCK_POTION() {
    return std::make_shared<BlockPotion>();
}
