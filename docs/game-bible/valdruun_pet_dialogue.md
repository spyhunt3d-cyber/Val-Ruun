# Val'Ruun — Pet Companion Unlock Dialogue
## Scripts + Dialogue Data Asset Specification

**Uses:** Phase 13 dialogue system (VDialogueData, VDialogueNode, VDialogueManager)
**Feeds into:** docs/game-bible/valdruun_dialogue_scripts.md (append at end)
**Triggers:** Pet unlock moments — Kenai (Maren) and Diesel (Vethkarr)

---

## VOICE DIRECTION — PET UNLOCK SCENES

These scenes are short. One to three lines maximum. No player choices.
The companions do not editorialize — they observe and respond.
The tone is not wonder or cuteness. It is people who have been fighting a war
noticing that something decided to follow them. That is different.

Kenai chose. Diesel was already there. The dialogue reflects which happened.

---

---

## SCENE: KENAI UNLOCK — Maren Ruins, Kelp Forest Outskirts

### Setting
Flooded ruin passage. Bioluminescent blue-green light from the walls and floor.
No enemies. No NPCs. The player has been walking in silence.

The bioluminescence flickers once.
Three amber points appear in the dark ahead — two eyes, one tail-tip.
Kenai pads forward, sits, and blinks once at the protagonist.
She begins following.

One beat of silence — about two seconds — then the companion reacts.
Dialogue box appears. No player choice. Linear advance.

### Important note on trigger timing
The dialogue fires AFTER Kenai's `OnPetInitialized()` Blueprint event completes
and her following state is confirmed. Not during her approach.
The companion has already seen it happen.

---

### Dialogue — Kenai Unlock

The active party determines which companion speaks.
Only one companion speaks per unlock (whoever is in ActiveParty[0]).
If ActiveParty[1] also has a companion, they get a follow-up line.
If the party is solo (no companions yet), the scene plays with no dialogue — just Kenai.

Use `RequiredFlag` on dialogue nodes to gate per-companion lines.
Flag key: companion recruit flag, e.g. `"Companion_Keth_Recruited"`.

---

#### If Keth is in party (most likely — she joins in Prologue)

```
DIALOGUE_ID: DLG_KenaiUnlock_Keth

NODE_01
Speaker: Keth
Expression: curious
Text: "...Huh. Three tails."
[beat — she watches Kenai settle into position behind the protagonist]
Text continued: "Is she following us now? She looks like she's following us."

NODE_02
Speaker: Keth
Expression: neutral
Text: "I'm not going to question it. We've found worse things in ruins."
[auto-advance, no player choice]

[End dialogue]
```

If Voss is also in party (ActiveParty[1]):
```
NODE_03
Speaker: Voss
Expression: neutral
Text: "Don't feed her."

NODE_04
Speaker: Keth
Expression: amused
Text: "I wasn't going to — "

NODE_05
Speaker: Voss
Expression: neutral
Text: "You were thinking about it."

[End dialogue. Keth approval flag: no change. Voss approval: no change.]
```

---

#### If Voss is in party (ActiveParty[0]) without Keth

```
DIALOGUE_ID: DLG_KenaiUnlock_Voss

NODE_01
Speaker: Voss
Expression: neutral
Text: "Three tails. That's a Nekomata."
[beat]

NODE_02
Speaker: Voss
Expression: neutral
Text: "In Durmghal Deep — seventh ring — we found carvings of them. The Vethrans considered them indicators of resonance-active sites."
[beat]
Text continued: "This is a resonance-active site."

NODE_03
Speaker: Voss
Expression: neutral
Text: "I suppose she has good taste."

[End dialogue]
```

---

#### If Seriva is in party

```
DIALOGUE_ID: DLG_KenaiUnlock_Seriva

NODE_01
Speaker: Seriva
Expression: wary
Text: "That is a three-tailed cat."

NODE_02
Speaker: Seriva
Expression: wary
Text: "That is not a normal cat."

NODE_03
Speaker: Seriva
Expression: neutral
Text: "...All right. Noted. Moving on."

[End dialogue]
```

---

#### If Davan is in party

```
DIALOGUE_ID: DLG_KenaiUnlock_Davan

NODE_01
Speaker: Davan
Expression: observant
Text: "She chose you."
[beat]

NODE_02
Speaker: Davan
Expression: neutral
Text: "In Noxvael tradition, when a spirit creature attaches to a person, it means the person is carrying something unresolved. Something between who they are and who they need to be."
[beat]

NODE_03
Speaker: Davan
Expression: neutral
Text: "Given everything — that tracks."

[End dialogue]
```

