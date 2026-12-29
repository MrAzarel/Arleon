// Arleon — карма героя.

#include "KarmaSubsystem.h"
#include "Arleon.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

void UKarmaSubsystem::AddKarma(float Delta, const FString& Reason)
{
	const float Old = Karma;
	Karma = FMath::Clamp(Karma + Delta, -100.f, 100.f);
	if (!FMath::IsNearlyEqual(Old, Karma))
	{
		UE_LOG(LogArleon, Log, TEXT("Карма %+.0f (%s): %.0f"), Karma - Old, *Reason, Karma);
		OnKarmaChanged.Broadcast(Karma, Karma - Old);
	}
}

UKarmaSubsystem* UKarmaSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UKarmaSubsystem>() : nullptr;
}
