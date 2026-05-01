---
name: dialogue
description: VDialogueWidget BIE contract, VDialogueManager delegate lifecycle, and Blueprint wiring for Val'Ruun dialogue system
---

## Activation

This skill triggers when editing these files:
- `Valdruun/Source/VGame/Dialogue/VDialogueWidget.*`
- `Valdruun/Source/VGame/Dialogue/VDialogueManager.*`
- `Valdruun/Source/VGame/Dialogue/VDialogueData.*`
- `docs/blueprint-wiring-guide.md`

Keywords: dialogue, BIE, OnDialogueOpened, OnNodeDisplayed, OnDialogueEnded, VDialogueManager

---

You are working on the **Val'Ruun dialogue system**.

## Key Files
- `Dialogue/VDialogueWidget.h/.cpp` — Abstract UUserWidget; C++ drives logic, Blueprint implements all visuals via BIEs
- `Dialogue/VDialogueManager.h/.cpp` — UGameInstanceSubsystem; owns the running dialogue session and fires delegates
- `Dialogue/VDialogueData.h/.cpp` — UDataAsset; node trees, choices, speaker assignments
- `docs/blueprint-wiring-guide.md` — per-widget Blueprint wiring steps

## BIE Lifecycle Order (critical — order matters)

1. **`OnDialogueOpened(FName DialogueID)`** — fires once when dialogue starts, **before** the first node. Blueprint must: animate panel in, disable player movement, set input mode to Game+UI, show letterbox if desired.
2. **`OnNodeDisplayed(FName NodeID)`** — fires each time a node is ready to display. Blueprint must: update speaker portrait, name, text; start typewriter animation.
3. **`OnChoicesReady(TArray<FVDialogueChoice>)`** — fires when player choices are available. Blueprint must: populate choice buttons, show choice panel.
4. **`OnDialogueEnded(FName DialogueID)`** — fires when session ends. Blueprint must: animate panel out, restore input mode, hide letterbox.

## Critical Rules
- `OnDialogueOpened` fires before `OnNodeDisplayed` — never use `OnNodeDisplayed` for panel-open animation; it's too late.
- `HandleOnDialogueStarted` is bound in `NativeConstruct` and unbound in `NativeDestruct` — always maintain symmetry when adding new delegate bindings.
- `DialogueManagerRef` is a `TWeakObjectPtr<UVDialogueManager>` — always call `.IsValid()` before `.Get()`.
- `VDialogueManager` is a `UGameInstanceSubsystem` — access via `GetGameInstance()->GetSubsystem<UVDialogueManager>()`.
- Blueprint owns zero state — all choice filtering, tone detection, and node advancement logic lives in C++.

## Delegate ↔ BIE Mapping
| VDialogueManager delegate | VDialogueWidget handler | BIE fired |
|---|---|---|
| `OnDialogueStarted` | `HandleOnDialogueStarted` | `OnDialogueOpened` |
| `OnNodeDisplayed` | `HandleOnNodeDisplayed` | `OnNodeDisplayed` |
| `OnDialogueEnded` | `HandleOnDialogueEnded` | `OnDialogueEnded` |

## References
- **Wiring guide:** `docs/blueprint-wiring-guide.md` (Dialogue section)

---
**Last Updated:** 2026-04-28
