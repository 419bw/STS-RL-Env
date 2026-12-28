#!/usr/bin/env python3
"""Generate compile-time C++ data headers and vocab.json from data/*.json."""

import argparse
import hashlib
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DATA_DIR = ROOT / "data"
OUT_DIR = ROOT / "src" / "generated"

CARD_COLORS = {"RED", "GREEN", "BLUE", "PURPLE", "COLORLESS", "CURSE"}
CONTENT_POOLS = {"SHARED", "RED", "GREEN", "BLUE", "PURPLE"}
CARD_RARITIES = {"BASIC", "COMMON", "UNCOMMON", "RARE", "SPECIAL", "CURSE"}
CARD_TYPES = {"ATTACK", "SKILL", "POWER", "STATUS", "CURSE"}
CARD_TARGETS = {"ENEMY", "ALL_ENEMY", "SELF", "NONE", "RANDOM"}
CARD_FLAGS = {
    "EXHAUST": "CARD_FLAG_EXHAUST",
    "ETHEREAL": "CARD_FLAG_ETHEREAL",
    "INNATE": "CARD_FLAG_INNATE",
    "UNPLAYABLE": "CARD_FLAG_UNPLAYABLE",
    "STRIKE": "CARD_FLAG_STRIKE",
}
POWER_TYPES = {"BUFF", "DEBUFF"}
RELIC_RARITIES = {"STARTER", "COMMON", "UNCOMMON", "RARE", "SHOP", "BOSS", "EVENT"}
POTION_RARITIES = {"COMMON", "UNCOMMON", "RARE"}
POTION_TARGETS = {"ENEMY", "ALL_ENEMY", "SELF", "NONE"}


def fail(msg: str) -> None:
    print(f"[gen_data] ERROR: {msg}", file=sys.stderr)
    sys.exit(1)


def load_json(path: Path) -> dict:
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except Exception as exc:
        fail(f"Failed to parse {path}: {exc}")
    if not isinstance(data, dict):
        fail(f"{path}: root must be a JSON object")
    return data


def require_fields(data: dict, fields: list[str], path: Path) -> None:
    for f in fields:
        if f not in data:
            fail(f"{path}: missing required field '{f}'")


def check_unique_num_ids(items: list[dict], category: str) -> None:
    seen_num: dict[int, str] = {}
    seen_id: set[str] = set()
    for it in items:
        nid = it["num_id"]
        sid = it["id"]
        if not isinstance(nid, int) or isinstance(nid, bool) or nid <= 0:
            fail(f"{category} '{sid}': num_id must be a positive integer, got {nid!r}")
        if nid in seen_num:
            fail(f"{category}: duplicate num_id {nid} ('{seen_num[nid]}' and '{sid}')")
        if sid in seen_id:
            fail(f"{category}: duplicate id '{sid}'")
        seen_num[nid] = sid
        seen_id.add(sid)


def expand_asc_table(table: dict, path: Path, field: str):
    if not isinstance(table, dict) or "asc0" not in table:
        fail(f"{path}: '{field}' must be an object containing 'asc0'")
    parsed = []
    for k, v in table.items():
        if not k.startswith("asc"):
            fail(f"{path}: '{field}' invalid tier key '{k}'")
        try:
            lvl = int(k[3:])
        except ValueError:
            fail(f"{path}: '{field}' invalid tier key '{k}'")
        if not (0 <= lvl <= 20):
            fail(f"{path}: '{field}' tier '{k}' out of [0, 20]")
        parsed.append((lvl, v))
    parsed.sort(key=lambda pair: pair[0])
    out = [None] * 21
    cur = parsed[0][1]
    p_idx = 0
    for lvl in range(21):
        if p_idx < len(parsed) and parsed[p_idx][0] == lvl:
            cur = parsed[p_idx][1]
            p_idx += 1
        out[lvl] = cur
    return out


def c_str(s: str) -> str:
    return json.dumps(s, ensure_ascii=False)


def pascal_from_upper(name: str) -> str:
    return "".join(part.capitalize() for part in name.split("_"))


def camel_from_snake(name: str) -> str:
    parts = name.split("_")
    return parts[0] + "".join(p.capitalize() for p in parts[1:])


