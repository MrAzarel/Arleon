// Arleon — руны, горящие в воздухе перед героем.

#include "GlyphRuneDisplayComponent.h"
#include "GlyphCastComponent.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"

UGlyphRuneDisplayComponent::UGlyphRuneDisplayComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
	SetUsingAbsoluteLocation(true);
	SetUsingAbsoluteRotation(true);

	RuneMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Magic/M_RuneGlow.M_RuneGlow")));
	FallbackMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
	SegmentMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
}

void UGlyphRuneDisplayComponent::BeginPlay()
{
	Super::BeginPlay();

	LoadedMesh = SegmentMesh.LoadSynchronous();
	LoadedMaterial = RuneMaterial.LoadSynchronous();
	bHasIntensityParam = LoadedMaterial != nullptr;
	if (!LoadedMaterial)
	{
		LoadedMaterial = FallbackMaterial.LoadSynchronous();
	}

	GlyphCast = GetOwner() ? GetOwner()->FindComponentByClass<UGlyphCastComponent>() : nullptr;
	if (GlyphCast)
	{
		GlyphCast->OnGlyphAdded.AddDynamic(this, &UGlyphRuneDisplayComponent::HandleGlyphAdded);
		GlyphCast->OnStateChanged.AddDynamic(this, &UGlyphRuneDisplayComponent::HandleStateChanged);
		GlyphCast->OnGestureStarted.AddDynamic(this, &UGlyphRuneDisplayComponent::HandleGestureStarted);
		GlyphCast->OnGestureGlyph.AddDynamic(this, &UGlyphRuneDisplayComponent::HandleGestureGlyph);
		GlyphCast->OnSpellReleased.AddDynamic(this, &UGlyphRuneDisplayComponent::HandleSpellReleased);
		GlyphCast->OnSpellBroken.AddDynamic(this, &UGlyphRuneDisplayComponent::HandleSpellBroken);
		GlyphCast->OnSpellInterrupted.AddDynamic(this, &UGlyphRuneDisplayComponent::HandleSpellInterrupted);
	}
}

// ---------------------------------------------------------------------------
// События начертания

void UGlyphRuneDisplayComponent::HandleGlyphAdded(EGlyph Glyph, int32 Index)
{
	if (Fade != EFade::None)
	{
		ClearRunes();
	}
	AddRune(Glyph);
}

void UGlyphRuneDisplayComponent::HandleStateChanged(EGlyphCastState NewState, EGlyphCastState OldState)
{
	if (NewState == EGlyphCastState::Inputting)
	{
		ClearRunes();
	}
	else if (NewState == EGlyphCastState::Idle && OldState == EGlyphCastState::Inputting)
	{
		StartFade(EFade::Release); // отмена ввода
	}
}

void UGlyphRuneDisplayComponent::HandleGestureStarted(FName SpellKey, float Duration)
{
	// Избранное заклинание: рун ещё нет, рисуем их сразу.
	if (Runes.Num() == 0 && GlyphCast)
	{
		for (EGlyph Glyph : GlyphCast->GetGestureSequence())
		{
			AddRune(Glyph);
		}
	}
	for (FRune& Rune : Runes)
	{
		SetRuneLook(Rune, SoulColor, IdleIntensity);
	}
}

void UGlyphRuneDisplayComponent::HandleGestureGlyph(int32 Index, EGlyph Glyph)
{
	ActiveIndex = Index;
	for (int32 i = 0; i < Runes.Num(); ++i)
	{
		if (i < Index)
		{
			SetRuneLook(Runes[i], SoulColor, SpentIntensity);      // уже показана — гаснет
		}
		else if (i == Index)
		{
			SetRuneLook(Runes[i], ActiveColor, ActiveIntensity);   // показывается сейчас — ярче
		}
		else
		{
			SetRuneLook(Runes[i], SoulColor, IdleIntensity);
		}
	}
}

void UGlyphRuneDisplayComponent::HandleSpellReleased(FName SpellKey)
{
	for (FRune& Rune : Runes)
	{
		SetRuneLook(Rune, ActiveColor, ActiveIntensity);
	}
	StartFade(EFade::Release);
}

void UGlyphRuneDisplayComponent::HandleSpellBroken(FName AttemptedKey)
{
	for (FRune& Rune : Runes)
	{
		SetRuneLook(Rune, BrokenColor, ActiveIntensity * 0.5f);
		Rune.ScatterVelocity = FVector(FMath::FRandRange(-80.f, 80.f), FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-60.f, 40.f));
	}
	StartFade(EFade::Scatter);
}

