#include "VClassBase.h"
#include "VGameConstants.h"


// =============================================================================
// STAT GROWTH  -  APPLYING GROWTH ON LEVEL UP
// =============================================================================

void UVClassBase::ApplyStatGrowth(FVCharacterStats& InOutStats) const
{
	// Compute the flat per-level increase for every stat using the class's
	// growth profile. Each grade maps to a constant in VGameConstants.h.

	// HP  -  uses the HP growth table (larger increments, base ~100)
	const float HPGain = GetStatGrowthForGrade(StatGrowthProfile.HP, /*bIsHP=*/true, /*bIsMP=*/false);

	// MP  -  uses the MP growth table
	const float MPGain = GetStatGrowthForGrade(StatGrowthProfile.MP, /*bIsHP=*/false, /*bIsMP=*/true);

	// The five combat stats all use the standard "combat" growth table.
	const float ATKGain = GetStatGrowthForGrade(StatGrowthProfile.ATK, false, false);
	const float DEFGain = GetStatGrowthForGrade(StatGrowthProfile.DEF, false, false);
	const float SPDGain = GetStatGrowthForGrade(StatGrowthProfile.SPD, false, false);
	const float MAGGain = GetStatGrowthForGrade(StatGrowthProfile.MAG, false, false);
	const float RESGain = GetStatGrowthForGrade(StatGrowthProfile.RES, false, false);

	// Apply MaxHP growth and also increase CurrentHP by the same amount  - 
	// gaining a level fully refills the HP increase, which feels satisfying.
	InOutStats.MaxHP    += HPGain;
	InOutStats.CurrentHP = FMath::Min(InOutStats.CurrentHP + HPGain, InOutStats.MaxHP);

	// Same treatment for MaxMP / CurrentMP.
	InOutStats.MaxMP    += MPGain;
	InOutStats.CurrentMP = FMath::Min(InOutStats.CurrentMP + MPGain, InOutStats.MaxMP);

	// Combat stats  -  added directly to the base values.
	// GetStatWithModifiers() multiplies on top of these later.
	InOutStats.ATK += ATKGain;
	InOutStats.DEF += DEFGain;
	InOutStats.SPD += SPDGain;
	InOutStats.MAG += MAGGain;
	InOutStats.RES += RESGain;

	UE_LOG(LogTemp, Verbose,
		TEXT("UVClassBase::ApplyStatGrowth [%s]: "
		     "HP+%.0f MP+%.0f ATK+%.0f DEF+%.0f SPD+%.0f MAG+%.0f RES+%.0f"),
		*ClassDisplayName.ToString(),
		HPGain, MPGain, ATKGain, DEFGain, SPDGain, MAGGain, RESGain);
}


// =============================================================================
// STAT GROWTH  -  GRADE TO VALUE LOOKUP
// =============================================================================

float UVClassBase::GetStatGrowthForGrade(EVStatGrowthGrade Grade, bool bIsHP, bool bIsMP)
{
	// HP and MP use separate lookup tables because their base values are much
	// larger than the combat stats (MaxHP ~100–1000 vs ATK ~10–100).
	// All constants are in VGameConstants.h  -  no magic numbers here.

	if (bIsHP)
	{
		switch (Grade)
		{
		case EVStatGrowthGrade::S: return ValdruunConstants::StatGrowth_HP_S;   // +40
		case EVStatGrowthGrade::A: return ValdruunConstants::StatGrowth_HP_A;   // +30
		case EVStatGrowthGrade::B: return ValdruunConstants::StatGrowth_HP_B;   // +22
		case EVStatGrowthGrade::C: return ValdruunConstants::StatGrowth_HP_C;   // +15
		case EVStatGrowthGrade::D: return ValdruunConstants::StatGrowth_HP_D;   // +8
		default:
			UE_LOG(LogTemp, Error,
				TEXT("UVClassBase::GetStatGrowthForGrade  -  unrecognized HP grade. Returning 0."));
			return 0.0f;
		}
	}

	if (bIsMP)
	{
		switch (Grade)
		{
		case EVStatGrowthGrade::S: return ValdruunConstants::StatGrowth_MP_S;   // +20
		case EVStatGrowthGrade::A: return ValdruunConstants::StatGrowth_MP_A;   // +15
		case EVStatGrowthGrade::B: return ValdruunConstants::StatGrowth_MP_B;   // +10
		case EVStatGrowthGrade::C: return ValdruunConstants::StatGrowth_MP_C;   // +7
		case EVStatGrowthGrade::D: return ValdruunConstants::StatGrowth_MP_D;   // +3
		default:
			UE_LOG(LogTemp, Error,
				TEXT("UVClassBase::GetStatGrowthForGrade  -  unrecognized MP grade. Returning 0."));
			return 0.0f;
		}
	}

	// All other stats (ATK, DEF, SPD, MAG, RES) use the combat stat table.
	switch (Grade)
	{
	case EVStatGrowthGrade::S: return ValdruunConstants::StatGrowth_Combat_S;   // +8
	case EVStatGrowthGrade::A: return ValdruunConstants::StatGrowth_Combat_A;   // +6
	case EVStatGrowthGrade::B: return ValdruunConstants::StatGrowth_Combat_B;   // +4
	case EVStatGrowthGrade::C: return ValdruunConstants::StatGrowth_Combat_C;   // +3
	case EVStatGrowthGrade::D: return ValdruunConstants::StatGrowth_Combat_D;   // +1
	default:
		UE_LOG(LogTemp, Error,
			TEXT("UVClassBase::GetStatGrowthForGrade  -  unrecognized combat stat grade. Returning 0."));
		return 0.0f;
	}
}


