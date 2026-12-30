"""Loaders and C++ emitters for powers, relics, potions, cards, and characters."""

from pathlib import Path

from .common import (
    CARD_COLORS,
    CARD_RARITIES,
    CARD_TARGETS,
    CARD_TYPES,
    CONTENT_POOLS,
    POTION_RARITIES,
    POTION_TARGETS,
    POWER_TYPES,
    RELIC_RARITIES,
    ROOT,
    c_str,
    camel_from_snake,
    check_unique_num_ids,
    emit_simple_factory,
    fail,
    flags_expr,
    fmt_float,
    load_json,
    parse_flags,
    pascal_from_upper,
    require_fields,
)


def load_powers(data_dir: Path) -> list[dict]:
    powers = []
    for p in sorted((data_dir / "powers").glob("*.json")):
        d = load_json(p)
        require_fields(d, ["num_id", "id", "name", "type"], p)
        if d["type"] not in POWER_TYPES:
            fail(f"{p}: invalid power type '{d['type']}'")
        powers.append(d)
    check_unique_num_ids(powers, "powers")
    return powers


def load_relics(data_dir: Path) -> list[dict]:
    relics = []
    for p in sorted((data_dir / "relics").glob("*.json")):
        d = load_json(p)
        require_fields(d, ["num_id", "id", "name", "rarity", "pool"], p)
        if d["rarity"] not in RELIC_RARITIES:
            fail(f"{p}: invalid relic rarity '{d['rarity']}'")
        if d["pool"] not in CONTENT_POOLS:
            fail(f"{p}: invalid relic pool '{d['pool']}'")
        relics.append(d)
    check_unique_num_ids(relics, "relics")
    return relics


def load_potions(data_dir: Path) -> list[dict]:
    potions = []
    for p in sorted((data_dir / "potions").glob("*.json")):
        d = load_json(p)
        require_fields(d, ["num_id", "id", "name", "rarity", "pool", "target"], p)
        if d["rarity"] not in POTION_RARITIES:
            fail(f"{p}: invalid potion rarity '{d['rarity']}'")
        if d["pool"] not in CONTENT_POOLS:
            fail(f"{p}: invalid potion pool '{d['pool']}'")
        if d["target"] not in POTION_TARGETS:
            fail(f"{p}: invalid potion target '{d['target']}'")
        potions.append(d)
    check_unique_num_ids(potions, "potions")
    return potions


def load_cards(data_dir: Path) -> list[dict]:
    cards = []
    for p in sorted((data_dir / "cards").rglob("*.json")):
        d = load_json(p)
        require_fields(d, ["num_id", "id", "name", "color", "rarity", "type", "target", "base"], p)
        folder_color = p.parent.name.upper()
        if d["color"] not in CARD_COLORS:
            fail(f"{p}: invalid card color '{d['color']}'")
        if folder_color != d["color"]:
            fail(f"{p}: card color '{d['color']}' does not match folder '{p.parent.name}/'")
        if d["rarity"] not in CARD_RARITIES:
            fail(f"{p}: invalid card rarity '{d['rarity']}'")
        if d["type"] not in CARD_TYPES:
            fail(f"{p}: invalid card type '{d['type']}'")
        if d["target"] not in CARD_TARGETS:
            fail(f"{p}: invalid card target '{d['target']}'")
        base = d["base"]
        if "cost" not in base:
            fail(f"{p}: base.cost is required")
        base_flags = parse_flags(base.get("flags", []), p, "base.flags")
        d["_base_stats"] = {
            "cost": int(base["cost"]),
            "damage": int(base.get("damage", 0)),
            "block": int(base.get("block", 0)),
            "magic": int(base.get("magic", 0)),
            "flags": base_flags,
        }
        upg = d.get("upgraded", {})
        if not isinstance(upg, dict):
            fail(f"{p}: 'upgraded' must be an object")
        upg_flags = set(base_flags)
        if "flags" in upg:
            upg_flags = parse_flags(upg["flags"], p, "upgraded.flags")
        upg_flags |= parse_flags(upg.get("flags_add", []), p, "upgraded.flags_add")
        upg_flags -= parse_flags(upg.get("flags_remove", []), p, "upgraded.flags_remove")
        d["_upg_stats"] = {
            "cost": int(upg.get("cost", d["_base_stats"]["cost"])),
            "damage": int(upg.get("damage", d["_base_stats"]["damage"])),
            "block": int(upg.get("block", d["_base_stats"]["block"])),
            "magic": int(upg.get("magic", d["_base_stats"]["magic"])),
            "flags": upg_flags,
        }
        d["_path"] = p
        cards.append(d)
    check_unique_num_ids(cards, "cards")
    return cards