---

#### If Essa is in party

```
DIALOGUE_ID: DLG_KenaiUnlock_Essa

NODE_01
Speaker: Essa
Expression: delighted
Text: "Oh — oh she is beautiful."
[beat]

NODE_02
Speaker: Essa
Expression: curious
Text: "Three tails. You don't see that outside of old Aethori bestiaries. How long has she been in these ruins, do you think?"
[player cannot answer — auto-advance]

NODE_03
Speaker: Essa
Expression: neutral
Text: "Long enough to decide the ruins aren't interesting anymore. Smart."

[End dialogue]
```

---

#### If Sylara is in party

```
DIALOGUE_ID: DLG_KenaiUnlock_Sylara

NODE_01
Speaker: Sylara
Expression: calm
Text: "Don't look directly at her yet. Let her settle."
[beat — two seconds of no text]

NODE_02
Speaker: Sylara
Expression: calm
Text: "She's been in this place for a very long time. Something about you convinced her to leave it."
[beat]

NODE_03
Speaker: Sylara
Expression: calm
Text: "She'll tell you what that was eventually. In her own way."

[End dialogue]
```

---

#### If Talvara is in party

```
DIALOGUE_ID: DLG_KenaiUnlock_Talvara

NODE_01
Speaker: Talvara
Expression: neutral
Text: "Three tails. She's old — the tails split with age."
[beat]

NODE_02
Speaker: Talvara
Expression: dry
Text: "In Korratheum we had a saying: if a spirit animal crosses your path going the same direction, let it. If it crosses your path going the other direction — "
[beat]

NODE_03
Speaker: Talvara
Expression: dry
Text: "She's going our direction. So."

[End dialogue]
```

---

#### If Cassin is in party

```
DIALOGUE_ID: DLG_KenaiUnlock_Cassin

NODE_01
Speaker: Cassin
Expression: analyzing
Text: "Nekomata. Three-tailed variant. Older folklore than most of the ruins in this region."
[beat]

NODE_02
Speaker: Cassin
Expression: neutral
Text: "In Noxvael records they're described as drawn to unfinished things. People, places, processes."
[beat]

NODE_03
Speaker: Cassin
Expression: dry
Text: "I won't pretend I don't find that apt."

[End dialogue]
```

---

#### Fallback — solo protagonist, no companions

```
No dialogue fires. No dialogue box.
Kenai approaches. Blinks. Follows.
The silence is the scene.
```

---

### Optional: Maren Elder NPC Line (Tidegate or Thymerel city)

This triggers if the player visits the elder NPC after Kenai is in the party.
Flag gate: `"Pet_Kenai_Unlocked" == 1` and `"Kenai_MarenElder_Seen" == 0`.
Sets flag `"Kenai_MarenElder_Seen" = 1` on node display.

```
DIALOGUE_ID: DLG_KenaiElder_Maren

NODE_01
Speaker: MarenElder  [SpeakerID: "MarenElder_Thymerel"]
Expression: uneasy
Text: "You have the Maren-Cat with you."
[beat]

NODE_02
Speaker: MarenElder
Expression: uneasy
Text: "She has been in the outer ruins since before my grandmother was born. She does not follow people."
[beat]

NODE_03
Speaker: MarenElder
Expression: uneasy
Text: "She has not left the ruins in living memory. Whatever you are — I mean that as a question, not an accusation — whatever you are, something about it convinced her."
[beat]

NODE_04
Speaker: MarenElder
Expression: resigned
Text: "We considered her a guardian of sorts. I suppose she has decided you need one more than we do."
[beat — no player choice]
Text continued: "Try not to lose her."

[End dialogue. Flag: "Kenai_MarenElder_Seen" = 1 on display of NODE_01]
```

---

---

## SCENE: DIESEL UNLOCK — Vethkarr, Rimvael Ascendancy

### Setting
Chapter 6. The Frozen Record.
Archon Valdris is defeated. The reward screen has been dismissed.
The Frozen Sovereign has revealed Vethran history. The Cascade mechanism is found.

The player stands in the aftermath — inside Vethkarr's carved glacier halls
or at the entrance to the exterior ice shelf where the Archon fight concluded.
Vethkarr: 8000K ice-blue lighting, aurora borealis particles overhead (night),
blizzard particles on the exterior.

