// Arleon — магия душ: общие типы рун и книги заклинаний.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GlyphTypes.generated.h"

class UGameplayAbility;

/** Шесть рун. Числовое значение совпадает с клавишей 1–6 и с записью в книге заклинаний ("1-2"). */
UENUM(BlueprintType)
enum class EGlyph : uint8
{
	None   = 0 UMETA(Hidden),
	Energy = 1 UMETA(DisplayName = "Энергия"),
	Force  = 2 UMETA(DisplayName = "Сила"),
	Fire   = 3 UMETA(DisplayName = "Огонь"),
	Water  = 4 UMETA(DisplayName = "Вода"),
	Air    = 5 UMETA(DisplayName = "Воздух"),
	Earth  = 6 UMETA(DisplayName = "Земля")
};

/** Фаза начертания. */
UENUM(BlueprintType)
enum class EGlyphCastState : uint8
{
	Idle,       // ничего не происходит, можно начать ввод (если прошла пауза)
	Inputting,  // G нажата, время замедлено, игрок вводит руны
	Gesturing,  // связка верна, герой показывает руны руками в обычном времени
	Broken      // заклинание сломалось, герой открыт для удара
};

/**
 * Строка книги заклинаний (Data Table).
 * Имя строки — последовательность рун через дефис, например "1-2" = Энергия → Сила.
 */
USTRUCT(BlueprintType)
struct FSoulSpellRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Название для интерфейса и Гримуара. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spell")
	FText DisplayName;

	/** Способность GAS, которая срабатывает после жеста. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spell")
	TSubclassOf<UGameplayAbility> Ability;

	/** Цена в душах. 0 — посчитать по длине связки (8 / 20 / 36 / 56). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spell", meta = (ClampMin = "0"))
	int32 SoulCost = 0;
};

namespace ArleonGlyphs
{
	/** Превращает последовательность рун в ключ книги: {Energy, Force} -> "1-2". */
	inline FName MakeSpellKey(const TArray<EGlyph>& Sequence)
	{
		FString Key;
		for (int32 i = 0; i < Sequence.Num(); ++i)
		{
			if (i > 0)
			{
				Key += TEXT("-");
			}
			Key += FString::FromInt(static_cast<int32>(Sequence[i]));
		}
		return FName(*Key);
	}

	/** Стартовая цена по длине связки из дизайн-документа. */
	inline int32 DefaultCostForLength(int32 Length)
	{
		switch (Length)
		{
		case 1: return 8;
		case 2: return 20;
		case 3: return 36;
		default: return 56;
		}
	}

	/** Разбирает ключ "1-2" обратно в руны. */
	inline TArray<EGlyph> ParseSpellKey(FName Key)
	{
		TArray<FString> Parts;
		Key.ToString().ParseIntoArray(Parts, TEXT("-"));
		TArray<EGlyph> Result;
		for (const FString& Part : Parts)
		{
			const int32 Value = FCString::Atoi(*Part);
			if (Value >= 1 && Value <= 6)
			{
				Result.Add(static_cast<EGlyph>(Value));
			}
		}
		return Result;
	}

	/** Сколько рун в ключе "1-1-2". */
	inline int32 KeyLength(FName Key)
	{
		TArray<FString> Parts;
		Key.ToString().ParseIntoArray(Parts, TEXT("-"));
		return Parts.Num();
	}
}