def load_characters(data_dir: Path, card_ids: set[str], relic_ids: set[str]) -> list[dict]:
    characters = []
    for p in sorted((data_dir / "characters").glob("*.json")):
        d = load_json(p)
        require_fields(
            d,
            ["num_id", "id", "name", "color", "starting_hp", "starting_gold", "max_energy", "cards_per_turn", "starting_deck"],
            p,
        )
        if d["color"] not in CARD_COLORS:
            fail(f"{p}: invalid character color '{d['color']}'")
        for cid in d["starting_deck"]:
            if cid not in card_ids:
                fail(f"{p}: starting_deck references unknown card '{cid}'")
        starting_relic = d.get("starting_relic")
        if starting_relic is not None and starting_relic != "NONE" and starting_relic not in relic_ids:
            fail(f"{p}: starting_relic references unknown relic '{starting_relic}'")
        characters.append(d)
    check_unique_num_ids(characters, "characters")
    return characters


def emit_power_header(powers: list[dict]) -> str:
    powers = sorted(powers, key=lambda x: x["num_id"])
    max_id = max((p["num_id"] for p in powers), default=0)
    by_num = {p["num_id"]: p for p in powers}
    lines = [
        "// AUTO-GENERATED by tools/gen_data.py — DO NOT EDIT.",
        "#pragma once",
        "#include <array>",
        "#include <cassert>",
        "#include <cstddef>",
        "#include <cstdint>",
        '#include "src/core/Types.h"',
        "",
        "enum class PowerId : uint16_t {",
        "    NONE = 0,",
    ]
    for p in powers:
        lines.append(f"    {p['id']} = {p['num_id']},")
    lines += [
        f"    COUNT = {max_id + 1},",
        "};",
        "",
        "struct PowerDef {",
        "    bool valid = false;",
        "    PowerId id = PowerId::NONE;",
        '    const char* name = "";',
        "    PowerType type = PowerType::BUFF;",
        "};",
        "",
        f"inline constexpr size_t kMaxPowerNumId = {max_id};",
        "inline constexpr PowerDef kPowerDefs[kMaxPowerNumId + 1] = {",
    ]
    for i in range(max_id + 1):
        p = by_num.get(i)
        if not p:
            lines.append('    {false, PowerId::NONE, "", PowerType::BUFF},')
        else:
            lines.append(
                f"    {{true, PowerId::{p['id']}, {c_str(p['name'])}, PowerType::{p['type']}}},"
            )
    lines += [
        "};",
        "",
        "inline const PowerDef& getPowerDef(PowerId id) {",
        "    size_t idx = static_cast<size_t>(id);",
        "    assert(idx <= kMaxPowerNumId && kPowerDefs[idx].valid);",
        "    return kPowerDefs[idx];",
        "}",
        "",
    ]
    for p in powers:
        params = p.get("params", {})
        if params:
            sname = f"k{pascal_from_upper(p['id'])}Params"
            lines.append(f"struct {pascal_from_upper(p['id'])}Params {{")
            for k, v in params.items():
                ctype = "float" if isinstance(v, float) else "int"
                cval = fmt_float(v) if isinstance(v, float) else str(int(v))
                lines.append(f"    {ctype} {camel_from_snake(k)} = {cval};")
            lines.append("};")
            lines.append(f"inline constexpr {pascal_from_upper(p['id'])}Params {sname}{{}};")
            lines.append("")
    return "\n".join(lines)