Beat of quiet — the weight of what was just learned is still settling.

Then — from the far edge of the screen, out of the blizzard dark — Diesel.
Black and white. Spectral white markings faintly lit against the ice-blue.
She does not approach dramatically. She simply walks to a position slightly
behind and left of the protagonist and stops.

She was already here. She has been here. She is not arriving — she is joining.

Same timing rule as Kenai: dialogue fires after `OnPetInitialized()` confirms.

---

### Dialogue — Diesel Unlock

Same conditional structure as Kenai — companion in ActiveParty[0] speaks first.
By Chapter 6, all 8 companions are potentially recruited. Any two may be active.

The tone here is different from Kenai. Kenai was wonder — or at least adjustment.
Diesel is recognition. They have all just survived something enormous. A dog
appearing out of the Vethkarr dark is, relatively speaking, a manageable development.

---

#### If Keth is in party

```
DIALOGUE_ID: DLG_DieselUnlock_Keth

NODE_01
Speaker: Keth
Expression: tired_amused
Text: "Is that a dog."

NODE_02
Speaker: Keth
Expression: tired_amused
Text: "After all of that — Vethran history, an Archon, the Cascade thing — there is a dog."
[beat]

NODE_03
Speaker: Keth
Expression: neutral
Text: "Okay. Yeah. Sure. Hi."

[End dialogue]
```

If Voss is also in party:
```
NODE_04
Speaker: Voss
Expression: neutral
Text: "Black and white. Barghest coloring."

NODE_05
Speaker: Keth
Expression: blank
Text: "Is that supposed to mean something."

NODE_06
Speaker: Voss
Expression: neutral
Text: "It means she's been here a long time. Possibly longer than the city."
[beat]

NODE_07
Speaker: Voss
Expression: gruff approval
Text: "Good instinct. Extreme cold repels the Nullrift. Smart place to wait."

[End dialogue]
```

---

#### If Voss is in party (ActiveParty[0]) without Keth

```
DIALOGUE_ID: DLG_DieselUnlock_Voss

NODE_01
Speaker: Voss
Expression: neutral
Text: "Barghest."
[beat]

NODE_02
Speaker: Voss
Expression: neutral
Text: "English folklore — before Val'Ruun was named — described them as appearing after great events. Omens of destiny that had already been decided."
[beat]

NODE_03
Speaker: Voss
Expression: dry
Text: "We did just find the Cascade mechanism. I suppose that qualifies."

[End dialogue]
```

---

#### If Davan is in party

```
DIALOGUE_ID: DLG_DieselUnlock_Davan

NODE_01
Speaker: Davan
Expression: steady
Text: "She was already here."
[beat]

NODE_02
Speaker: Davan
Expression: steady
Text: "She didn't come to find you. She was waiting."
[beat]

NODE_03
Speaker: Davan
Expression: quiet weight
Text: "In Noxvael there's a word — voreth. Roughly: 'the thing that stays at the edge of a fire until it's needed.' She's voreth."
[beat]

NODE_04
Speaker: Davan
Expression: steady
Text: "Whatever comes next — she thinks you'll need her for it."

[End dialogue]
```

---

#### If Seriva is in party

```
DIALOGUE_ID: DLG_DieselUnlock_Seriva

NODE_01
Speaker: Seriva
Expression: flat
Text: "That is a very large dog."

NODE_02
Speaker: Seriva
Expression: flat
Text: "She is not afraid of us."

NODE_03
Speaker: Seriva
Expression: flat
Text: "She is also not afraid of the cold or the aftermath of an Archon fight."
[beat]

NODE_04
Speaker: Seriva
Expression: reluctant approval
Text: "...Operationally speaking, that's a good profile."

[End dialogue]
```

---

#### If Essa is in party

```
DIALOGUE_ID: DLG_DieselUnlock_Essa

NODE_01
Speaker: Essa
Expression: tired_grin
Text: "A Barghest. In Vethkarr. After an Archon."
[beat]

NODE_02
Speaker: Essa
Expression: tired_grin
Text: "I once spent four months looking for evidence that sky creatures were drawn to Resonance-active sites. I wrote a paper. Nobody read it."
[beat]

NODE_03
Speaker: Essa
Expression: tired_grin
Text: "This would have been a better citation."

[End dialogue]
```

---

#### If Sylara is in party

