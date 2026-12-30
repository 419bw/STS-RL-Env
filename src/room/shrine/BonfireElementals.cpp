#include "src/room/AbstractEvent.h"
#include "src/action/RunActions.h"
#include "src/engine/GameEngine.h"
#include "src/relic/Relics.h"
#include "src/room/EventSystem.h"

class BonfireElementalsEvent final : public AbstractEvent {
public:
    BonfireElementalsEvent() : AbstractEvent(EventId::BONFIRE_ELEMENTALS) {}

    void onEnter(RunState& run, EventContext& ctx) override {
        bool hasRemovable = false;
        for (const auto& c : run.masterDeck) {
            if (c && (c->def().base.flags & CARD_FLAG_SOULBOUND) == 0) {
                hasRemovable = true;
                break;
            }
        }
        ctx.options = {
            {0, hasRemovable ? "Offer (Remove a card)" : "Leave", true},
        };
    }

    EventOutcome chooseOption(GameEngine& engine, int optionIndex) override {
        if (optionIndex == 0) {
            return EventSystem::startDeckSelect(engine, DeckSelectPurpose::REMOVE);
        }
        return EventSystem::finishEvent(*engine.runState);
    }

    EventOutcome onDeckSelectReturned(GameEngine& engine, const AbstractCard* selectedCard) override {
        auto& run = *engine.runState;
        if (!selectedCard) {
            return EventSystem::finishEvent(run);
        }
        const auto& p = kBonfireElementalsParams;
        switch (selectedCard->rarity) {
            case CardRarity::CURSE:
                if (!run.player->hasRelic(getRelicDef(RelicId::SPIRIT_POOP).name)) {
                    RunActions::grantRelic(engine, createRelic(RelicId::SPIRIT_POOP));
                }
                break;
            case CardRarity::BASIC:
                break;
            case CardRarity::COMMON:
            case CardRarity::SPECIAL:
                RunActions::healOutOfCombat(engine, p.commonHeal);
                break;
            case CardRarity::UNCOMMON:
                RunActions::healOutOfCombat(engine, run.player->max_hp);
                break;
            case CardRarity::RARE:
                RunActions::increaseMaxHp(engine, p.rareMaxHp);
                RunActions::healOutOfCombat(engine, run.player->max_hp);
                break;
        }
        return EventSystem::finishEvent(run);
    }
};

std::shared_ptr<AbstractEvent> makeEvent_BONFIRE_ELEMENTALS() {
    return std::make_shared<BonfireElementalsEvent>();
}