def emit_relic_header(relics: list[dict]) -> str:
    relics = sorted(relics, key=lambda x: x["num_id"])
    max_id = max((r["num_id"] for r in relics), default=0)
    by_num = {r["num_id"]: r for r in relics}
    lines = [
        "// AUTO-GENERATED by tools/gen_data.py — DO NOT EDIT.",
        "#pragma once",
        "#include <array>",
        "#include <cassert>",
        "#include <cstddef>",
        "#include <cstdint>",
        '#include "src/core/Types.h"',
        "",
        "enum class RelicId : uint16_t {",
        "    NONE = 0,",
    ]
    for r in relics:
        lines.append(f"    {r['id']} = {r['num_id']},")
    lines += [
        f"    COUNT = {max_id + 1},",
        "};",
        "",
        "struct RelicDef {",
        "    bool valid = false;",
        "    RelicId id = RelicId::NONE;",
        '    const char* name = "";',
        "    RelicRarity rarity = RelicRarity::COMMON;",
        "    ContentPool pool = ContentPool::SHARED;",
        "};",
        "",
        f"inline constexpr size_t kMaxRelicNumId = {max_id};",
        "inline constexpr RelicDef kRelicDefs[kMaxRelicNumId + 1] = {",
    ]
    for i in range(max_id + 1):
        r = by_num.get(i)
        if not r:
            lines.append('    {false, RelicId::NONE, "", RelicRarity::COMMON, ContentPool::SHARED},')
        else:
            lines.append(
                f"    {{true, RelicId::{r['id']}, {c_str(r['name'])}, RelicRarity::{r['rarity']}, ContentPool::{r['pool']}}},"
            )
    lines += [
        "};",
        "",
        "inline const RelicDef& getRelicDef(RelicId id) {",
        "    size_t idx = static_cast<size_t>(id);",
        "    assert(idx <= kMaxRelicNumId && kRelicDefs[idx].valid);",
        "    return kRelicDefs[idx];",
        "}",
        "",
    ]
    for r in relics:
        params = r.get("params", {})
        if params:
            sname = pascal_from_upper(r["id"]) + "Params"
            lines.append(f"struct {sname} {{")
            for k, v in params.items():
                ctype = "float" if isinstance(v, float) else "int"
                cval = fmt_float(v) if isinstance(v, float) else str(int(v))
                lines.append(f"    {ctype} {camel_from_snake(k)} = {cval};")
            lines.append("};")
            lines.append(f"inline constexpr {sname} k{sname}{{}};")
            lines.append("")
    return "\n".join(lines)


def emit_potion_header(potions: list[dict]) -> str:
    potions = sorted(potions, key=lambda x: x["num_id"])
    max_id = max((p["num_id"] for p in potions), default=0)
    by_num = {p["num_id"]: p for p in potions}
    lines = [
        "// AUTO-GENERATED by tools/gen_data.py — DO NOT EDIT.",
        "#pragma once",
        "#include <array>",
        "#include <cassert>",
        "#include <cstddef>",
        "#include <cstdint>",
        '#include "src/core/Types.h"',
        "",
        "enum class PotionId : uint16_t {",
        "    NONE = 0,",
    ]
    for p in potions:
        lines.append(f"    {p['id']} = {p['num_id']},")
    lines += [
        f"    COUNT = {max_id + 1},",
        "};",
        "",
        "struct PotionDef {",
        "    bool valid = false;",
        "    PotionId id = PotionId::NONE;",
        '    const char* name = "";',
        "    PotionRarity rarity = PotionRarity::COMMON;",
        "    ContentPool pool = ContentPool::SHARED;",
        "    PotionTarget target = PotionTarget::SELF;",
        "};",
        "",
        f"inline constexpr size_t kMaxPotionNumId = {max_id};",
        "inline constexpr PotionDef kPotionDefs[kMaxPotionNumId + 1] = {",
    ]
    for i in range(max_id + 1):
        p = by_num.get(i)
        if not p:
            lines.append('    {false, PotionId::NONE, "", PotionRarity::COMMON, ContentPool::SHARED, PotionTarget::SELF},')
        else:
            lines.append(
                f"    {{true, PotionId::{p['id']}, {c_str(p['name'])}, PotionRarity::{p['rarity']}, ContentPool::{p['pool']}, PotionTarget::{p['target']}}},"
            )
    lines += [
        "};",
        "",
        "inline const PotionDef& getPotionDef(PotionId id) {",
        "    size_t idx = static_cast<size_t>(id);",
        "    assert(idx <= kMaxPotionNumId && kPotionDefs[idx].valid);",
        "    return kPotionDefs[idx];",
        "}",
        "",
    ]
    for p in potions:
        params = p.get("params", {})
        if params:
            sname = pascal_from_upper(p["id"]) + "Params"
            lines.append(f"struct {sname} {{")
            for k, v in params.items():
                ctype = "float" if isinstance(v, float) else "int"
                cval = fmt_float(v) if isinstance(v, float) else str(int(v))
                lines.append(f"    {ctype} {camel_from_snake(k)} = {cval};")
            lines.append("};")
            lines.append(f"inline constexpr {sname} k{sname}{{}};")
            lines.append("")
    return "\n".join(lines)