```
DIALOGUE_ID: DLG_DieselUnlock_Sylara

NODE_01
Speaker: Sylara
Expression: calm
Text: "She's not Nullrift-touched. Look at the markings — they're clean."
[beat]

NODE_02
Speaker: Sylara
Expression: calm
Text: "She's been surviving in this cold for a very long time without being corrupted. That means she's either very old or she has something in her that the Nullrift can't reach."
[beat]

NODE_03
Speaker: Sylara
Expression: calm
Text: "Either way — she chose to come with us now. After everything we just learned."
[beat]
Text continued: "That means something."

[End dialogue]
```

---

#### If Talvara is in party

```
DIALOGUE_ID: DLG_DieselUnlock_Talvara

NODE_01
Speaker: Talvara
Expression: dry
Text: "In Embral, a black dog appearing after a battle means the fight mattered."
[beat]

NODE_02
Speaker: Talvara
Expression: dry
Text: "A white-marked one means the outcome is still being decided."
[beat]

NODE_03
Speaker: Talvara
Expression: bone-dry
Text: "Given that we just found a Vethran superweapon and have no idea what to do with it — I'll take that as accurate reporting."

[End dialogue]
```

---

#### If Cassin is in party

```
DIALOGUE_ID: DLG_DieselUnlock_Cassin

NODE_01
Speaker: Cassin
Expression: analyzing
Text: "Barghest. The coloring is consistent with the older English-origin accounts — before they got mythologized into pure omen-creatures."
[beat]

NODE_02
Speaker: Cassin
Expression: neutral
Text: "The cold here would have kept the Nullrift out. Viable long-term habitat for something with spectral properties."
[beat]

NODE_03
Speaker: Cassin
Expression: dry
Text: "She's been here a long time. She's been watching things happen. And now she's decided to watch things happen from closer proximity."
[beat]

NODE_04
Speaker: Cassin
Expression: wry
Text: "I don't blame her. The view has been getting more interesting."

[End dialogue]
```

---

#### Fallback — solo protagonist

```
No dialogue. Diesel walks out of the blizzard. Stops. Stays.
The aurora shifts overhead. Her white markings catch the ice-blue light.
The silence after an Archon fight is its own kind of weight.
She is already part of it.
```

---

---

## TECHNICAL SPECIFICATION — Dialogue Data Assets

### Asset naming convention

```
DLG_KenaiUnlock_[CompanionID]     — per-companion Kenai react
DLG_DieselUnlock_[CompanionID]    — per-companion Diesel react
DLG_KenaiElder_Maren              — optional Maren elder line
```

### Node ID format

```
[DialogueID]_N[number]
e.g.: DLG_KenaiUnlock_Keth_N01
```

### Speaker IDs used (must match UVSpeakerDisplayData assets)

```
"Keth"       — existing companion speaker data
"Voss"       — existing companion speaker data
"Seriva"     — existing companion speaker data
"Davan"      — existing companion speaker data
"Essa"       — existing companion speaker data
"Sylara"     — existing companion speaker data
"Talvara"    — existing companion speaker data
"Cassin"     — existing companion speaker data
"MarenElder_Thymerel"  — NEW speaker data asset needed (see below)
```

### New speaker data asset needed

One new UVSpeakerDisplayData asset for the Maren elder NPC:
```
SpeakerID:        "MarenElder_Thymerel"
DisplayName:      "Elder of the Tidal Court"
bIsProtagonist:   false
PortraitStyle:    EVPortraitStyle::Maren
RaceElement:      Water
VoiceID:          "MarenElder_01"  (placeholder until VO cast)
Portraits:        neutral, uneasy, resigned
```

### Dialogue node structure (per Phase 13 spec)

Each node uses FVDialogueNode:
```
NodeID:               DLG_KenaiUnlock_Keth_N01
SpeakerID:            "Keth"
DialogueText:         "...Huh. Three tails."
VoiceAsset:           null (placeholder until VO recorded)
Expression:           "curious"
NextNodeID:           DLG_KenaiUnlock_Keth_N02   (or NAME_None to end)
Choices:              empty (all pet dialogue is linear — no player choices)
DisplaySetsFlagName:  NAME_None (except Maren elder — sets "Kenai_MarenElder_Seen")
```

All pet unlock dialogues use NO player choices.
They are fully linear. VDialogueManager handles auto-advance after each node.

### Flag gates for companion selection

The trigger system fires the correct DLG_ asset based on who is in the active party.
This logic lives in the Level Blueprint or a dedicated unlock handler function.

