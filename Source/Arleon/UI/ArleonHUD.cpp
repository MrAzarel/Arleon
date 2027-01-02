// Arleon — сырой HUD.

#include "ArleonHUD.h"
#include "Magic/SoulAttributeSet.h"
#include "Magic/GlyphCastComponent.h"
#include "Magic/Souls/KarmaSubsystem.h"
#include "Magic/SpellBookComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/Pawn.h"
#include "Misc/App.h"
#include "Engine/World.h"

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

	// Слоты избранного 1 / 2 / 3 внизу справа.
	const float SlotSize = FMath::Max(40.f, ScreenH * 0.05f);
	const TCHAR* Keys[3] = { TEXT("1"), TEXT("2"), TEXT("3") };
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
	DrawText(TEXT("B — книга заклинаний"), FLinearColor(1.f, 1.f, 1.f, 0.6f), ScreenW - M - 3 * (SlotSize + 8.f), ScreenH - M - SlotSize - 22.f, GEngine ? GEngine->GetSmallFont() : nullptr, 0.9f);

	if (const USpellBookComponent* Book = Pawn->FindComponentByClass<USpellBookComponent>())
	{
		if (Book->IsOpen())
		{
			DrawSpellBook(Book, GlyphCast);
		}
	}
}

void AArleonHUD::DrawWrapped(const FString& Text, const FLinearColor& Color, float X, float Y, float MaxWidth, UFont* Font, float Scale)
{
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "));
	FString Line;
	float LineY = Y;
	for (const FString& Word : Words)
	{
		const FString Candidate = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		float W = 0.f, H = 0.f;
		GetTextSize(Candidate, W, H, Font, Scale);
		if (W > MaxWidth && !Line.IsEmpty())
		{
			DrawText(Line, Color, X, LineY, Font, Scale);
			GetTextSize(Line, W, H, Font, Scale);
			LineY += H + 4.f;
			Line = Word;
		}
		else
		{
			Line = Candidate;
		}
	}
	if (!Line.IsEmpty())
	{
		DrawText(Line, Color, X, LineY, Font, Scale);
	}
}

