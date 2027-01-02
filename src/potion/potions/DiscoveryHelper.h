#pragma once

#include <algorithm>
#include <optional>
#include <vector>
#include "src/action/LambdaAction.h"
#include "src/card/Cards.h"
#include "src/engine/GameEngine.h"
#include "src/system/RewardSystem.h"

inline void queueDiscoveryPotionSelection(GameEngine& engine,
                                          CardColor color,
                                          std::optional<CardType> type) {
    auto& combat = *engine.combatState;
    engine.actionManager.addAction(LambdaAction::make(
        combat.player, [color, type](GameEngine& eng, Character*) {
            auto& c = *eng.combatState;
            std::vector<CardId> ids;
            std::vector<std::shared_ptr<AbstractCard>> choices;
            for (int attempt = 0; attempt < 64 && choices.size() < 3; ++attempt) {
                CardId cid = RewardSystem::rollRandomCombatCard(
                    c.combatRng.cardRandomRng, color, type);
                if (cid == CardId::UNKNOWN) break;
                if (std::find(ids.begin(), ids.end(), cid) == ids.end()) {
                    ids.push_back(cid);
                    choices.push_back(createCard(cid));
                }
            }
            if (choices.empty()) return;

            c.currentPhase = StatePhase::WAITING_FOR_CARD_SELECTION;
            CardSelectionContext ctx;
            ctx.choices = std::move(choices);
            ctx.purpose = SelectionPurpose::ADD_DISCOVERY_TO_HAND;
            ctx.minSelection = 1;
            ctx.maxSelection = 1;
            c.selectionCtx = std::move(ctx);
        }));
}