```
Pseudo-logic for Kenai unlock trigger:
  if (CompanionManager->IsCompanionActive("Keth"))   → StartDialogue("DLG_KenaiUnlock_Keth")
  else if (CompanionManager->IsCompanionActive("Voss"))   → StartDialogue("DLG_KenaiUnlock_Voss")
  else if (CompanionManager->IsCompanionActive("Seriva")) → StartDialogue("DLG_KenaiUnlock_Seriva")
  else if (CompanionManager->IsCompanionActive("Davan"))  → StartDialogue("DLG_KenaiUnlock_Davan")
  else if (CompanionManager->IsCompanionActive("Essa"))   → StartDialogue("DLG_KenaiUnlock_Essa")
  else if (CompanionManager->IsCompanionActive("Sylara")) → StartDialogue("DLG_KenaiUnlock_Sylara")
  else if (CompanionManager->IsCompanionActive("Talvara"))→ StartDialogue("DLG_KenaiUnlock_Talvara")
  else if (CompanionManager->IsCompanionActive("Cassin")) → StartDialogue("DLG_KenaiUnlock_Cassin")
  else → [no dialogue — solo]

  Note: If BOTH companions are in party, the DLG_ asset for ActiveParty[0] handles
  the follow-up line from ActiveParty[1] within its own node chain.
  Only Keth+Voss has a scripted two-companion exchange in this spec.
  Others end after the first companion's lines. Expand as needed.
```

Same pseudo-logic applies for Diesel unlock with DLG_DieselUnlock_ prefix.

### Two-companion exchanges

Only the Keth+Voss pair has scripted exchanges for both pet unlocks.
For all other party combinations, only ActiveParty[0] speaks.

To add more two-companion exchanges in future: add nodes to the existing
DLG_ asset with the second companion's SpeakerID. The single DLG_ asset
per unlock can contain lines from multiple speakers — no new asset needed.

### Trigger timing

Both unlock dialogues fire from the VPetFollowerSubsystem::UnlockPet flow:
```
After: PetFollowerSubsystem->SetPetActive(PetID, true) confirms actor spawned
After: AVPetCompanionActor::OnPetInitialized() BlueprintImplementableEvent fires
Then:  Level Blueprint or unlock handler evaluates party and calls
       VDialogueManager->StartDialogue(SelectedDialogueID)
```

Do not fire dialogue during the pet's approach animation.
Wait until the pet is in Following state (CurrentState == EVPetState::Following).

---

## WHAT TO ADD TO THE CLAUDE CODE PROMPT

Append this section to `CLAUDE_CODE_PROMPT_Phase15.md` under a new heading:

---

### DIALOGUE SYSTEM INTEGRATION — Phase 15 + Phase 13

The pet unlock moments trigger companion reaction dialogue using the existing
Phase 13 dialogue system (VDialogueManager, VDialogueData, VDialogueNode).

**Claude Code does NOT write the dialogue data assets.**
Those are editor assets (UVDialogueData, UVSpeakerDisplayData) filled by Brenden
using the scripts in `docs/game-bible/valdruun_pet_dialogue.md`.

**Claude Code DOES write:**

1. A helper function on UVPetFollowerSubsystem that fires after a pet is activated:

```cpp
// In VPetFollowerSubsystem.h — add declaration:

// Fires the correct companion reaction dialogue for this pet's unlock moment.
// Called internally after SetPetActive confirms the actor is in Following state.
// DialogueManager selects the correct DLG_ asset based on active party composition.
// PetID: "Kenai" or "Diesel"
UFUNCTION(BlueprintCallable, Category = "Pets|Dialogue")
void TriggerUnlockDialogue(FName PetID);
```

