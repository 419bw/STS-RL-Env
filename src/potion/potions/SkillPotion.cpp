#include "src/potion/AbstractPotion.h"
#include "src/generated/CharacterData.gen.h"
#include "src/potion/potions/DiscoveryHelper.h"

class SkillPotion final : public AbstractPotion {
public:
    SkillPotion() : AbstractPotion(PotionId::SKILL_POTION) {}

    void use(GameEngine& engine, std::shared_ptr<Character>) override {
        CardColor color = getCharacterDef(engine.runState->characterId).color;
        queueDiscoveryPotionSelection(engine, color, CardType::SKILL);
    }
};

std::shared_ptr<AbstractPotion> makePotion_SKILL_POTION() {
    return std::make_shared<SkillPotion>();
}