void AArleonHUD::DrawSpellBook(const USpellBookComponent* Book, const UGlyphCastComponent* GlyphCast)
{
	UFont* Small = GEngine ? GEngine->GetSmallFont() : nullptr;
	UFont* Medium = GEngine ? GEngine->GetMediumFont() : nullptr;
	const float ScreenW = Canvas->ClipX;
	const float ScreenH = Canvas->ClipY;

	// Затемнение и страница книги.
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), 0.f, 0.f, ScreenW, ScreenH);
	const float PW = ScreenW * 0.66f;
	const float PH = ScreenH * 0.72f;
	const float PX = (ScreenW - PW) * 0.5f;
	const float PY = (ScreenH - PH) * 0.5f;
	DrawRect(FLinearColor(0.35f, 0.25f, 0.15f, 0.95f), PX - 4.f, PY - 4.f, PW + 8.f, PH + 8.f);
	DrawRect(FLinearColor(0.09f, 0.08f, 0.07f, 0.97f), PX, PY, PW, PH);

	const float Pad = 22.f;
	DrawText(TEXT("Книга заклинаний"), FLinearColor(1.f, 0.9f, 0.65f), PX + Pad, PY + Pad, Medium, 1.3f);

	const TArray<FSoulSpellInfo>& Spells = Book->GetSpells();
	const int32 Selected = Book->GetSelectedIndex();

	// Левая колонка: список.
	const float ListX = PX + Pad;
	const float ListW = PW * 0.5f - Pad * 1.5f;
	const float RowH = 44.f;
	float RowY = PY + Pad + 50.f;
	const TCHAR* SlotKeys[3] = { TEXT("1"), TEXT("2"), TEXT("3") };

	for (int32 i = 0; i < Spells.Num(); ++i)
	{
		const FSoulSpellInfo& Spell = Spells[i];
		const bool bSel = i == Selected;
		if (bSel)
		{
			DrawRect(FLinearColor(0.3f, 0.5f, 0.65f, 0.45f), ListX - 6.f, RowY - 3.f, ListW + 12.f, RowH - 4.f);
		}

		FString Runes;
		for (const EGlyph Glyph : ArleonGlyphs::ParseSpellKey(Spell.Key))
		{
			Runes += Runes.IsEmpty() ? FString(ArleonGlyphs::GlyphName(Glyph)) : FString(TEXT(" → ")) + ArleonGlyphs::GlyphName(Glyph);
		}

		const FLinearColor NameColor = Spell.bAvailable ? FLinearColor::White : FLinearColor(0.5f, 0.5f, 0.5f);
		DrawText(Spell.DisplayName.ToString(), NameColor, ListX, RowY, Small, 1.15f);
		DrawText(FString::Printf(TEXT("%s   (%s)"), *Runes, *Spell.Key.ToString()), Spell.bAvailable ? FLinearColor(0.6f, 0.85f, 1.f) : FLinearColor(0.4f, 0.4f, 0.4f), ListX, RowY + 20.f, Small, 0.9f);
		DrawText(FString::Printf(TEXT("%d душ"), Spell.Cost), FLinearColor(0.55f, 0.8f, 1.f), ListX + ListW - 60.f, RowY, Small, 1.f);

		// В каком слоте избранного лежит.
		if (GlyphCast)
		{
			for (int32 Slot = 0; Slot < 3; ++Slot)
			{
				if (GlyphCast->GetFavoriteSpell(Slot) == Spell.Key)
				{
					DrawRect(FLinearColor(0.85f, 0.7f, 0.3f, 0.9f), ListX + ListW - 92.f, RowY + 1.f, 22.f, 18.f);
					DrawText(SlotKeys[Slot], FLinearColor::Black, ListX + ListW - 86.f, RowY + 2.f, Small, 1.f);
				}
			}
		}
		RowY += RowH;
	}

	// Правая колонка: описание выбранного.
	const float DX = PX + PW * 0.5f + Pad * 0.5f;
	const float DW = PW * 0.5f - Pad * 1.5f;
	float DY = PY + Pad + 50.f;
	if (Spells.IsValidIndex(Selected))
	{
		const FSoulSpellInfo& Spell = Spells[Selected];
		DrawText(Spell.DisplayName.ToString(), FLinearColor(1.f, 0.9f, 0.65f), DX, DY, Medium, 1.1f);
		DY += 40.f;
		FString Runes;
		for (const EGlyph Glyph : ArleonGlyphs::ParseSpellKey(Spell.Key))
		{
			Runes += Runes.IsEmpty() ? FString(ArleonGlyphs::GlyphName(Glyph)) : FString(TEXT(" → ")) + ArleonGlyphs::GlyphName(Glyph);
		}
		DrawText(FString::Printf(TEXT("Руны: %s"), *Runes), FLinearColor(0.6f, 0.85f, 1.f), DX, DY, Small, 1.f);
		DY += 22.f;
		DrawText(FString::Printf(TEXT("Клавиши: G, %s, G"), *Spell.Key.ToString().Replace(TEXT("-"), TEXT(", "))), FLinearColor(0.75f, 0.75f, 0.75f), DX, DY, Small, 1.f);
		DY += 22.f;
		DrawText(FString::Printf(TEXT("Цена: %d душ"), Spell.Cost), FLinearColor(0.55f, 0.8f, 1.f), DX, DY, Small, 1.f);
		DY += 34.f;
		DrawWrapped(Spell.Description.ToString(), FLinearColor(0.92f, 0.9f, 0.85f), DX, DY, DW, Small, 1.1f);
		if (!Spell.bAvailable)
		{
			DrawText(TEXT("Ещё не открыты все руны этой связки"), FLinearColor(1.f, 0.45f, 0.35f), DX, PY + PH - 120.f, Small, 1.f);
		}
	}

	// Низ: слоты избранного и подсказки.
	const float BottomY = PY + PH - 80.f;
	float SX = DX;
	for (int32 Slot = 0; Slot < 3; ++Slot)
	{
		const bool bOpenSlot = GlyphCast && GlyphCast->IsFavoriteSlotOpen(Slot);
		const FString Label = bOpenSlot ? GlyphCast->GetFavoriteSpellLabel(Slot) : FString(TEXT("закрыт"));
		DrawText(FString::Printf(TEXT("%s: %s"), SlotKeys[Slot], Label.IsEmpty() ? TEXT("—") : *Label), bOpenSlot ? FLinearColor(0.85f, 0.7f, 0.3f) : FLinearColor(0.4f, 0.4f, 0.4f), SX, BottomY, Small, 1.05f);
		SX += DW / 3.f;
	}
	DrawText(TEXT("W/S или колесо — выбрать   1 / 2 / 3 — в избранное   X — убрать   B — закрыть"), FLinearColor(0.7f, 0.7f, 0.7f), PX + Pad, PY + PH - 36.f, Small, 1.f);

	if (const UWorld* World = GetWorld())
	{
		if (World->GetRealTimeSeconds() - Book->GetFeedbackTime() < 2.0 && !Book->GetFeedback().IsEmpty())
		{
			DrawText(Book->GetFeedback(), FLinearColor(0.6f, 1.f, 0.6f), DX, BottomY - 30.f, Small, 1.1f);
		}
	}
}