def fmt_float(v: float) -> str:
    s = f"{float(v):.6f}".rstrip("0").rstrip(".")
    return f"{s}.0f" if "." not in s else f"{s}f"


def parse_flags(flag_list: list, path: Path, field: str) -> set[str]:
    out = set()
    if not isinstance(flag_list, list):
        fail(f"{path}: '{field}' must be a list")
    for fl in flag_list:
        if fl not in CARD_FLAGS:
            fail(f"{path}: unknown flag '{fl}' in '{field}'")
        out.add(fl)
    return out


def flags_expr(flags: set[str]) -> str:
    if not flags:
        return "CARD_FLAG_NONE"
    return " | ".join(CARD_FLAGS[f] for f in sorted(flags))


def generate_all(data_dir: Path) -> dict[str, str]:
    powers = []
    for p in sorted((data_dir / "powers").glob("*.json")):
        d = load_json(p)
        require_fields(d, ["num_id", "id", "name", "type"], p)
        if d["type"] not in POWER_TYPES:
            fail(f"{p}: invalid power type '{d['type']}'")
        powers.append(d)
    check_unique_num_ids(powers, "powers")
    power_ids = {d["id"] for d in powers}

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
    card_ids = {d["id"] for d in cards}

    monsters = []
    for p in sorted((data_dir / "act1" / "monsters").glob("*.json")):
        d = load_json(p)
        require_fields(d, ["num_id", "id", "name", "hp"], p)
        hp_expanded = expand_asc_table(d["hp"], p, "hp")
        hp_min = []
        hp_max = []
        for lvl, rng in enumerate(hp_expanded):
            if not (isinstance(rng, list) and len(rng) == 2 and all(isinstance(x, int) for x in rng)):
                fail(f"{p}: hp at asc{lvl} must be [min, max] integer pair, got {rng!r}")
            if rng[0] > rng[1] or rng[0] <= 0:
                fail(f"{p}: hp range {rng} invalid at asc{lvl}")
            hp_min.append(rng[0])
            hp_max.append(rng[1])
        d["_hp_min"] = hp_min
        d["_hp_max"] = hp_max
        d["_moves"] = {
            mk: expand_asc_table(mv, p, f"moves.{mk}")
            for mk, mv in d.get("moves", {}).items()
        }
        d["_act"] = p.parent.parent.name
        monsters.append(d)
    check_unique_num_ids(monsters, "monsters")
    monster_ids = {d["id"] for d in monsters}

    encounters = []
    act_pools = []
    for p in sorted(data_dir.glob("act*/encounters.json")):
        d = load_json(p)
        require_fields(d, ["act", "pools", "encounters"], p)
        act = int(d["act"])
        if act <= 0:
            fail(f"{p}: 'act' must be a positive integer, got {act}")
        local_ids = set()
        for enc in d["encounters"]:
            require_fields(enc, ["num_id", "id", "name"], p)
            has_slots = "slots" in enc
            has_variants = "variants" in enc
            if has_slots == has_variants:
                fail(f"{p}: encounter '{enc['id']}' must define exactly one of 'slots' or 'variants'")
            if has_slots:
                if not isinstance(enc["slots"], list) or not enc["slots"]:
                    fail(f"{p}: encounter '{enc['id']}' slots must be a non-empty list")
                for slot in enc["slots"]:
                    keys = [k for k in ("monster", "pick_one", "pick_group") if k in slot]
                    if len(keys) != 1:
                        fail(f"{p}: encounter '{enc['id']}' slot must have exactly one of monster/pick_one/pick_group")
                    kind = keys[0]
                    if kind == "monster":
                        if slot["monster"] not in monster_ids:
                            fail(f"{p}: encounter '{enc['id']}' references unknown monster '{slot['monster']}'")
                    elif kind == "pick_one":
                        picks = slot["pick_one"]
                        if not isinstance(picks, list) or not picks:
                            fail(f"{p}: encounter '{enc['id']}' pick_one must be non-empty")
                        total_w = 0.0
                        for pe in picks:
                            require_fields(pe, ["monster", "weight"], p)
                            if pe["monster"] not in monster_ids:
                                fail(f"{p}: encounter '{enc['id']}' references unknown monster '{pe['monster']}'")
                            w = float(pe["weight"])
                            if w <= 0.0:
                                fail(f"{p}: encounter '{enc['id']}' pick_one weight must be > 0")
                            total_w += w
                    else:
                        pg = slot["pick_group"]
                        require_fields(pg, ["count", "pool"], p)
                        cnt = int(pg["count"])
                        pool = pg["pool"]
                        if not isinstance(pool, list) or cnt <= 0 or cnt > len(pool):
                            fail(f"{p}: encounter '{enc['id']}' pick_group count {cnt} invalid for pool size {len(pool)}")
                        for mid in pool:
                            if mid not in monster_ids:
                                fail(f"{p}: encounter '{enc['id']}' references unknown monster '{mid}'")
            else:
                variants = enc["variants"]
                if not isinstance(variants, list) or not variants:
                    fail(f"{p}: encounter '{enc['id']}' variants must be non-empty")
                for var in variants:
                    if not isinstance(var, list) or not var:
                        fail(f"{p}: encounter '{enc['id']}' variant must be non-empty list")
                    for mid in var:
                        if mid not in monster_ids:
                            fail(f"{p}: encounter '{enc['id']}' references unknown monster '{mid}'")
            enc_copy = dict(enc)
            enc_copy["_act"] = act
            encounters.append(enc_copy)
            local_ids.add(enc["id"])

        pools = d["pools"]
        require_fields(pools, ["weak", "strong", "elite", "boss"], p)
        for pname in ("weak", "strong", "elite", "boss"):
            pool_obj = pools[pname]
            require_fields(pool_obj, ["entries"], p)
            if pname != "boss":
                require_fields(pool_obj, ["count"], p)
            entries = pool_obj["entries"]
            if not isinstance(entries, list) or not entries:
                fail(f"{p}: pool '{pname}' entries must be non-empty")
            for entry in entries:
                require_fields(entry, ["id", "weight"], p)
                if entry["id"] not in local_ids:
                    fail(f"{p}: pool '{pname}' references unknown encounter '{entry['id']}'")
                if float(entry["weight"]) <= 0.0:
                    fail(f"{p}: pool '{pname}' entry '{entry['id']}' weight must be > 0")

        exclusions = d.get("exclusions", {})
        if not isinstance(exclusions, dict):
            fail(f"{p}: 'exclusions' must be an object")
        for prev_id, banned_list in exclusions.items():
            if prev_id not in local_ids:
                fail(f"{p}: exclusions key '{prev_id}' unknown")
            for bid in banned_list:
                if bid not in local_ids:
                    fail(f"{p}: exclusions value '{bid}' unknown for '{prev_id}'")

        act_pools.append({
            "act": act,
            "pools": pools,
            "exclusions": exclusions,
        })
    check_unique_num_ids(encounters, "encounters")

    characters = []
    for p in sorted((data_dir / "characters").glob("*.json")):
        d = load_json(p)
        require_fields(d, ["num_id", "id", "name", "color", "starting_hp", "starting_gold", "max_energy", "cards_per_turn", "starting_deck"], p)
        if d["color"] not in CARD_COLORS:
            fail(f"{p}: invalid character color '{d['color']}'")
        for cid in d["starting_deck"]:
            if cid not in card_ids:
                fail(f"{p}: starting_deck references unknown card '{cid}'")
        characters.append(d)
    check_unique_num_ids(characters, "characters")

    asc_path = data_dir / "ascension.json"
    asc_raw = load_json(asc_path)
    asc_expanded = {k: expand_asc_table(v, asc_path, k) for k, v in asc_raw.items()}

    econ_path = data_dir / "economy.json"
    econ = load_json(econ_path)

    # Canonical schema hash binds .pt checkpoints to stable numeric IDs & vocabulary.
    canonical = {
        "cards": sorted((d["num_id"], d["id"], d["color"]) for d in cards),
        "powers": sorted((d["num_id"], d["id"]) for d in powers),
        "relics": sorted((d["num_id"], d["id"], d["pool"]) for d in relics),
        "potions": sorted((d["num_id"], d["id"], d["pool"]) for d in potions),
        "monsters": sorted((d["num_id"], d["id"]) for d in monsters),
        "encounters": sorted((d["num_id"], d["id"], d["_act"]) for d in encounters),
        "characters": sorted((d["num_id"], d["id"]) for d in characters),
    }
    schema_hash_hex = "0x" + hashlib.sha256(
        json.dumps(canonical, sort_keys=True, separators=(",", ":")).encode("utf-8")
    ).hexdigest()[:16].upper()

    files: dict[str, str] = {}

    files["DataSchema.gen.h"] = (
        "// AUTO-GENERATED by tools/gen_data.py — DO NOT EDIT.\n"
        "#pragma once\n"
        "#include <cstdint>\n\n"
        f"inline constexpr uint64_t kDataSchemaHash = {schema_hash_hex}ULL;\n"
    )

    files["PowerData.gen.h"] = _emit_power_header(powers)
    files["PowerFactory.gen.cpp"] = _emit_power_factory(powers)
    files["RelicData.gen.h"] = _emit_relic_header(relics)
    files["RelicFactory.gen.cpp"] = _emit_relic_factory(relics)
    files["PotionData.gen.h"] = _emit_potion_header(potions)
    files["PotionFactory.gen.cpp"] = _emit_potion_factory(potions)
    files["CardData.gen.h"] = _emit_card_header(cards)
    files["CardFactory.gen.cpp"] = _emit_card_factory(cards)
    files["MonsterData.gen.h"] = _emit_monster_header(monsters)
    files["MonsterFactory.gen.cpp"] = _emit_monster_factory(monsters)
    files["EncounterData.gen.h"] = _emit_encounter_header(encounters, act_pools)
    files["AscensionData.gen.h"] = _emit_ascension_header(asc_expanded, econ)
    files["CharacterData.gen.h"] = _emit_character_header(characters)

    vocab = {
        "schema_hash": schema_hash_hex,
        "cards": {d["id"]: d["num_id"] for d in sorted(cards, key=lambda x: x["num_id"])},
        "powers": {d["id"]: d["num_id"] for d in sorted(powers, key=lambda x: x["num_id"])},
        "relics": {d["id"]: d["num_id"] for d in sorted(relics, key=lambda x: x["num_id"])},
        "potions": {d["id"]: d["num_id"] for d in sorted(potions, key=lambda x: x["num_id"])},
        "monsters": {d["id"]: d["num_id"] for d in sorted(monsters, key=lambda x: x["num_id"])},
        "encounters": {d["id"]: d["num_id"] for d in sorted(encounters, key=lambda x: x["num_id"])},
        "characters": {d["id"]: d["num_id"] for d in sorted(characters, key=lambda x: x["num_id"])},
    }
    files["vocab.json"] = json.dumps(vocab, ensure_ascii=False, indent=2) + "\n"
    return files


