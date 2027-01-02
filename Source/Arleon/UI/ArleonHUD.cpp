// Arleon — сырой HUD.

#include "ArleonHUD.h"
#include "Magic/SoulAttributeSet.h"
#include "Magic/GlyphCastComponent.h"
#include "Magic/Souls/KarmaSubsystem.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/Pawn.h"
#include "Misc/App.h"

void AArleonHUD::DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Color, const FString& Label)
{
	// Рамка, фон, заполнение, подпись.
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X - 2.f, Y - 2.f, W + 4.f, H + 4.f);
	DrawRect(FLinearColor(0.08f, 0.08f, 0.08f, 0.8f), X, Y, W, H);
	DrawRect(Color, X, Y, W * FMath::Clamp(Fraction, 0.f, 1.f), H);
	DrawText(Label, FLinearColor::White, X + 6.f, Y + (H - 16.f) * 0.5f, GEngine ? GEngine->GetSmallFont() : nullptr, 1.f);
}

void AArleonHUD::DrawHUD()
{
	Super::DrawHUD();

	APawn* Pawn = GetOwningPawn();
	if (!Canvas || !Pawn)
	{
		return;
	}

	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	if (!ASC)
	{
		return;
	}

	const float Health = ASC->GetNumericAttribute(USoulAttributeSet::GetHealthAttribute());
	const float MaxHealth = FMath::Max(1.f, ASC->GetNumericAttribute(USoulAttributeSet::GetMaxHealthAttribute()));
	const float Souls = ASC->GetNumericAttribute(USoulAttributeSet::GetSoulsAttribute());
	const float MaxSouls = FMath::Max(1.f, ASC->GetNumericAttribute(USoulAttributeSet::GetMaxSoulsAttribute()));

	// Плавное изменение полосок.
	const float Delta = static_cast<float>(FApp::GetDeltaTime());
	DisplayedHealth = DisplayedHealth < 0.f ? Health : FMath::FInterpTo(DisplayedHealth, Health, Delta, 10.f);
	DisplayedSouls = DisplayedSouls < 0.f ? Souls : FMath::FInterpTo(DisplayedSouls, Souls, Delta, 10.f);

	const float ScreenW = Canvas->ClipX;
	const float ScreenH = Canvas->ClipY;
	const float M = ScreenH * Margin;
	const float BarW = ScreenW * 0.22f;
	const float BarH = FMath::Max(18.f, ScreenH * 0.022f);

	const float X = M;
	float Y = ScreenH - M - BarH * 2.f - 10.f;

	DrawBar(X, Y, BarW, BarH, DisplayedHealth / MaxHealth, HealthColor, FString::Printf(TEXT("Здоровье  %d / %d"), FMath::RoundToInt(Health), FMath::RoundToInt(MaxHealth)));
	Y += BarH + 10.f;

	// Души: показываем и цену заклинания, которое сейчас вводится или показывается жестом.
	const UGlyphCastComponent* GlyphCast = Pawn->FindComponentByClass<UGlyphCastComponent>();
	int32 PendingCost = 0;
	if (GlyphCast)
	{
		const TArray<EGlyph>& Sequence = GlyphCast->GetState() == EGlyphCastState::Gesturing ? GlyphCast->GetGestureSequence() : GlyphCast->GetCurrentSequence();
		if (Sequence.Num() > 0)
		{
			PendingCost = FMath::Max(0, GlyphCast->GetSpellCost(ArleonGlyphs::MakeSpellKey(Sequence)));
		}
	}

	DrawBar(X, Y, BarW, BarH, DisplayedSouls / MaxSouls, SoulsColor, FString::Printf(TEXT("Души  %d / %d"), FMath::RoundToInt(Souls), FMath::RoundToInt(MaxSouls)));
	if (PendingCost > 0)
	{
		// Часть полоски, которую съест заклинание.
		const float CostStart = FMath::Max(0.f, Souls - PendingCost) / MaxSouls;
		const float CostWidth = FMath::Min(static_cast<float>(PendingCost), Souls) / MaxSouls;
		const bool bAffordable = Souls >= PendingCost;
		DrawRect(bAffordable ? FLinearColor(1.f, 1.f, 1.f, 0.45f) : FLinearColor(1.f, 0.1f, 0.1f, 0.6f), X + BarW * CostStart, Y, BarW * CostWidth, BarH);
		DrawText(FString::Printf(TEXT("-%d"), PendingCost), bAffordable ? FLinearColor::White : FLinearColor::Red, X + BarW + 10.f, Y, GEngine ? GEngine->GetSmallFont() : nullptr, 1.2f);
	}

	// Карма.
	if (const UKarmaSubsystem* Karma = UKarmaSubsystem::Get(Pawn))
	{
		const float Value = Karma->GetKarma();
		const FLinearColor KarmaColor = Value <= -50.f ? FLinearColor(0.8f, 0.2f, 0.9f) : Value >= 50.f ? FLinearColor(1.f, 0.9f, 0.5f) : FLinearColor(0.85f, 0.85f, 0.85f);
		DrawText(FString::Printf(TEXT("Карма %+.0f"), Value), KarmaColor, X, ScreenH - M - BarH * 2.f - 40.f, GEngine ? GEngine->GetMediumFont() : nullptr, 1.f);
	}

	// Слоты избранного Q / E / R внизу справа.
	const float SlotSize = FMath::Max(40.f, ScreenH * 0.05f);
	const TCHAR* Keys[3] = { TEXT("Q"), TEXT("E"), TEXT("R") };
	for (int32 i = 0; i < 3; ++i)
	{
		const float SX = ScreenW - M - (3 - i) * (SlotSize + 8.f);
		const float SY = ScreenH - M - SlotSize;
		const bool bOpen = GlyphCast && GlyphCast->IsFavoriteSlotOpen(i);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), SX, SY, SlotSize, SlotSize);
		DrawRect(bOpen ? FLinearColor(0.2f, 0.35f, 0.45f, 0.9f) : FLinearColor(0.12f, 0.12f, 0.12f, 0.7f), SX + 2.f, SY + 2.f, SlotSize - 4.f, SlotSize - 4.f);
		DrawText(Keys[i], FLinearColor::White, SX + 5.f, SY + 3.f, GEngine ? GEngine->GetSmallFont() : nullptr, 1.f);
		if (bOpen)
		{
			DrawText(GlyphCast->GetFavoriteSpellLabel(i), FLinearColor(0.8f, 0.95f, 1.f), SX + 5.f, SY + SlotSize - 20.f, GEngine ? GEngine->GetSmallFont() : nullptr, 0.9f);
		}
	}
}
