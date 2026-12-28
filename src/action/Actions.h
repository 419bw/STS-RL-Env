#pragma once

// 聚合头文件：新代码优先按需只引入下方对应小头（避免联动重编）
// - CardPlayActions.h : CardPlayOptions / PlayCard / PlayTopCard / UseCard / RequestCardSelection
// - CombatActions.h   : Damage / RandomDamage / LoseHp / GainBlock / GainBlockRandomMonster / Heal / ClearBlock / RechargeEnergy / GainEnergy
// - DeckActions.h     : DrawCards / ShuffleDiscardIntoDraw / EndOfTurnHand / DiscardHand / MoveCardToHand / MoveCardToTopOfDraw / SpecificCardDiscard / SpecificCardExhaust / MakeTempCard / UpgradeCard
// - PowerActions.h    : ApplyPower / ReducePower / RemoveSpecificPower
// - TurnActions.h     : Dummy / ResetAllBrains / RollAllMonsterIntents / MonsterTakeTurn / SplitMonster / Escape

#include "CardPlayActions.h"
#include "CombatActions.h"
#include "DeckActions.h"
#include "PowerActions.h"
#include "TurnActions.h"
