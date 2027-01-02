// Arleon — дверь.

#include "World/ArleonDoor.h"
#include "Magic/GlyphCastComponent.h"
#include "Magic/Souls/SoulHarvestComponent.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"

AArleonDoor::AArleonDoor()
{
	PrimaryActorTick.bCanEverTick = true;

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	SetRootComponent(Hinge);

	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Hinge);
	Leaf->SetMobility(EComponentMobility::Movable);
	Leaf->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	// Жители должны прокладывать путь через проём, даже если дверь закрыта.
	Leaf->SetCanEverAffectNavigation(false);
}

void AArleonDoor::BeginPlay()
{
	Super::BeginPlay();

	bWantsOpen = bStartOpen;
	Alpha = bStartOpen ? 1.f : 0.f;
	Leaf->SetRelativeRotation(FRotator(0.f, OpenAngle * Alpha, 0.f));
}

void AArleonDoor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetFocus(nullptr);
	Super::EndPlay(EndPlayReason);
}

void AArleonDoor::SetLeafMesh(UStaticMesh* NewMesh)
{
	Leaf->SetStaticMesh(NewMesh);
}

void AArleonDoor::Open()
{
	StartMove(true);
}

void AArleonDoor::Close()
{
	StartMove(false);
}

void AArleonDoor::Toggle()
{
	StartMove(!bWantsOpen);
}

void AArleonDoor::StartMove(bool bOpen)
{
	if (bWantsOpen == bOpen)
	{
		return;
	}
	// На полпути створка просто поворачивает обратно.
	bWantsOpen = bOpen;
	bMoving = true;
	SetLeafSolid(false);

	if (USoundBase* Sound = bOpen ? OpenSound : CloseSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Leaf->Bounds.Origin);
	}
}

void AArleonDoor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateLeaf(DeltaSeconds);
	UpdateFocus();
}

void AArleonDoor::UpdateLeaf(float DeltaSeconds)
{
	if (bMoving)
	{
		const float Target = bWantsOpen ? 1.f : 0.f;
		Alpha = FMath::FInterpConstantTo(Alpha, Target, DeltaSeconds, 1.f / FMath::Max(MoveTime, 0.05f));
		// Плавный разгон и остановка.
		Leaf->SetRelativeRotation(FRotator(0.f, OpenAngle * FMath::SmoothStep(0.f, 1.f, Alpha), 0.f));

		if (FMath::IsNearlyEqual(Alpha, Target))
		{
			Alpha = Target;
			bMoving = false;
			OnDoorMoved.Broadcast(bWantsOpen);
		}
	}

	if (!bMoving && !bLeafSolid && !IsPawnInsideLeaf())
	{
		SetLeafSolid(true);
	}
}

void AArleonDoor::SetLeafSolid(bool bSolid)
{
	bLeafSolid = bSolid;
	const ECollisionResponse Response = bSolid ? ECR_Block : ECR_Ignore;
	Leaf->SetCollisionResponseToChannel(ECC_Pawn, Response);
	Leaf->SetCollisionResponseToChannel(ECC_Camera, Response);
}

bool AArleonDoor::IsPawnInsideLeaf() const
{
	const UStaticMesh* Mesh = Leaf->GetStaticMesh();
	if (!Mesh || !GetWorld())
	{
		return false;
	}
	const FBox Box = Mesh->GetBoundingBox();
	const FTransform& Transform = Leaf->GetComponentTransform();
	return GetWorld()->OverlapAnyTestByObjectType(Transform.TransformPosition(Box.GetCenter()), Transform.GetRotation(),
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(Box.GetExtent() * Transform.GetScale3D().GetAbs()));
}

// ---------------------------------------------------------------------------
// Ввод: F относится к двери, только пока герой рядом с ней

bool AArleonDoor::CanUse(const APawn* Pawn) const
{
	if (!Pawn || bLocked || !Leaf->GetStaticMesh())
	{
		return false;
	}

	// Меряем до середины проёма и до самой створки: открытую дверь можно закрыть с обеих сторон.
	const FVector Location = Pawn->GetActorLocation();
	const FVector Doorway = GetActorTransform().TransformPosition(Leaf->GetStaticMesh()->GetBoundingBox().GetCenter());
	if (FMath::Min(FVector::Dist(Location, Doorway), FVector::Dist(Location, Leaf->Bounds.Origin)) > Reach)
	{
		return false;
	}

	// Душа рядом важнее двери: F её забирает. Во время ввода рун дверь не трогаем.
	const USoulHarvestComponent* Souls = Pawn->FindComponentByClass<USoulHarvestComponent>();
	if (Souls && (Souls->FindNearestSoul() || Souls->GetHarvestProgress() >= 0.f || Souls->GetReleaseProgress() >= 0.f))
	{
		return false;
	}
	const UGlyphCastComponent* GlyphCast = Pawn->FindComponentByClass<UGlyphCastComponent>();
	return !GlyphCast || GlyphCast->GetState() == EGlyphCastState::Idle;
}

void AArleonDoor::UpdateFocus()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	APlayerController* Wanted = Player && Player->IsLocalController() && CanUse(Player->GetPawn()) ? Player : nullptr;

	// Пока клавиша зажата, её хозяина не меняем: иначе начатое нажатие достанется и двери, и душам.
	const bool bKeyHeld = Player && (Player->IsInputKeyDown(EKeys::F) || Player->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left));
	if (Wanted != FocusedPlayer.Get() && !bKeyHeld)
	{
		SetFocus(Wanted);
	}

	if (GEngine && Wanted && FocusedPlayer.Get() == Wanted)
	{
		GEngine->AddOnScreenDebugMessage(static_cast<uint64>(reinterpret_cast<UPTRINT>(this)), 0.f, FColor(255, 230, 160),
			bWantsOpen ? TEXT("[F] закрыть дверь") : TEXT("[F] открыть дверь"));
	}
}

void AArleonDoor::SetFocus(APlayerController* NewPlayer)
{
	if (APlayerController* Old = FocusedPlayer.Get())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Old->GetLocalPlayer()))
		{
			Subsystem->RemoveMappingContext(MappingContext);
		}
		DisableInput(Old);
	}
	FocusedPlayer = NewPlayer;
	if (!NewPlayer)
	{
		return;
	}

	const bool bFirstTime = InputComponent == nullptr;
	EnableInput(NewPlayer);

	if (!MappingContext)
	{
		UseAction = NewObject<UInputAction>(this, TEXT("IA_UseDoor"));
		UseAction->ValueType = EInputActionValueType::Boolean;
		MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Door"));
		MappingContext->MapKey(UseAction, EKeys::F);
		MappingContext->MapKey(UseAction, EKeys::Gamepad_FaceButton_Left); // X
	}
	if (bFirstTime)
	{
		if (UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent))
		{
			Input->BindActionInstanceLambda(UseAction, ETriggerEvent::Started, [this](const FInputActionInstance&)
			{
				const APlayerController* Player = FocusedPlayer.Get();
				if (Player && CanUse(Player->GetPawn()))
				{
					Toggle();
				}
			});
		}
	}

	// Приоритет выше, чем у сбора душ (10): рядом с дверью F достаётся только ей.
	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(NewPlayer->GetLocalPlayer()))
	{
		FModifyContextOptions Options;
		// Иначе зажатые в этот момент клавиши ходьбы перестали бы действовать.
		Options.bIgnoreAllPressedKeysUntilRelease = false;
		Subsystem->AddMappingContext(MappingContext, 20, Options);
	}
}