def emit_card_header(cards: list[dict]) -> str:
    cards = sorted(cards, key=lambda x: x["num_id"])
    max_id = max((c["num_id"] for c in cards), default=0)
    by_num = {c["num_id"]: c for c in cards}
    lines = [
        "// AUTO-GENERATED by tools/gen_data.py — DO NOT EDIT.",
        "#pragma once",
        "#include <cassert>",
        "#include <cstddef>",
        "#include <cstdint>",
        '#include "src/core/Types.h"',
        "",
        "enum class CardId : uint16_t {",
        "    UNKNOWN = 0,",
    ]
    for c in cards:
        lines.append(f"    {c['id']} = {c['num_id']},")
    lines += [
        f"    COUNT = {max_id + 1},",
        "};",
        "",
        "enum CardFlag : uint16_t {",
        "    CARD_FLAG_NONE       = 0,",
        "    CARD_FLAG_EXHAUST    = 1 << 0,",
        "    CARD_FLAG_ETHEREAL   = 1 << 1,",
        "    CARD_FLAG_INNATE     = 1 << 2,",
        "    CARD_FLAG_UNPLAYABLE = 1 << 3,",
        "    CARD_FLAG_STRIKE     = 1 << 4,",
        "    CARD_FLAG_HEALING    = 1 << 5,",
        "    CARD_FLAG_SOULBOUND  = 1 << 6,",
        "};",
        "",
        "struct CardStats {",
        "    int8_t cost = 0;",
        "    int16_t damage = 0;",
        "    int16_t block = 0;",
        "    int16_t magic = 0;",
        "    uint16_t flags = CARD_FLAG_NONE;",
        "};",
        "",
        "struct CardDef {",
        "    bool valid = false;",
        "    CardId id = CardId::UNKNOWN;",
        '    const char* name = "";',
        "    CardColor color = CardColor::RED;",
        "    CardRarity rarity = CardRarity::COMMON;",
        "    CardType type = CardType::ATTACK;",
        "    CardTarget target = CardTarget::ENEMY;",
        "    CardStats base{};",
        "    CardStats upgraded{};",
        "};",
        "",
        f"inline constexpr size_t kMaxCardNumId = {max_id};",
        "inline constexpr CardDef kCardDefs[kMaxCardNumId + 1] = {",
    ]
    for i in range(max_id + 1):
        c = by_num.get(i)
        if not c:
            lines.append('    {false, CardId::UNKNOWN, "", CardColor::RED, CardRarity::COMMON, CardType::ATTACK, CardTarget::ENEMY, {0, 0, 0, 0, CARD_FLAG_NONE}, {0, 0, 0, 0, CARD_FLAG_NONE}},')
            continue
        b = c["_base_stats"]
        u = c["_upg_stats"]
        b_str = f"{{{b['cost']}, {b['damage']}, {b['block']}, {b['magic']}, {flags_expr(b['flags'])}}}"
        u_str = f"{{{u['cost']}, {u['damage']}, {u['block']}, {u['magic']}, {flags_expr(u['flags'])}}}"
        lines.append(
            f"    {{true, CardId::{c['id']}, {c_str(c['name'])}, CardColor::{c['color']}, "
            f"CardRarity::{c['rarity']}, CardType::{c['type']}, CardTarget::{c['target']}, "
            f"{b_str}, {u_str}}},"
        )
    lines += [
        "};",
        "",
        "inline const CardDef& getCardDef(CardId id) {",
        "    size_t idx = static_cast<size_t>(id);",
        "    assert(idx <= kMaxCardNumId && kCardDefs[idx].valid);",
        "    return kCardDefs[idx];",
        "}",
        "",
    ]
    for c in cards:
        params = c.get("params", {})
        if params:
            sname = pascal_from_upper(c["id"]) + "Params"
            lines.append(f"struct {sname} {{")
            for k, v in params.items():
                ctype = "float" if isinstance(v, float) else "int"
                cval = fmt_float(v) if isinstance(v, float) else str(int(v))
                lines.append(f"    {ctype} {camel_from_snake(k)} = {cval};")
            lines.append("};")
            lines.append(f"inline constexpr {sname} k{sname}{{}};")
            lines.append("")
    return "\n".join(lines)