// =============================================================================
// SKILL TREE QUERIES
// =============================================================================

UVSkillNode* UVClassBase::GetNodeByID(FName NodeID) const
{
	// Linear search through the 8 nodes  -  small enough that a TMap would be overkill.
	for (const TObjectPtr<UVSkillNode>& Node : Nodes)
	{
		if (Node && Node->NodeID == NodeID)
		{
			return Node.Get();
		}
	}

	// Not found  -  caller should handle nullptr gracefully.
	return nullptr;
}

int32 UVClassBase::GetTotalTreeSPCost() const
{
	int32 Total = 0;

	for (const TObjectPtr<UVSkillNode>& Node : Nodes)
	{
		if (Node)
		{
			Total += Node->SPCost;
		}
	}

	return Total;
}

bool UVClassBase::ValidateNodeSetup() const
{
	// We expect exactly 8 nodes per class tree (GDD § 5.3).
	// Fewer is a configuration error; more is also wrong.
	constexpr int32 ExpectedNodeCount = 8;

	bool bValid = true;

	if (Nodes.Num() != ExpectedNodeCount)
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVClassBase [%s]: ValidateNodeSetup  -  Nodes array has %d entries, expected %d. "
			     "Assign exactly 8 UVSkillNode DataAssets in the editor."),
			*ClassDisplayName.ToString(), Nodes.Num(), ExpectedNodeCount);
		bValid = false;
	}

	// Check for null entries and duplicate NodeIDs.
	TSet<FName> SeenIDs;
	bool bHasSignature = false;
	bool bHasForbidden = false;

	for (int32 i = 0; i < Nodes.Num(); ++i)
	{
		const UVSkillNode* Node = Nodes[i].Get();

		if (!Node)
		{
			UE_LOG(LogTemp, Error,
				TEXT("UVClassBase [%s]: ValidateNodeSetup  -  Nodes[%d] is null. "
				     "Assign a UVSkillNode DataAsset."),
				*ClassDisplayName.ToString(), i);
			bValid = false;
			continue;
		}

		// Duplicate NodeID check  -  IDs must be globally unique.
		if (SeenIDs.Contains(Node->NodeID))
		{
			UE_LOG(LogTemp, Error,
				TEXT("UVClassBase [%s]: ValidateNodeSetup  -  Duplicate NodeID '%s' at Nodes[%d]. "
				     "Every NodeID must be unique across all skill nodes."),
				*ClassDisplayName.ToString(), *Node->NodeID.ToString(), i);
			bValid = false;
		}
		SeenIDs.Add(Node->NodeID);

		// Track whether we have one Signature and one Forbidden node.
		if (Node->NodeType == EVSkillNodeType::Signature) bHasSignature = true;
		if (Node->NodeType == EVSkillNodeType::Forbidden)  bHasForbidden = true;

		// Signature nodes must have MinLevel >= SignatureSkillMinLevel (16).
		if (Node->NodeType == EVSkillNodeType::Signature
		    && Node->MinLevel < ValdruunConstants::SignatureSkillMinLevel)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("UVClassBase [%s]: ValidateNodeSetup  -  Signature node '%s' has MinLevel %d, "
				     "but Signature skills require MinLevel >= %d. "
				     "GetEffectiveMinLevel() will enforce the correct minimum at runtime."),
				*ClassDisplayName.ToString(),
				*Node->NodeID.ToString(),
				Node->MinLevel,
				ValdruunConstants::SignatureSkillMinLevel);
		}

		// Forbidden nodes must have MinLevel >= ForbiddenTechniqueMinLevel (25).
		if (Node->NodeType == EVSkillNodeType::Forbidden
		    && Node->MinLevel < ValdruunConstants::ForbiddenTechniqueMinLevel)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("UVClassBase [%s]: ValidateNodeSetup  -  Forbidden node '%s' has MinLevel %d, "
				     "but Forbidden Techniques require MinLevel >= %d. "
				     "GetEffectiveMinLevel() will enforce the correct minimum at runtime."),
				*ClassDisplayName.ToString(),
				*Node->NodeID.ToString(),
				Node->MinLevel,
				ValdruunConstants::ForbiddenTechniqueMinLevel);
		}
	}

	if (!bHasSignature)
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVClassBase [%s]: ValidateNodeSetup  -  No Signature node found. "
			     "Each class must have exactly one Tier 4 Signature skill."),
			*ClassDisplayName.ToString());
		bValid = false;
	}

	if (!bHasForbidden)
	{
		UE_LOG(LogTemp, Error,
			TEXT("UVClassBase [%s]: ValidateNodeSetup  -  No Forbidden node found. "
			     "Each class must have exactly one Tier 5 Forbidden Technique."),
			*ClassDisplayName.ToString());
		bValid = false;
	}

	if (bValid)
	{
		UE_LOG(LogTemp, Log,
			TEXT("UVClassBase [%s]: ValidateNodeSetup passed. Total SP cost: %d."),
			*ClassDisplayName.ToString(), GetTotalTreeSPCost());
	}

	return bValid;
}
