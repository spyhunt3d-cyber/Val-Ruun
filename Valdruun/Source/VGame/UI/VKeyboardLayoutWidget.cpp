#include "UI/VKeyboardLayoutWidget.h"

// ─────────────────────────────────────────────────────────────────────────────
// Helper macro for localised text
// ─────────────────────────────────────────────────────────────────────────────

#define KB_TEXT(Key, Value) NSLOCTEXT("VKeyboardLayout", Key, Value)

// ─────────────────────────────────────────────────────────────────────────────
// PopulateLayout
// ─────────────────────────────────────────────────────────────────────────────

void UVKeyboardLayoutWidget::PopulateLayout()
{
    TArray<FVKeyboardBindingDisplay> Bindings;
    Bindings.Reserve(32);

    auto Add = [&](FText Key, FText Action, EVKeybindCategory Cat)
    {
        FVKeyboardBindingDisplay Entry;
        Entry.KeyName           = Key;
        Entry.ActionDescription = Action;
        Entry.Category          = Cat;
        Bindings.Add(Entry);
    };

    // ── Exploration ──────────────────────────────────────────────────────────

    Add(KB_TEXT("W",     "W"),        KB_TEXT("MoveForward", "Move Forward"),          EVKeybindCategory::Exploration);
    Add(KB_TEXT("A",     "A"),        KB_TEXT("MoveLeft",    "Move Left"),              EVKeybindCategory::Exploration);
    Add(KB_TEXT("S",     "S"),        KB_TEXT("MoveBack",    "Move Backward"),          EVKeybindCategory::Exploration);
    Add(KB_TEXT("D",     "D"),        KB_TEXT("MoveRight",   "Move Right"),             EVKeybindCategory::Exploration);
    Add(KB_TEXT("E",     "E"),        KB_TEXT("Interact",    "Interact"),               EVKeybindCategory::Exploration);
    Add(KB_TEXT("Esc",   "Esc"),      KB_TEXT("OpenMenu",    "Open Menu / Pause"),      EVKeybindCategory::Exploration);
    Add(KB_TEXT("I",     "I"),        KB_TEXT("Inventory",   "Open Inventory"),         EVKeybindCategory::Exploration);
    Add(KB_TEXT("M",     "M"),        KB_TEXT("OpenMap",     "Open World Map"),         EVKeybindCategory::Exploration);
    Add(KB_TEXT("K",     "K"),        KB_TEXT("SkillTree",   "Open Skill Tree"),        EVKeybindCategory::Exploration);
    Add(KB_TEXT("Tab",   "Tab"),      KB_TEXT("SwapWeapon",  "Swap Weapon"),            EVKeybindCategory::Exploration);
    Add(KB_TEXT("1",     "1"),        KB_TEXT("Hotbar1",     "Hotbar Slot 1 (Skill)"),  EVKeybindCategory::Exploration);
    Add(KB_TEXT("2",     "2"),        KB_TEXT("Hotbar2",     "Hotbar Slot 2 (Skill)"),  EVKeybindCategory::Exploration);
    Add(KB_TEXT("3",     "3"),        KB_TEXT("Hotbar3",     "Hotbar Slot 3 (Skill)"),  EVKeybindCategory::Exploration);
    Add(KB_TEXT("4",     "4"),        KB_TEXT("Hotbar4",     "Hotbar Slot 4 (Skill)"),  EVKeybindCategory::Exploration);
    Add(KB_TEXT("5",     "5"),        KB_TEXT("Hotbar5",     "Hotbar Slot 5 (Item)"),   EVKeybindCategory::Exploration);
    Add(KB_TEXT("6",     "6"),        KB_TEXT("Hotbar6",     "Hotbar Slot 6 (Item)"),   EVKeybindCategory::Exploration);

    // ── Combat ───────────────────────────────────────────────────────────────

    Add(KB_TEXT("J",          "J"),        KB_TEXT("PrimaryAction",   "Primary Action"),        EVKeybindCategory::Combat);
    Add(KB_TEXT("KCombat",    "K"),        KB_TEXT("ReactionAction",  "Reaction Action"),       EVKeybindCategory::Combat);
    Add(KB_TEXT("L",          "L"),        KB_TEXT("QuickAction",     "Quick Action"),           EVKeybindCategory::Combat);
    Add(KB_TEXT("Space",      "Space"),    KB_TEXT("TriggerBurst",    "Trigger Burst Phase"),    EVKeybindCategory::Combat);
    Add(KB_TEXT("WCombat",    "W"),        KB_TEXT("SwitchRowForward","Switch Row Forward"),     EVKeybindCategory::Combat);
    Add(KB_TEXT("SCombat",    "S"),        KB_TEXT("SwitchRowBack",   "Switch Row Back"),        EVKeybindCategory::Combat);
    Add(KB_TEXT("TabCombat",  "Tab"),      KB_TEXT("TargetLock",      "Target Lock / Cycle"),    EVKeybindCategory::Combat);
    Add(KB_TEXT("Enter",      "Enter"),    KB_TEXT("ConfirmCombat",   "Confirm Selection"),      EVKeybindCategory::Combat);
    Add(KB_TEXT("Backspace",  "Backspace"),KB_TEXT("CancelCombat",    "Cancel Selection"),       EVKeybindCategory::Combat);
    Add(KB_TEXT("1C",  "1"),              KB_TEXT("CombatHotbar1",   "Hotbar Slot 1 (Skill)"),  EVKeybindCategory::Combat);
    Add(KB_TEXT("2C",  "2"),              KB_TEXT("CombatHotbar2",   "Hotbar Slot 2 (Skill)"),  EVKeybindCategory::Combat);
    Add(KB_TEXT("3C",  "3"),              KB_TEXT("CombatHotbar3",   "Hotbar Slot 3 (Skill)"),  EVKeybindCategory::Combat);
    Add(KB_TEXT("4C",  "4"),              KB_TEXT("CombatHotbar4",   "Hotbar Slot 4 (Skill)"),  EVKeybindCategory::Combat);
    Add(KB_TEXT("5C",  "5"),              KB_TEXT("CombatHotbar5",   "Hotbar Slot 5 (Item)"),   EVKeybindCategory::Combat);
    Add(KB_TEXT("6C",  "6"),              KB_TEXT("CombatHotbar6",   "Hotbar Slot 6 (Item)"),   EVKeybindCategory::Combat);

    // ── Menu ─────────────────────────────────────────────────────────────────

    Add(KB_TEXT("UpArrow",     "↑ / W"),    KB_TEXT("NavUp",       "Navigate Up"),          EVKeybindCategory::Menu);
    Add(KB_TEXT("DownArrow",   "↓ / S"),    KB_TEXT("NavDown",     "Navigate Down"),        EVKeybindCategory::Menu);
    Add(KB_TEXT("LeftArrow",   "← / A"),    KB_TEXT("NavLeft",     "Navigate Left"),        EVKeybindCategory::Menu);
    Add(KB_TEXT("RightArrow",  "→ / D"),    KB_TEXT("NavRight",    "Navigate Right"),       EVKeybindCategory::Menu);
    Add(KB_TEXT("EnterMenu",   "Enter"),    KB_TEXT("ConfirmMenu", "Confirm"),              EVKeybindCategory::Menu);
    Add(KB_TEXT("EscMenu",     "Esc / Backspace"), KB_TEXT("CancelMenu", "Cancel / Close"), EVKeybindCategory::Menu);
    Add(KB_TEXT("Q",           "Q"),        KB_TEXT("TabLeft",     "Tab Left"),             EVKeybindCategory::Menu);
    Add(KB_TEXT("EMenu",       "E"),        KB_TEXT("TabRight",    "Tab Right"),            EVKeybindCategory::Menu);

    OnLayoutReady(Bindings);
}

#undef KB_TEXT