def _emit_power_header(powers: list[dict]) -> str:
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


def _emit_relic_header(relics: list[dict]) -> str:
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


def _emit_potion_header(potions: list[dict]) -> str:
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


def _emit_card_header(cards: list[dict]) -> str:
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
    return "\n".join(lines)


def _emit_simple_factory(
    items: list[dict],
    header_include: str,
    cpp_dir_fn,
    label: str,
    return_type: str,
    fn_prefix: str,
    create_sig: str,
    id_enum: str,
    decl_params: str,
    call_args: str,
) -> str:
    items = sorted(items, key=lambda x: x["num_id"])
    lines = [
        "// AUTO-GENERATED by tools/gen_data.py — DO NOT EDIT.",
        f'#include "{header_include}"',
        "",
    ]
    for it in items:
        cpp_path = cpp_dir_fn(it) / f"{pascal_from_upper(it['id'])}.cpp"
        if not cpp_path.exists():
            fail(f"Missing {label} implementation for '{it['id']}': {cpp_path}")
        lines.append(f"{return_type} {fn_prefix}_{it['id']}({decl_params});")
    lines += [
        "",
        f"{return_type} {create_sig} {{",
        "    switch (id) {",
    ]
    for it in items:
        lines.append(f"        case {id_enum}::{it['id']}: return {fn_prefix}_{it['id']}({call_args});")
    lines += [
        "        default: return nullptr;",
        "    }",
        "}",
        "",
    ]
    return "\n".join(lines)


