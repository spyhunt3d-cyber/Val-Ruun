#!/usr/bin/env python3
"""
Val'Ruun non-UE readiness checks.

This script is intentionally text-only: it does not load Unreal, .uasset files,
or Blueprint defaults. It catches documentation/static-data drift before opening
the editor, then points designers at the remaining editor-side work.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from collections import Counter, defaultdict
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Iterable

ROOT = Path(__file__).resolve().parents[1]
VGAME = ROOT / "Valdruun" / "Source" / "VGame"
DATA = VGAME / "Data"


@dataclass
class Finding:
    check: str
    severity: str
    path: str
    line: int
    message: str
    category: str = "GENERAL"


def rel(path: Path) -> str:
    try:
        return str(path.relative_to(ROOT))
    except ValueError:
        return str(path)


def line_number(text: str, index: int) -> int:
    return text.count("\n", 0, index) + 1


def print_findings(findings: list[Finding], json_mode: bool) -> int:
    if json_mode:
        print(json.dumps([asdict(f) for f in findings], indent=2))
    else:
        counts = Counter(f.severity for f in findings)
        print("Val'Ruun readiness findings")
        print("=" * 32)
        print(f"Total: {len(findings)}")
        for severity in ["ERROR", "WARNING", "INFO"]:
            if counts[severity]:
                print(f"{severity}: {counts[severity]}")
        print()
        for f in findings:
            location = f"{f.path}:{f.line}" if f.line else f.path
            print(f"[{f.severity}] {f.check} / {f.category} — {location}")
            print(f"  {f.message}")
    return 1 if any(f.severity == "ERROR" for f in findings) else 0


# ---------------------------------------------------------------------------
# TODO / STUB AUDIT
# ---------------------------------------------------------------------------

TODO_RE = re.compile(r"\b(TODO|FIXME|STUB|PLACEHOLDER|NotImplemented|unimplemented)\b", re.IGNORECASE)


def classify_todo(line: str) -> tuple[str, str]:
    lower = line.lower()
    has_strong_open_marker = any(token in lower for token in ["todo", "fixme", "notimplemented", "unimplemented"])
    has_stub_marker = "stub" in lower
    has_placeholder_only = "placeholder" in lower and not has_strong_open_marker and not has_stub_marker

    if any(token in lower for token in ["online", "steam", "xbox", "playstation", "psn", "gdk", "sdk", "niagara", "build.cs"]):
        return "EXTERNAL_DEPENDENCY", "INFO"
    if any(token in lower for token in ["closes", "replaces", "resolved", "expanded from", "expanded this from", "now wired", "now implemented", "final implementation", "replaced the simplified"]):
        return "DOC_STALE_OR_HISTORICAL", "INFO"
    if has_placeholder_only:
        return "BP_OR_DATA_HOOKUP", "INFO"
    if any(token in lower for token in ["blueprint", "bp", "datatable", "dataasset", "assetmanager", "deferred to bp", "designer"]):
        return "BP_OR_DATA_HOOKUP", "WARNING"
    if any(token in lower for token in ["future", "when", "later", "eventual", "not yet added"]):
        return "FUTURE_FEATURE", "WARNING"
    if any(token in lower for token in ["fixme", "notimplemented", "unimplemented"]):
        return "ACTIONABLE_GAP", "ERROR"
    if has_stub_marker and has_strong_open_marker:
        return "ACTIONABLE_GAP", "WARNING"
    if has_stub_marker:
        return "DOC_STALE_OR_HISTORICAL", "INFO"
    return "ACTIONABLE_GAP", "WARNING"


def check_todo(show_all: bool) -> list[Finding]:
    findings: list[Finding] = []
    for path in sorted(VGAME.rglob("*")):
        if path.suffix.lower() not in {".h", ".cpp"}:
            continue
        for number, text in enumerate(path.read_text(errors="ignore").splitlines(), start=1):
            if not TODO_RE.search(text):
                continue
            category, severity = classify_todo(text)
            if not show_all and severity == "INFO":
                continue
            findings.append(Finding(
                check="todo",
                severity=severity,
                path=rel(path),
                line=number,
                category=category,
                message=text.strip(),
            ))
    return findings


# ---------------------------------------------------------------------------
# STATIC DATA CHECKS
# ---------------------------------------------------------------------------

ID_RE = re.compile(r"inline\s+const\s+FName\s+(\w+)\s*=\s*TEXT\(\s*\"([^\"]*)\"\s*\)")
DEF_RE = re.compile(r"inline\s+const\s+(F\w+Def|FV\w+Def|FVEncounterEntry)\s+(\w+)\s*=\s*\{", re.MULTILINE)
EXPECTED_RE = re.compile(r"Expected(\w+?)(?:Min)?Count\s*=\s*(\d+)")

STATIC_HEADERS = {
    "Items": ("VAllItemsData.h", "VItemIDs", "VItemDefs", "ExpectedItemCount", "exact"),
    "Armor": ("VAllArmorData.h", "VArmorIDs", "VArmorDefs", "ExpectedArmorMinCount", "minimum"),
    "Accessories": ("VAllAccessoriesData.h", "VAccessoryIDs", "VAccessoryDefs", "ExpectedAccessoryMinCount", "minimum"),
    "WeaponTypes": ("VAllWeaponsData.h", "VWeaponTypeIDs", "VWeaponTypeDefs", None, "exact"),
    "WeaponAssets": ("VAllWeaponsData.h", "VWeaponAssetIDs", None, "ExpectedWeaponMinCount", "minimum"),
    "Skills": ("VAllSkillsData.h", "VSkillIDs", "VSkillNodeDefs", "ExpectedSkillCount", "exact_ids_only"),
    "Quests": ("VAllQuestsData.h", "VQuestIDs", "VQuestDefs", "ExpectedQuestMinCount", "minimum"),
    "Enemies": ("VAllEnemiesData.h", "VEnemyIDs", "VEnemyDefs", "ExpectedEnemyMinCount", "minimum"),
    "NPCs": ("VAllNPCsData.h", "VNPCIDs", "VNPCDefs", "ExpectedNPCMinCount", "minimum"),
    "Zones": ("VAllZonesData.h", "VZoneIDs", "VZoneDefs", "ExpectedZoneCount", "exact"),
    "Encounters": ("VAllEncountersData.h", "VEncounterIDs", "VEncounterDefs", None, "exact"),
}


def namespace_block(text: str, namespace: str) -> str:
    marker = f"namespace {namespace}"
    start = text.find(marker)
    if start < 0:
        return ""
    brace = text.find("{", start)
    if brace < 0:
        return ""
    depth = 0
    for i in range(brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[brace + 1:i]
    return text[brace + 1:]


def parse_ids(path: Path, namespace: str | None) -> list[tuple[str, str, int]]:
    if not namespace:
        return []
    text = path.read_text(errors="ignore")
    block = namespace_block(text, namespace)
    out = []
    base = text.find(block) if block else 0
    for m in ID_RE.finditer(block):
        out.append((m.group(1), m.group(2), line_number(text, base + m.start())))
    return out


def parse_defs(path: Path, namespace: str | None) -> list[tuple[str, int]]:
    if not namespace:
        return []
    text = path.read_text(errors="ignore")
    block = namespace_block(text, namespace)
    out = []
    base = text.find(block) if block else 0
    for m in DEF_RE.finditer(block):
        out.append((m.group(2), line_number(text, base + m.start())))
    return out


def registry_expected_counts() -> dict[str, int]:
    header = DATA / "VDataRegistry.h"
    text = header.read_text(errors="ignore") if header.exists() else ""
    values = {}
    for match in re.finditer(r"Expected\w+Count\s*=\s*\d+", text):
        name, value = match.group(0).split("=")
        values[name.strip()] = int(value.strip())
    return values


def duplicate_value_findings(check: str, path: Path, values: list[tuple[str, str, int]]) -> list[Finding]:
    findings: list[Finding] = []
    by_value: dict[str, list[tuple[str, int]]] = defaultdict(list)
    for name, value, line in values:
        by_value[value].append((name, line))
    for value, hits in by_value.items():
        if value and len(hits) > 1:
            names = ", ".join(f"{name}:{line}" for name, line in hits)
            findings.append(Finding(check, "ERROR", rel(path), hits[0][1], f"Duplicate FName value '{value}' in {names}", "STATIC_DATA"))
        if not value:
            findings.append(Finding(check, "ERROR", rel(path), hits[0][1], "Empty FName value", "STATIC_DATA"))
    return findings


def check_static_data() -> list[Finding]:
    findings: list[Finding] = []
    expected = registry_expected_counts()

    for label, (filename, id_ns, def_ns, expected_name, mode) in STATIC_HEADERS.items():
        path = DATA / filename
        if not path.exists():
            findings.append(Finding("static-data", "ERROR", rel(path), 0, "Static data header is missing", "STATIC_DATA"))
            continue

        ids = parse_ids(path, id_ns)
        defs = parse_defs(path, def_ns)
        findings.extend(duplicate_value_findings("static-data", path, ids))

        if def_ns and mode != "exact_ids_only" and len(ids) != len(defs):
            findings.append(Finding(
                "static-data",
                "WARNING",
                rel(path),
                0,
                f"{label}: {id_ns} has {len(ids)} IDs but {def_ns} has {len(defs)} definitions.",
                "COUNT_DRIFT",
            ))
        elif def_ns and mode == "exact_ids_only" and len(defs) != len(ids):
            findings.append(Finding(
                "static-data",
                "INFO",
                rel(path),
                0,
                f"{label}: {id_ns} has {len(ids)} IDs; {def_ns} has {len(defs)} definitions. This may be intentional for partial static defaults, but should be reviewed.",
                "COUNT_DRIFT",
            ))

        if expected_name:
            exp = expected.get(expected_name)
            if exp is None:
                findings.append(Finding("static-data", "WARNING", rel(DATA / "VDataRegistry.h"), 0, f"{expected_name} not found in VDataRegistry.h", "REGISTRY"))
            elif mode == "exact" and len(ids) != exp:
                findings.append(Finding("static-data", "WARNING", rel(path), 0, f"{label}: static ID count {len(ids)} differs from {expected_name}={exp}.", "REGISTRY"))
            elif mode in {"minimum", "exact_ids_only"} and len(ids) < exp:
                findings.append(Finding("static-data", "ERROR", rel(path), 0, f"{label}: static ID count {len(ids)} is below {expected_name}={exp}.", "REGISTRY"))
            elif mode == "minimum" and len(ids) > exp:
                findings.append(Finding("static-data", "INFO", rel(path), 0, f"{label}: static ID count {len(ids)} exceeds stale minimum {expected_name}={exp}.", "REGISTRY"))

    registry_cpp = DATA / "VDataRegistry.cpp"
    if registry_cpp.exists():
        text = registry_cpp.read_text(errors="ignore")
        if "FName(*Weapon->DisplayName.ToString())" in text:
            findings.append(Finding(
                "static-data",
                "WARNING",
                rel(registry_cpp),
                line_number(text, text.find("FName(*Weapon->DisplayName.ToString())")),
                "WeaponMap indexes weapons by DisplayName text, not VWeaponAssetIDs. Verify GetWeapon callers use matching keys or add an explicit WeaponAssetID field.",
                "REGISTRY",
            ))
    return findings


# ---------------------------------------------------------------------------
# BLUEPRINT SURFACE REPORT
# ---------------------------------------------------------------------------

BP_TOKENS = [
    "BlueprintImplementableEvent",
    "BlueprintNativeEvent",
    "BlueprintAssignable",
    "BlueprintCallable",
    "BlueprintPure",
]


def check_blueprint_surface() -> list[Finding]:
    findings: list[Finding] = []
    counts = Counter()
    file_counts = []
    for path in sorted(VGAME.rglob("*.h")):
        text = path.read_text(errors="ignore")
        local = Counter({token: text.count(token) for token in BP_TOKENS})
        total = sum(local.values())
        if total:
            file_counts.append((total, path, local))
            counts.update(local)

    summary = ", ".join(f"{token}={counts[token]}" for token in BP_TOKENS)
    findings.append(Finding("blueprint-surface", "INFO", rel(VGAME), 0, summary, "SUMMARY"))

    for total, path, local in sorted(file_counts, reverse=True)[:20]:
        detail = ", ".join(f"{token}={local[token]}" for token in BP_TOKENS if local[token])
        findings.append(Finding("blueprint-surface", "INFO", rel(path), 0, f"Top Blueprint-facing header: total={total}; {detail}", "HOTSPOT"))
    return findings


# ---------------------------------------------------------------------------
# MAIN
# ---------------------------------------------------------------------------


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Run non-UE Val'Ruun readiness checks.")
    parser.add_argument("check", choices=["all", "todo", "static-data", "blueprint-surface"])
    parser.add_argument("--json", action="store_true", help="Emit machine-readable JSON.")
    parser.add_argument("--all", action="store_true", help="For todo: show informational/historical markers too.")
    args = parser.parse_args(argv)

    findings: list[Finding] = []
    if args.check in {"all", "todo"}:
        findings.extend(check_todo(show_all=args.all))
    if args.check in {"all", "static-data"}:
        findings.extend(check_static_data())
    if args.check in {"all", "blueprint-surface"}:
        findings.extend(check_blueprint_surface())

    return print_findings(findings, args.json)


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