def emit_character_header(chars: list[dict]) -> str:
    chars = sorted(chars, key=lambda x: x["num_id"])
    max_id = max((c["num_id"] for c in chars), default=0)
    by_num = {c["num_id"]: c for c in chars}
    lines = [
        "// AUTO-GENERATED by tools/gen_data.py — DO NOT EDIT.",
        "#pragma once",
        "#include <array>",
        "#include <cassert>",
        "#include <cstddef>",
        "#include <cstdint>",
        '#include "src/core/Types.h"',
        '#include "src/generated/CardData.gen.h"',
        '#include "src/generated/RelicData.gen.h"',
        "",
        "enum class CharacterId : uint16_t {",
        "    UNKNOWN = 0,",
    ]
    for c in chars:
        lines.append(f"    {c['id']} = {c['num_id']},")
    lines += [
        f"    COUNT = {max_id + 1},",
        "};",
        "",
        "struct CharacterDef {",
        "    bool valid = false;",
        "    CharacterId id = CharacterId::UNKNOWN;",
        '    const char* name = "";',
        "    CardColor color = CardColor::RED;",
        "    int startingHp = 0;",
        "    int startingGold = 0;",
        "    int maxEnergy = 3;",
        "    int cardsPerTurn = 5;",
        "    const CardId* startingDeck = nullptr;",
        "    size_t startingDeckSize = 0;",
        "    RelicId startingRelic = RelicId::NONE;",
        "};",
        "",
    ]
    for c in chars:
        deck = c["starting_deck"]
        arr_name = f"k{pascal_from_upper(c['id'])}StartingDeck"
        vals = ", ".join(f"CardId::{cid}" for cid in deck)
        lines.append(f"inline constexpr CardId {arr_name}[] = {{{vals}}};")
    lines += [
        "",
        f"inline constexpr size_t kMaxCharacterNumId = {max_id};",
        "inline constexpr CharacterDef kCharacterDefs[kMaxCharacterNumId + 1] = {",
    ]
    for i in range(max_id + 1):
        c = by_num.get(i)
        if not c:
            lines.append('    {false, CharacterId::UNKNOWN, "", CardColor::RED, 0, 0, 3, 5, nullptr, 0, RelicId::NONE},')
        else:
            arr_name = f"k{pascal_from_upper(c['id'])}StartingDeck"
            starting_relic = c.get("starting_relic") or "NONE"
            lines.append(
                f"    {{true, CharacterId::{c['id']}, {c_str(c['name'])}, CardColor::{c['color']}, "
                f"{int(c['starting_hp'])}, {int(c['starting_gold'])}, {int(c['max_energy'])}, "
                f"{int(c['cards_per_turn'])}, {arr_name}, {len(c['starting_deck'])}, RelicId::{starting_relic}}},"
            )
    lines += [
        "};",
        "",
        "inline const CharacterDef& getCharacterDef(CharacterId id) {",
        "    size_t idx = static_cast<size_t>(id);",
        "    assert(idx <= kMaxCharacterNumId && kCharacterDefs[idx].valid);",
        "    return kCharacterDefs[idx];",
        "}",
        "",
    ]
    return "\n".join(lines)


def emit_card_factory(cards: list[dict]) -> str:
    return emit_simple_factory(
        cards,
        "src/card/Cards.h",
        lambda c: ROOT / "src" / "card" / c["color"].lower(),
        "card",
        "std::shared_ptr<AbstractCard>",
        "makeCard",
        "createCard(CardId id)",
        "CardId",
        "",
        "",
    )


def emit_power_factory(powers: list[dict]) -> str:
    return emit_simple_factory(
        powers,
        "src/power/Powers.h",
        lambda _: ROOT / "src" / "power" / "powers",
        "power",
        "std::shared_ptr<AbstractPower>",
        "makePower",
        "createPower(PowerId id, int amount)",
        "PowerId",
        "int amount",
        "amount",
    )


def emit_relic_factory(relics: list[dict]) -> str:
    return emit_simple_factory(
        relics,
        "src/relic/Relics.h",
        lambda _: ROOT / "src" / "relic" / "relics",
        "relic",
        "std::shared_ptr<AbstractRelic>",
        "makeRelic",
        "createRelic(RelicId id)",
        "RelicId",
        "",
        "",
    )


def emit_potion_factory(potions: list[dict]) -> str:
    return emit_simple_factory(
        potions,
        "src/potion/Potions.h",
        lambda _: ROOT / "src" / "potion" / "potions",
        "potion",
        "std::shared_ptr<AbstractPotion>",
        "makePotion",
        "createPotion(PotionId id)",
        "PotionId",
        "",
        "",
    )