def _emit_card_factory(cards: list[dict]) -> str:
    return _emit_simple_factory(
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


def _emit_power_factory(powers: list[dict]) -> str:
    return _emit_simple_factory(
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


def _emit_relic_factory(relics: list[dict]) -> str:
    return _emit_simple_factory(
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


def _emit_potion_factory(potions: list[dict]) -> str:
    return _emit_simple_factory(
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


def _emit_monster_factory(monsters: list[dict]) -> str:
    return _emit_simple_factory(
        monsters,
        "src/character/Monsters.h",
        lambda m: ROOT / "src" / "character" / "monster" / m["_act"],
        "monster",
        "std::shared_ptr<Monster>",
        "makeMonster",
        "createMonster(MonsterId id, int ascensionLevel)",
        "MonsterId",
        "int ascensionLevel",
        "ascensionLevel",
    )


def _emit_monster_header(monsters: list[dict]) -> str:
    monsters = sorted(monsters, key=lambda x: x["num_id"])
    max_id = max((m["num_id"] for m in monsters), default=0)
    by_num = {m["num_id"]: m for m in monsters}
    lines = [
        "// AUTO-GENERATED by tools/gen_data.py — DO NOT EDIT.",
        "#pragma once",
        "#include <array>",
        "#include <cassert>",
        "#include <cstddef>",
        "#include <cstdint>",
        "",
        "enum class MonsterId : uint16_t {",
        "    UNKNOWN = 0,",
    ]
    for m in monsters:
        lines.append(f"    {m['id']} = {m['num_id']},")
    lines += [
        f"    COUNT = {max_id + 1},",
        "};",
        "",
        "struct MonsterDef {",
        "    bool valid = false;",
        "    MonsterId id = MonsterId::UNKNOWN;",
        '    const char* name = "";',
        "    std::array<int16_t, 21> hpMin{};",
        "    std::array<int16_t, 21> hpMax{};",
        "};",
        "",
        f"inline constexpr size_t kMaxMonsterNumId = {max_id};",
        "inline constexpr MonsterDef kMonsterDefs[kMaxMonsterNumId + 1] = {",
    ]
    for i in range(max_id + 1):
        m = by_num.get(i)
        if not m:
            zeros = ", ".join(["0"] * 21)
            lines.append(f'    {{false, MonsterId::UNKNOWN, "", {{{{{zeros}}}}}, {{{{{zeros}}}}}}},')
        else:
            hp_min = ", ".join(str(x) for x in m["_hp_min"])
            hp_max = ", ".join(str(x) for x in m["_hp_max"])
            lines.append(
                f"    {{true, MonsterId::{m['id']}, {c_str(m['name'])}, {{{{{hp_min}}}}}, {{{{{hp_max}}}}}}},"
            )
    lines += [
        "};",
        "",
        "inline const MonsterDef& getMonsterDef(MonsterId id) {",
        "    size_t idx = static_cast<size_t>(id);",
        "    assert(idx <= kMaxMonsterNumId && kMonsterDefs[idx].valid);",
        "    return kMonsterDefs[idx];",
        "}",
        "",
    ]
    for m in monsters:
        moves = m["_moves"]
        if moves:
            sname = pascal_from_upper(m["id"]) + "Moves"
            lines.append(f"struct {sname} {{")
            for mk, arr in moves.items():
                vals = ", ".join(str(int(x)) for x in arr)
                lines.append(f"    std::array<int16_t, 21> {camel_from_snake(mk)}{{{{{vals}}}}};")
            lines.append("};")
            lines.append(f"inline constexpr {sname} k{sname}{{}};")
            lines.append("")
    return "\n".join(lines)


def _emit_ascension_header(asc: dict[str, list], econ: dict) -> str:
    lines = [
        "// AUTO-GENERATED by tools/gen_data.py — DO NOT EDIT.",
        "#pragma once",
        "#include <array>",
        "#include <cstdint>",
        "",
        "struct AscensionConfig {",
    ]
    for k, arr in asc.items():
        ctype = "float" if any(isinstance(v, float) for v in arr) else "int"
        lines.append(f"    {ctype} {camel_from_snake(k)};")
    lines += [
        "};",
        "",
        "inline constexpr std::array<AscensionConfig, 21> kAscensionTable = {{",
    ]
    keys = list(asc.keys())
    for lvl in range(21):
        vals = []
        for k in keys:
            v = asc[k][lvl]
            vals.append(fmt_float(v) if isinstance(v, float) else str(int(v)))
        lines.append(f"    {{{', '.join(vals)}}},")
    lines += [
        "}};",
        "",
        "struct EconomyConfig {",
    ]
    for k, v in econ.items():
        if isinstance(v, list) and len(v) == 2:
            lines.append(f"    int {camel_from_snake(k)}Min = {int(v[0])};")
            lines.append(f"    int {camel_from_snake(k)}Max = {int(v[1])};")
        elif isinstance(v, float):
            lines.append(f"    float {camel_from_snake(k)} = {fmt_float(v)};")
        else:
            lines.append(f"    int {camel_from_snake(k)} = {int(v)};")
    lines += [
        "};",
        "",
        "inline constexpr EconomyConfig kEconomyConfig{};",
        "",
    ]
    return "\n".join(lines)


def _emit_encounter_header(encounters: list[dict], act_pools: list[dict]) -> str:
    encounters = sorted(encounters, key=lambda x: x["num_id"])
    act_pools = sorted(act_pools, key=lambda x: x["act"])
    max_id = max((e["num_id"] for e in encounters), default=0)
    by_num = {e["num_id"]: e for e in encounters}
    lines = [
        "// AUTO-GENERATED by tools/gen_data.py — DO NOT EDIT.",
        "#pragma once",
        "#include <cassert>",
        "#include <cstddef>",
        "#include <cstdint>",
        '#include "src/generated/MonsterData.gen.h"',
        "",
        "enum class EncounterId : uint16_t {",
        "    UNKNOWN = 0,",
    ]
    for e in encounters:
        lines.append(f"    {e['id']} = {e['num_id']},")
    lines += [
        f"    COUNT = {max_id + 1},",
        "};",
        "",
        "enum class EncounterSlotKind : uint8_t {",
        "    FIXED = 0,",
        "    PICK_ONE = 1,",
        "    PICK_GROUP = 2,",
        "};",
        "",
        "struct EncounterPickEntry {",
        "    MonsterId monster = MonsterId::UNKNOWN;",
        "    float weight = 0.0f;",
        "};",
        "",
        "struct EncounterSlotDef {",
        "    EncounterSlotKind kind = EncounterSlotKind::FIXED;",
        "    MonsterId monster = MonsterId::UNKNOWN;",
        "    uint8_t groupCount = 0;",
        "    const EncounterPickEntry* picks = nullptr;",
        "    size_t pickCount = 0;",
        "    const MonsterId* pool = nullptr;",
        "    size_t poolCount = 0;",
        "};",
        "",
        "struct EncounterVariantDef {",
        "    const MonsterId* monsters = nullptr;",
        "    size_t count = 0;",
        "};",
        "",
        "struct EncounterDef {",
        "    bool valid = false;",
        "    EncounterId id = EncounterId::UNKNOWN;",
        '    const char* name = "";',
        "    uint8_t act = 0;",
        "    const EncounterSlotDef* slots = nullptr;",
        "    size_t slotCount = 0;",
        "    const EncounterVariantDef* variants = nullptr;",
        "    size_t variantCount = 0;",
        "};",
        "",
        "struct EncounterPoolEntry {",
        "    EncounterId id = EncounterId::UNKNOWN;",
        "    float weight = 0.0f;",
        "};",
        "",
        "struct EncounterExclusionDef {",
        "    EncounterId prev = EncounterId::UNKNOWN;",
        "    const EncounterId* banned = nullptr;",
        "    size_t bannedCount = 0;",
        "};",
        "",
        "struct ActEncounterPoolsDef {",
        "    uint8_t act = 0;",
        "    int weakCount = 0;",
        "    int strongCount = 0;",
        "    int eliteCount = 0;",
        "    const EncounterPoolEntry* weak = nullptr;",
        "    size_t weakSize = 0;",
        "    const EncounterPoolEntry* strong = nullptr;",
        "    size_t strongSize = 0;",
        "    const EncounterPoolEntry* elite = nullptr;",
        "    size_t eliteSize = 0;",
        "    const EncounterPoolEntry* boss = nullptr;",
        "    size_t bossSize = 0;",
        "    const EncounterExclusionDef* exclusions = nullptr;",
        "    size_t exclusionCount = 0;",
        "};",
        "",
    ]

    for e in encounters:
        pfx = f"kEnc{pascal_from_upper(e['id'])}"
        if "slots" in e:
            slot_inits = []
            for s_idx, slot in enumerate(e["slots"]):
                if "monster" in slot:
                    slot_inits.append(
                        f"{{EncounterSlotKind::FIXED, MonsterId::{slot['monster']}, 0, nullptr, 0, nullptr, 0}}"
                    )
                elif "pick_one" in slot:
                    arr_name = f"{pfx}Slot{s_idx}Picks"
                    vals = ", ".join(
                        f"{{MonsterId::{pe['monster']}, {fmt_float(pe['weight'])}}}"
                        for pe in slot["pick_one"]
                    )
                    lines.append(f"inline constexpr EncounterPickEntry {arr_name}[] = {{{vals}}};")
                    slot_inits.append(
                        f"{{EncounterSlotKind::PICK_ONE, MonsterId::UNKNOWN, 0, {arr_name}, {len(slot['pick_one'])}, nullptr, 0}}"
                    )
                else:
                    pg = slot["pick_group"]
                    arr_name = f"{pfx}Slot{s_idx}Pool"
                    vals = ", ".join(f"MonsterId::{mid}" for mid in pg["pool"])
                    lines.append(f"inline constexpr MonsterId {arr_name}[] = {{{vals}}};")
                    slot_inits.append(
                        f"{{EncounterSlotKind::PICK_GROUP, MonsterId::UNKNOWN, {int(pg['count'])}, nullptr, 0, {arr_name}, {len(pg['pool'])}}}"
                    )
            lines.append(f"inline constexpr EncounterSlotDef {pfx}Slots[] = {{")
            for init in slot_inits:
                lines.append(f"    {init},")
            lines.append("};")
        else:
            var_inits = []
            for v_idx, var in enumerate(e["variants"]):
                arr_name = f"{pfx}Var{v_idx}"
                vals = ", ".join(f"MonsterId::{mid}" for mid in var)
                lines.append(f"inline constexpr MonsterId {arr_name}[] = {{{vals}}};")
                var_inits.append(f"{{{arr_name}, {len(var)}}}")
            lines.append(f"inline constexpr EncounterVariantDef {pfx}Variants[] = {{")
            for init in var_inits:
                lines.append(f"    {init},")
            lines.append("};")
    lines.append("")

    lines.append(f"inline constexpr size_t kMaxEncounterNumId = {max_id};")
    lines.append("inline constexpr EncounterDef kEncounterDefs[kMaxEncounterNumId + 1] = {")
    for i in range(max_id + 1):
        e = by_num.get(i)
        if not e:
            lines.append('    {false, EncounterId::UNKNOWN, "", 0, nullptr, 0, nullptr, 0},')
        else:
            pfx = f"kEnc{pascal_from_upper(e['id'])}"
            if "slots" in e:
                lines.append(
                    f"    {{true, EncounterId::{e['id']}, {c_str(e['name'])}, {e['_act']}, "
                    f"{pfx}Slots, {len(e['slots'])}, nullptr, 0}},"
                )
            else:
                lines.append(
                    f"    {{true, EncounterId::{e['id']}, {c_str(e['name'])}, {e['_act']}, "
                    f"nullptr, 0, {pfx}Variants, {len(e['variants'])}}},"
                )
    lines.append("};")
    lines.append("")

    for ap in act_pools:
        act = ap["act"]
        pools = ap["pools"]
        for pname in ("weak", "strong", "elite", "boss"):
            entries = pools[pname]["entries"]
            arr_name = f"kAct{act}{pname.capitalize()}Pool"
            vals = ", ".join(
                f"{{EncounterId::{en['id']}, {fmt_float(en['weight'])}}}"
                for en in entries
            )
            lines.append(f"inline constexpr EncounterPoolEntry {arr_name}[] = {{{vals}}};")
        ex_items = list(ap["exclusions"].items())
        for prev_id, banned in ex_items:
            arr_name = f"kAct{act}Excl{pascal_from_upper(prev_id)}"
            vals = ", ".join(f"EncounterId::{bid}" for bid in banned)
            lines.append(f"inline constexpr EncounterId {arr_name}[] = {{{vals}}};")
        if ex_items:
            lines.append(f"inline constexpr EncounterExclusionDef kAct{act}Exclusions[] = {{")
            for prev_id, banned in ex_items:
                arr_name = f"kAct{act}Excl{pascal_from_upper(prev_id)}"
                lines.append(f"    {{EncounterId::{prev_id}, {arr_name}, {len(banned)}}},")
            lines.append("};")
    lines.append("")

    lines.append("inline constexpr ActEncounterPoolsDef kActEncounterPools[] = {")
    for ap in act_pools:
        act = ap["act"]
        pools = ap["pools"]
        ex_count = len(ap["exclusions"])
        ex_ptr = f"kAct{act}Exclusions" if ex_count else "nullptr"
        lines.append(
            f"    {{{act}, {int(pools['weak']['count'])}, {int(pools['strong']['count'])}, {int(pools['elite']['count'])}, "
            f"kAct{act}WeakPool, {len(pools['weak']['entries'])}, "
            f"kAct{act}StrongPool, {len(pools['strong']['entries'])}, "
            f"kAct{act}ElitePool, {len(pools['elite']['entries'])}, "
            f"kAct{act}BossPool, {len(pools['boss']['entries'])}, "
            f"{ex_ptr}, {ex_count}}},"
        )
    lines.append("};")
    lines.append("")
    lines += [
        "inline const EncounterDef& getEncounterDef(EncounterId id) {",
        "    size_t idx = static_cast<size_t>(id);",
        "    assert(idx <= kMaxEncounterNumId && kEncounterDefs[idx].valid);",
        "    return kEncounterDefs[idx];",
        "}",
        "",
        "inline const ActEncounterPoolsDef& getActEncounterPoolsDef(int act) {",
        "    for (const auto& pools : kActEncounterPools) {",
        "        if (pools.act == act) return pools;",
        "    }",
        '    assert(false && "Unknown act encounter pool");',
        "    return kActEncounterPools[0];",
        "}",
        "",
    ]
    return "\n".join(lines)


def _emit_character_header(chars: list[dict]) -> str:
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
            lines.append('    {false, CharacterId::UNKNOWN, "", CardColor::RED, 0, 0, 3, 5, nullptr, 0},')
        else:
            arr_name = f"k{pascal_from_upper(c['id'])}StartingDeck"
            lines.append(
                f"    {{true, CharacterId::{c['id']}, {c_str(c['name'])}, CardColor::{c['color']}, "
                f"{int(c['starting_hp'])}, {int(c['starting_gold'])}, {int(c['max_energy'])}, "
                f"{int(c['cards_per_turn'])}, {arr_name}, {len(c['starting_deck'])}}},"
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


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--data-dir", type=Path, default=DATA_DIR)
    parser.add_argument("--out-dir", type=Path, default=OUT_DIR)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()

    files = generate_all(args.data_dir)
    if args.check:
        stale = []
        for name, content in files.items():
            target = args.out_dir / name
            if not target.exists() or target.read_text(encoding="utf-8") != content:
                stale.append(name)
        if stale:
            fail(f"Generated files out of date: {', '.join(stale)}. Run: python tools/gen_data.py")
        print(f"[gen_data] OK ({len(files)} files up to date)")
        return

    args.out_dir.mkdir(parents=True, exist_ok=True)
    for name, content in files.items():
        (args.out_dir / name).write_text(content, encoding="utf-8", newline="\n")
    print(f"[gen_data] Generated {len(files)} files in {args.out_dir}")


if __name__ == "__main__":
    main()