void UGlyphRuneDisplayComponent::HandleSpellInterrupted(FName SpellKey, int32 SoulsBurned)
{
	HandleSpellBroken(SpellKey);
}

// ---------------------------------------------------------------------------
// Руны

void UGlyphRuneDisplayComponent::AddRune(EGlyph Glyph)
{
	if (!LoadedMesh || !GetOwner())
	{
		return;
	}

	FRune& Rune = Runes.AddDefaulted_GetRef();
	Rune.Glyph = Glyph;
	if (LoadedMaterial)
	{
		Rune.Material = UMaterialInstanceDynamic::Create(LoadedMaterial, this);
	}

	TArray<TPair<FVector2D, FVector2D>> Lines;
	GetGlyphSegments(Glyph, Lines);

	for (const TPair<FVector2D, FVector2D>& Line : Lines)
	{
		UStaticMeshComponent* Segment = NewObject<UStaticMeshComponent>(GetOwner());
		Segment->SetStaticMesh(LoadedMesh);
		Segment->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Segment->SetCastShadow(false);
		Segment->SetGenerateOverlapEvents(false);
		if (Rune.Material)
		{
			Segment->SetMaterial(0, Rune.Material);
		}
		Segment->SetupAttachment(this);
		Segment->RegisterComponent();

		// Отрезок в плоскости руны: Y компонента — вправо, Z — вверх.
		const FVector A(0.f, Line.Key.X * RuneHeight, Line.Key.Y * RuneHeight);
		const FVector B(0.f, Line.Value.X * RuneHeight, Line.Value.Y * RuneHeight);
		const FVector Dir = B - A;
		const float Length = Dir.Size() + LineThickness;

		Segment->SetRelativeLocation((A + B) * 0.5f);
		Segment->SetRelativeRotation(FRotationMatrix::MakeFromZ(Dir.GetSafeNormal()).Rotator());
		Segment->SetRelativeScale3D(FVector(LineThickness / 100.f, LineThickness / 100.f, Length / 100.f));

		Rune.Segments.Add(Segment);
	}

	SetRuneLook(Rune, SoulColor, IdleIntensity);
	LayoutRunes();
}

void UGlyphRuneDisplayComponent::ClearRunes()
{
	for (FRune& Rune : Runes)
	{
		for (UStaticMeshComponent* Segment : Rune.Segments)
		{
			if (Segment)
			{
				Segment->DestroyComponent();
			}
		}
	}
	Runes.Reset();
	ActiveIndex = INDEX_NONE;
	Fade = EFade::None;
	FadeElapsed = 0.f;
}

void UGlyphRuneDisplayComponent::StartFade(EFade Mode)
{
	if (Runes.Num() == 0)
	{
		return;
	}
	Fade = Mode;
	FadeElapsed = 0.f;
}

void UGlyphRuneDisplayComponent::LayoutRunes()
{
	// Руны идут слева направо, ряд центрирован.
	const float TotalWidth = (Runes.Num() - 1) * RuneSpacing;
	for (int32 i = 0; i < Runes.Num(); ++i)
	{
		const float RuneCenter = -TotalWidth * 0.5f + i * RuneSpacing;
		TArray<TPair<FVector2D, FVector2D>> Lines;
		GetGlyphSegments(Runes[i].Glyph, Lines);
		for (int32 s = 0; s < Runes[i].Segments.Num() && s < Lines.Num(); ++s)
		{
			const FVector A(0.f, Lines[s].Key.X * RuneHeight + RuneCenter, Lines[s].Key.Y * RuneHeight);
			const FVector B(0.f, Lines[s].Value.X * RuneHeight + RuneCenter, Lines[s].Value.Y * RuneHeight);
			Runes[i].Segments[s]->SetRelativeLocation((A + B) * 0.5f);
		}
	}
}

void UGlyphRuneDisplayComponent::SetRuneLook(FRune& Rune, const FLinearColor& Color, float Intensity)
{
	if (!Rune.Material)
	{
		return;
	}
	if (bHasIntensityParam)
	{
		Rune.Material->SetVectorParameterValue(TEXT("Color"), Color);
		Rune.Material->SetScalarParameterValue(TEXT("Intensity"), Intensity);
	}
	else
	{
		// Запасной материал не светится: передаём только цвет.
		Rune.Material->SetVectorParameterValue(TEXT("Color"), Color * FMath::Clamp(Intensity / IdleIntensity, 0.3f, 1.5f));
	}
}

// ---------------------------------------------------------------------------

void UGlyphRuneDisplayComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return;
	}

	// Ряд рун висит перед героем и всегда смотрит в ту же сторону, что и камера.
	const float Yaw = Pawn->GetController() ? Pawn->GetController()->GetControlRotation().Yaw : Pawn->GetActorRotation().Yaw;
	const FRotator Facing(0.f, Yaw, 0.f);
	SetWorldLocationAndRotation(Pawn->GetActorLocation() + Facing.RotateVector(Offset), Facing);

	// Реальное время: в замедлении руны анимируются с обычной скоростью.
	const float RealDelta = static_cast<float>(FApp::GetDeltaTime());

	// Вспышка появления: новая руна на миг ярче остальных.
	for (FRune& Rune : Runes)
	{
		if (Rune.Appear < 1.f && Fade == EFade::None)
		{
			Rune.Appear = FMath::Min(1.f, Rune.Appear + RealDelta * 5.f);
			if (Rune.Material && bHasIntensityParam && GlyphCast && GlyphCast->GetState() == EGlyphCastState::Inputting)
			{
				Rune.Material->SetScalarParameterValue(TEXT("Intensity"), FMath::Lerp(ActiveIntensity, IdleIntensity, Rune.Appear));
			}
		}
	}

	if (Fade == EFade::None)
	{
		return;
	}

	FadeElapsed += RealDelta;
	const float Alpha = FMath::Clamp(FadeElapsed / FMath::Max(FadeTime, KINDA_SMALL_NUMBER), 0.f, 1.f);

	for (FRune& Rune : Runes)
	{
		for (UStaticMeshComponent* Segment : Rune.Segments)
		{
			if (Fade == EFade::Scatter)
			{
				// Руны рассыпаются и падают.
				Rune.ScatterVelocity.Z -= 400.f * RealDelta;
				Segment->AddRelativeLocation(Rune.ScatterVelocity * RealDelta);
				Segment->AddRelativeRotation(FRotator(0.f, 0.f, 360.f * RealDelta));
			}
			const FVector S = Segment->GetRelativeScale3D();
			const float Thin = FMath::Max(0.001f, LineThickness / 100.f * (1.f - Alpha));
			Segment->SetRelativeScale3D(FVector(Thin, Thin, S.Z));
		}
		if (Rune.Material && bHasIntensityParam && Fade == EFade::Release)
		{
			Rune.Material->SetScalarParameterValue(TEXT("Intensity"), ActiveIntensity * (1.f - Alpha));
		}
	}

	if (Alpha >= 1.f)
	{
		ClearRunes();
	}
}

// ---------------------------------------------------------------------------
// Формы рун (рабочие, по мотивам старших футарков)

void UGlyphRuneDisplayComponent::GetGlyphSegments(EGlyph Glyph, TArray<TPair<FVector2D, FVector2D>>& Out)
{
	auto L = [&Out](float X0, float Y0, float X1, float Y1)
	{
		Out.Emplace(FVector2D(X0, Y0), FVector2D(X1, Y1));
	};

	switch (Glyph)
	{
	case EGlyph::Energy: // ствол с двумя ветвями вверх
		L(0.f, 0.f, 0.f, 1.f);
		L(0.f, 0.55f, -0.35f, 0.95f);
		L(0.f, 0.55f, 0.35f, 0.95f);
		break;

	case EGlyph::Force: // ствол и треугольный шип
		L(-0.2f, 0.f, -0.2f, 1.f);
		L(-0.2f, 0.78f, 0.28f, 0.5f);
		L(0.28f, 0.5f, -0.2f, 0.22f);
		break;

	case EGlyph::Fire: // угол «<»
		L(0.25f, 0.95f, -0.25f, 0.5f);
		L(-0.25f, 0.5f, 0.25f, 0.05f);
		break;

	case EGlyph::Water: // ствол с волной вниз
		L(-0.15f, 0.f, -0.15f, 1.f);
		L(-0.15f, 1.f, 0.3f, 0.65f);
		break;

	case EGlyph::Air: // ствол с флажками в разные стороны
		L(0.f, 0.f, 0.f, 1.f);
		L(0.f, 1.f, 0.3f, 0.78f);
		L(0.f, 0.f, -0.3f, 0.22f);
		break;

	case EGlyph::Earth: // ромб
		L(0.f, 0.f, 0.35f, 0.5f);
		L(0.35f, 0.5f, 0.f, 1.f);
		L(0.f, 1.f, -0.35f, 0.5f);
		L(-0.35f, 0.5f, 0.f, 0.f);
		break;

	default:
		break;
	}
}
