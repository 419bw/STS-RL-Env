"""Loaders and C++ emitters for act monsters and encounter pools."""

from pathlib import Path

from .common import (
    ROOT,
    c_str,
    camel_from_snake,
    check_unique_num_ids,
    emit_simple_factory,
    expand_asc_table,
    fail,
    fmt_float,
    load_json,
    pascal_from_upper,
    require_fields,
)


def load_monsters(data_dir: Path) -> list[dict]:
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
    return monsters


def load_encounters(data_dir: Path, monster_ids: set[str]) -> tuple[list[dict], list[dict]]:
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
                        for pe in picks:
                            require_fields(pe, ["monster", "weight"], p)
                            if pe["monster"] not in monster_ids:
                                fail(f"{p}: encounter '{enc['id']}' references unknown monster '{pe['monster']}'")
                            if float(pe["weight"]) <= 0.0:
                                fail(f"{p}: encounter '{enc['id']}' pick_one weight must be > 0")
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
    return encounters, act_pools


def emit_monster_factory(monsters: list[dict]) -> str:
    return emit_simple_factory(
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


def emit_monster_header(monsters: list[dict]) -> str:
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


def load_events(data_dir: Path) -> list[dict]:
    int_spawn_keys = {"min_floor", "min_gold", "min_act", "max_act"}
    bool_spawn_keys = {"require_curse"}
    allowed_spawn_keys = int_spawn_keys | bool_spawn_keys
    events = []
    paths = sorted(data_dir.glob("act*/events/*.json")) + sorted((data_dir / "shrines").glob("*.json"))
    for p in paths:
        d = load_json(p)
        require_fields(d, ["num_id", "id", "name", "pool"], p)
        pool = d["pool"]
        if pool not in {"ACT1", "ACT2", "ACT3", "SHRINE", "SPECIAL"}:
            fail(f"{p}: invalid event pool '{pool}'")
        spawn = d.get("spawn", {})
        if not isinstance(spawn, dict):
            fail(f"{p}: 'spawn' must be an object")
        for sk, sv in spawn.items():
            if sk not in allowed_spawn_keys:
                fail(f"{p}: unknown spawn predicate '{sk}'")
            if sk in bool_spawn_keys:
                if not isinstance(sv, bool):
                    fail(f"{p}: spawn.{sk} must be a bool, got {sv!r}")
            elif not isinstance(sv, int) or isinstance(sv, bool) or sv < 0:
                fail(f"{p}: spawn.{sk} must be a non-negative int, got {sv!r}")
        d_copy = dict(d)
        d_copy["_subdir"] = "shrine" if pool in {"SHRINE", "SPECIAL"} else p.parent.parent.name
        events.append(d_copy)
    check_unique_num_ids(events, "events")
    return events


def emit_event_factory(events: list[dict]) -> str:
    return emit_simple_factory(
        events,
        "src/room/Events.h",
        lambda e: ROOT / "src" / "room" / e["_subdir"],
        "event",
        "std::shared_ptr<AbstractEvent>",
        "makeEvent",
        "createEvent(EventId id)",
        "EventId",
        "",
        "",
    )


def emit_event_header(events: list[dict]) -> str:
    events = sorted(events, key=lambda x: x["num_id"])
    max_id = max((e["num_id"] for e in events), default=0)
    by_num = {e["num_id"]: e for e in events}
    lines = [
        "// AUTO-GENERATED by tools/gen_data.py — DO NOT EDIT.",
        "#pragma once",
        "#include <cassert>",
        "#include <cstddef>",
        "#include <cstdint>",
        "",
        "enum class EventId : uint16_t {",
        "    NONE = 0,",
    ]
    for e in events:
        lines.append(f"    {e['id']} = {e['num_id']},")
    lines += [
        f"    COUNT = {max_id + 1},",
        "};",
        "",
        "enum class EventPool : uint8_t {",
        "    SHRINE = 0,",
        "    ACT1 = 1,",
        "    ACT2 = 2,",
        "    ACT3 = 3,",
        "    SPECIAL = 4,",
        "};",
        "",
        "struct EventSpawnRule {",
        "    int minFloor = 0;",
        "    int minGold = 0;",
        "    int minAct = 0;",
        "    int maxAct = 0;",
        "    bool requireCurse = false;",
        "};",
        "",
        "struct EventDef {",
        "    bool valid = false;",
        "    EventId id = EventId::NONE;",
        '    const char* name = "";',
        "    EventPool pool = EventPool::SHRINE;",
        "    EventSpawnRule spawn{};",
        "};",
        "",
        f"inline constexpr size_t kMaxEventNumId = {max_id};",
        "inline constexpr EventDef kEventDefs[kMaxEventNumId + 1] = {",
    ]
    for i in range(max_id + 1):
        e = by_num.get(i)
        if not e:
            lines.append('    {false, EventId::NONE, "", EventPool::SHRINE, {}},')
        else:
            spawn = e.get("spawn", {})
            min_floor = int(spawn.get("min_floor", 0))
            min_gold = int(spawn.get("min_gold", 0))
            min_act = int(spawn.get("min_act", 0))
            max_act = int(spawn.get("max_act", 0))
            require_curse = "true" if spawn.get("require_curse", False) else "false"
            lines.append(
                f"    {{true, EventId::{e['id']}, {c_str(e['name'])}, EventPool::{e['pool']}, {{{min_floor}, {min_gold}, {min_act}, {max_act}, {require_curse}}}}},"
            )
    lines += [
        "};",
        "",
        "inline const EventDef& getEventDef(EventId id) {",
        "    size_t idx = static_cast<size_t>(id);",
        "    assert(idx <= kMaxEventNumId && kEventDefs[idx].valid);",
        "    return kEventDefs[idx];",
        "}",
        "",
    ]
    for e in events:
        params = e.get("params", {})
        if params:
            sname = pascal_from_upper(e["id"]) + "Params"
            lines.append(f"struct {sname} {{")
            for k, v in params.items():
                ctype = "float" if isinstance(v, float) else "int"
                cval = fmt_float(v) if isinstance(v, float) else str(int(v))
                lines.append(f"    {ctype} {camel_from_snake(k)} = {cval};")
            lines.append("};")
            lines.append(f"inline constexpr {sname} k{sname}{{}};")
            lines.append("")
    return "\n".join(lines)


def emit_encounter_header(encounters: list[dict], act_pools: list[dict]) -> str:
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
