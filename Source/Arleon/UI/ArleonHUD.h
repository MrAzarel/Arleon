// Arleon — сырой HUD без ассетов: здоровье, души во фляге, карма, слоты избранного.
// Рисуется через Canvas, потом заменим на UMG.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ArleonHUD.generated.h"

UCLASS()
class AArleonHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

protected:
	/** Отступ от края экрана, доля высоты. */
	UPROPERTY(EditAnywhere, Category = "HUD")
	float Margin = 0.03f;

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor HealthColor = FLinearColor(0.75f, 0.1f, 0.08f);

	UPROPERTY(EditAnywhere, Category = "HUD")
	FLinearColor SoulsColor = FLinearColor(0.45f, 0.8f, 1.f);

private:
	void DrawSpellBook(const class USpellBookComponent* Book, const class UGlyphCastComponent* GlyphCast);
	void DrawWrapped(const FString& Text, const FLinearColor& Color, float X, float Y, float MaxWidth, class UFont* Font, float Scale);
	void DrawBar(float X, float Y, float W, float H, float Fraction, const FLinearColor& Color, const FString& Label);

	float DisplayedHealth = -1.f;
	float DisplayedSouls = -1.f;
	float PreviewCostFlash = 0.f;
};
