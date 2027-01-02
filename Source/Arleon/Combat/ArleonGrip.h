// Arleon — хват оружия по костям пальцев Manny: общий для топора героя и оружия врагов.

#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "ReferenceSkeleton.h"

namespace ArleonGrip
{
	/**
	 * Трансформ хвата в пространстве кости кисти (позы по умолчанию).
	 * Оси результата: Z — вдоль рукояти к указательному/большому пальцу, X — по направлению пальцев
	 * (куда смотрит лезвие или летит стрела), начало — в кулаке.
	 * Suffix — "_r" или "_l". false, если у скелета нет нужных костей.
	 */
	inline bool ComputeHandGrip(const USkeletalMeshComponent* Mesh, FName HandBone, const TCHAR* Suffix, FTransform& OutGrip)
	{
		const USkinnedAsset* Asset = Mesh ? Mesh->GetSkinnedAsset() : nullptr;
		if (!Asset)
		{
			return false;
		}
		const FReferenceSkeleton& Ref = Asset->GetRefSkeleton();
		auto BoneCS = [&Ref](FName Bone, FTransform& Out)
		{
			int32 Index = Ref.FindBoneIndex(Bone);
			if (Index == INDEX_NONE)
			{
				return false;
			}
			FTransform T = FTransform::Identity;
			while (Index != INDEX_NONE)
			{
				T = T * Ref.GetRefBonePose()[Index];
				Index = Ref.GetParentIndex(Index);
			}
			Out = T;
			return true;
		};
		auto Finger = [Suffix](const TCHAR* Name) { return FName(*FString::Printf(TEXT("%s%s"), Name, Suffix)); };

		FTransform Hand, Index, Middle, Pinky, Thumb;
		if (!BoneCS(HandBone, Hand) || !BoneCS(Finger(TEXT("index_01")), Index) || !BoneCS(Finger(TEXT("middle_01")), Middle)
			|| !BoneCS(Finger(TEXT("pinky_01")), Pinky) || !BoneCS(Finger(TEXT("thumb_01")), Thumb))
		{
			return false;
		}

		const FVector PIndex = Hand.InverseTransformPosition(Index.GetLocation());
		const FVector PMiddle = Hand.InverseTransformPosition(Middle.GetLocation());
		const FVector PPinky = Hand.InverseTransformPosition(Pinky.GetLocation());
		const FVector PThumb = Hand.InverseTransformPosition(Thumb.GetLocation());

		const FVector Up = (PIndex - PPinky).GetSafeNormal();
		FVector Forward = PMiddle - FVector::DotProduct(PMiddle, Up) * Up;
		Forward.Normalize();
		if (Up.IsNearlyZero() || Forward.IsNearlyZero())
		{
			return false;
		}

		// Рукоять лежит в кулаке: у основания пальцев, чуть в сторону ладони (к большому пальцу).
		FVector Palm = FVector::CrossProduct(Up, Forward);
		const FVector Base = (PIndex + PPinky) * 0.5f;
		if (FVector::DotProduct(Palm, PThumb - Base) < 0.f)
		{
			Palm = -Palm;
		}
		const FVector Grip = Base + Palm * 3.f - Forward * 1.f;
		OutGrip = FTransform(FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat(), Grip);
		return true;
	}
}
