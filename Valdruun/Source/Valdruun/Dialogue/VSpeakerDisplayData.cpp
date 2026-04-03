#include "VSpeakerDisplayData.h"
#include "Logging/LogMacros.h"

DEFINE_LOG_CATEGORY_STATIC(LogSpeakerData, Log, All);

// The fallback expression key, used when a requested expression is not in PortraitTextures.
// Matches the GDD portrait spec (§ 11.4): every speaker must have at least "neutral".
static const FName NeutralExpressionKey = FName("neutral");


UTexture2D* UVSpeakerDisplayData::GetPortraitTexture(FName Expression) const
{
    // Attempt to find the exact expression first.
    if (const TObjectPtr<UTexture2D>* Found = PortraitTextures.Find(Expression))
    {
        if (*Found)
        {
            return *Found;
        }
    }

    // Expression key missing  -  fall back to "neutral" before giving up.
    if (Expression != NeutralExpressionKey)
    {
        if (const TObjectPtr<UTexture2D>* Neutral = PortraitTextures.Find(NeutralExpressionKey))
        {
            if (*Neutral)
            {
                return *Neutral;
            }
        }

        UE_LOG(LogSpeakerData, Warning,
            TEXT("UVSpeakerDisplayData '%s': Expression '%s' not found, and 'neutral' fallback is also missing."),
            *SpeakerID.ToString(), *Expression.ToString());
    }
    else
    {
        // The caller explicitly asked for "neutral" and it's missing  -  bigger problem.
        UE_LOG(LogSpeakerData, Error,
            TEXT("UVSpeakerDisplayData '%s': 'neutral' portrait texture is not set. Every speaker must have a neutral portrait."),
            *SpeakerID.ToString());
    }

    return nullptr;
}
