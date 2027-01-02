// Arleon — камера героя: близко из-за плеча, в бою дальше.

#include "CombatCameraComponent.h"

#include "GameFramework/Actor.h"
#include "GameFramework/SpringArmComponent.h"
#include "Misc/App.h"

UCombatCameraComponent::UCombatCameraComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UCombatCameraComponent::BeginPlay()
{
	Super::BeginPlay();
	if (CameraBoom)
	{
		CameraBoom->TargetArmLength = ExploreArmLength;
	}
}

void UCombatCameraComponent::NotifyCombat()
{
	CombatRemaining = CombatExitDelay;
	if (!bInCombat)
	{
		bInCombat = true;
		OnCombatStateChanged.Broadcast(true);
	}
}

void UCombatCameraComponent::NotifyCombatFor(const AActor* Actor)
{
	if (UCombatCameraComponent* Camera = Actor ? Actor->FindComponentByClass<UCombatCameraComponent>() : nullptr)
	{
		Camera->NotifyCombat();
	}
}

void UCombatCameraComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (bInCombat)
	{
		// Игровое время: при замедлении во время ввода рун бой не «протухает».
		CombatRemaining -= DeltaTime;
		if (CombatRemaining <= 0.f)
		{
			bInCombat = false;
			OnCombatStateChanged.Broadcast(false);
		}
	}

	if (CameraBoom)
	{
		// Реальное время кадра: камера движется плавно и в замедлении.
		const float RealDelta = static_cast<float>(FApp::GetDeltaTime());
		const float Target = bInCombat ? CombatArmLength : ExploreArmLength;
		const float Speed = bInCombat ? ZoomOutSpeed : ZoomInSpeed;
		CameraBoom->TargetArmLength = FMath::FInterpTo(CameraBoom->TargetArmLength, Target, RealDelta, Speed);
	}
}