```cpp
// In VPetFollowerSubsystem.cpp — implementation:

void UVPetFollowerSubsystem::TriggerUnlockDialogue(FName PetID)
{
    // Get the dialogue manager — it handles all dialogue routing.
    UVDialogueManager* DialogueManager = GetGameInstance()->GetSubsystem<UVDialogueManager>();
    if (!DialogueManager)
    {
        UE_LOG(LogTemp, Warning, TEXT("PetFollowerSubsystem: TriggerUnlockDialogue failed — VDialogueManager not found."));
        return;
    }

    // Get companion manager to determine who is in the active party.
    UVCompanionManager* CompanionManager = GetGameInstance()->GetSubsystem<UVCompanionManager>();
    if (!CompanionManager)
    {
        UE_LOG(LogTemp, Warning, TEXT("PetFollowerSubsystem: TriggerUnlockDialogue failed — VCompanionManager not found."));
        return;
    }

    // Build the dialogue ID prefix for this pet.
    // Format: DLG_KenaiUnlock_ or DLG_DieselUnlock_
    FString Prefix = FString::Printf(TEXT("DLG_%sUnlock_"), *PetID.ToString());

    // Priority order matches companion recruitment order.
    // First companion found in active party wins.
    static const TArray<FName> CompanionPriority = {
        "Keth", "Davan", "Voss", "Seriva", "Essa", "Cassin", "Sylara", "Talvara"
    };

    FName SelectedDialogue = NAME_None;

    for (const FName& CompanionID : CompanionPriority)
    {
        if (CompanionManager->IsCompanionActive(CompanionID))
        {
            SelectedDialogue = FName(*(Prefix + CompanionID.ToString()));
            break;
        }
    }

    // No companions in party — no dialogue fires (solo protagonist, silent scene).
    if (SelectedDialogue == NAME_None)
    {
        UE_LOG(LogTemp, Log, TEXT("PetFollowerSubsystem: No companions active for %s unlock — silent scene."), *PetID.ToString());
        return;
    }

    UE_LOG(LogTemp, Log, TEXT("PetFollowerSubsystem: Starting unlock dialogue %s"), *SelectedDialogue.ToString());
    DialogueManager->StartDialogue(SelectedDialogue);
}
```

2. Call `TriggerUnlockDialogue` from `SetPetActive` after the pet actor
   confirms it is in Following state. Add a short delay (0.8 seconds) via
   `GetWorld()->GetTimerManager().SetTimer(...)` so the dialogue fires
   after the pet's spawn visual settles, not simultaneously with it.

```cpp
// In SetPetActive, after SpawnPetActor confirms the actor is valid:
FTimerHandle DialogueTimerHandle;
FName CapturedPetID = PetID;
GetWorld()->GetTimerManager().SetTimer(
    DialogueTimerHandle,
    [this, CapturedPetID]() { TriggerUnlockDialogue(CapturedPetID); },
    0.8f,   // seconds delay — let the pet settle visually first
    false   // do not loop
);
```

3. Add `IsCompanionActive(FName CompanionID)` to VCompanionManager if it
   does not already exist:

```cpp
// In VCompanionManager.h — add if not present:
UFUNCTION(BlueprintPure, Category = "Companions")
bool IsCompanionActive(FName CompanionID) const;

// In VCompanionManager.cpp:
bool UVCompanionManager::IsCompanionActive(FName CompanionID) const
{
    // Returns true if this companion is currently in the active party (not bench).
    for (const UVCompanionData* Companion : ActiveParty)
    {
        if (Companion && Companion->CompanionID == CompanionID)
        {
            return true;
        }
    }
    return false;
}
```

**Brenden fills in the editor after C++ compiles:**

All UVDialogueData assets — one per companion per pet (16 total + 1 Maren elder).
Scripts are in `docs/game-bible/valdruun_pet_dialogue.md`.
New UVSpeakerDisplayData asset: `MarenElder_Thymerel`.

---

## EDITOR ASSET CHECKLIST — Pet Dialogue

Brenden creates these in the UE5 editor:

Kenai unlock dialogue assets (Content/Dialogue/Pets/Kenai/):
```
DLG_KenaiUnlock_Keth
DLG_KenaiUnlock_Voss
DLG_KenaiUnlock_Seriva
DLG_KenaiUnlock_Davan
DLG_KenaiUnlock_Essa
DLG_KenaiUnlock_Sylara
DLG_KenaiUnlock_Talvara
DLG_KenaiUnlock_Cassin
DLG_KenaiElder_Maren
```

Diesel unlock dialogue assets (Content/Dialogue/Pets/Diesel/):
```
DLG_DieselUnlock_Keth
DLG_DieselUnlock_Voss
DLG_DieselUnlock_Seriva
DLG_DieselUnlock_Davan
DLG_DieselUnlock_Essa
DLG_DieselUnlock_Sylara
DLG_DieselUnlock_Talvara
DLG_DieselUnlock_Cassin
```

New speaker data (Content/Dialogue/Speakers/):
```
SD_MarenElder_Thymerel    (UVSpeakerDisplayData — Maren portrait style, Water element)
```
