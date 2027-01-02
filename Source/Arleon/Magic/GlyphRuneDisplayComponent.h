// Arleon — руны, горящие в воздухе перед героем.
// Каждая руна собирается из светящихся отрезков (растянутые кубы), так что ассеты не нужны.
// Для свечения создай материал M_RuneGlow (см. описание PR), иначе берётся серый BasicShapeMaterial.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "GlyphTypes.h"
#include "GlyphRuneDisplayComponent.generated.h"

class UGlyphCastComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS(ClassGroup = (Arleon), meta = (BlueprintSpawnableComponent))
class UGlyphRuneDisplayComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	UGlyphRuneDisplayComponent();

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Материал отрезков. Параметры: Color (Vector), Intensity (Scalar). */
	UPROPERTY(EditAnywhere, Category = "Runes")
	TSoftObjectPtr<UMaterialInterface> RuneMaterial;

	/** Запасной материал, если RuneMaterial не найден. Параметр: Color. */
	UPROPERTY(EditAnywhere, Category = "Runes")
	TSoftObjectPtr<UMaterialInterface> FallbackMaterial;

	UPROPERTY(EditAnywhere, Category = "Runes")
	TSoftObjectPtr<UStaticMesh> SegmentMesh;

	/** Высота руны, см. */
	UPROPERTY(EditAnywhere, Category = "Runes")
	float RuneHeight = 32.f;

	/** Расстояние между центрами рун, см. */
	UPROPERTY(EditAnywhere, Category = "Runes")
	float RuneSpacing = 42.f;

	/** Толщина линии, см. */
	UPROPERTY(EditAnywhere, Category = "Runes")
	float LineThickness = 2.5f;

	/** Где висят руны относительно героя: вперёд, вправо, вверх (см). */
	UPROPERTY(EditAnywhere, Category = "Runes")
	FVector Offset = FVector(90.f, 25.f, 55.f);

	UPROPERTY(EditAnywhere, Category = "Runes")
	FLinearColor SoulColor = FLinearColor(0.45f, 0.8f, 1.f);

	UPROPERTY(EditAnywhere, Category = "Runes")
	FLinearColor ActiveColor = FLinearColor(0.9f, 1.f, 1.f);

	UPROPERTY(EditAnywhere, Category = "Runes")
	FLinearColor BrokenColor = FLinearColor(1.f, 0.15f, 0.1f);

	UPROPERTY(EditAnywhere, Category = "Runes")
	float IdleIntensity = 6.f;

	UPROPERTY(EditAnywhere, Category = "Runes")
	float ActiveIntensity = 30.f;

	UPROPERTY(EditAnywhere, Category = "Runes")
	float SpentIntensity = 1.5f;

	/** Сколько секунд руны рассыпаются после слома или гаснут после выпуска. */
	UPROPERTY(EditAnywhere, Category = "Runes")
	float FadeTime = 0.6f;

private:
	struct FRune
	{
		EGlyph Glyph = EGlyph::None;
		TArray<TObjectPtr<UStaticMeshComponent>> Segments;
		TObjectPtr<UMaterialInstanceDynamic> Material;
		FVector ScatterVelocity = FVector::ZeroVector;
		float Appear = 0.f; // 0..1, руна вспыхивает при появлении
	};

	enum class EFade : uint8 { None, Release, Scatter };

	UFUNCTION()
	void HandleGlyphAdded(EGlyph Glyph, int32 Index);

	UFUNCTION()
	void HandleStateChanged(EGlyphCastState NewState, EGlyphCastState OldState);

	UFUNCTION()
	void HandleGestureStarted(FName SpellKey, float Duration);

	UFUNCTION()
	void HandleGestureGlyph(int32 Index, EGlyph Glyph);

	UFUNCTION()
	void HandleSpellReleased(FName SpellKey);

	UFUNCTION()
	void HandleSpellBroken(FName AttemptedKey);

	UFUNCTION()
	void HandleSpellInterrupted(FName SpellKey, int32 SoulsBurned);

	void AddRune(EGlyph Glyph);
	void ClearRunes();
	void StartFade(EFade Mode);
	void LayoutRunes();
	void SetRuneLook(FRune& Rune, const FLinearColor& Color, float Intensity);

	/** Отрезки руны в её плоскости: X — вправо, Y — вверх, руна в квадрате [-0.5..0.5] x [0..1]. */
	static void GetGlyphSegments(EGlyph Glyph, TArray<TPair<FVector2D, FVector2D>>& OutSegments);

	UPROPERTY(Transient)
	TObjectPtr<UGlyphCastComponent> GlyphCast;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> LoadedMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> LoadedMesh;

	bool bHasIntensityParam = false;

	TArray<FRune> Runes;
	int32 ActiveIndex = INDEX_NONE;
	EFade Fade = EFade::None;
	float FadeElapsed = 0.f;
};
