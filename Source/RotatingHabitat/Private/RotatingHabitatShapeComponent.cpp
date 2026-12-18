// Copyright (c) 2026 KlemSidd. MIT License, see LICENSE.

#include "RotatingHabitatShapeComponent.h"

#include "Engine/CollisionProfile.h"
#include "MeshElementCollector.h"
#include "PrimitiveDrawingUtils.h"
#include "PrimitiveSceneProxy.h"
#include "PrimitiveViewRelevance.h"
#include "SceneView.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(RotatingHabitatShapeComponent)

namespace
{
class FRotatingHabitatShapeSceneProxy final : public FPrimitiveSceneProxy
{
public:
	SIZE_T GetTypeHash() const override
	{
		static size_t UniquePointer;
		return reinterpret_cast<size_t>(&UniquePointer);
	}

	explicit FRotatingHabitatShapeSceneProxy(const URotatingHabitatShapeComponent* In)
		: FPrimitiveSceneProxy(In)
		, FloorRadius(In->FloorRadius)
		, OuterRadius(In->OuterRadius)
		, CoreRadius(In->CoreRadius)
		, HalfLength(In->Length * 0.5)
		, FloorColor(In->FloorColor)
		, ReachColor(In->ReachColor)
	{
		bWillEverBeLit = false;
	}

	virtual void GetDynamicMeshElements(const TArray<const FSceneView*>& Views, const FSceneViewFamily& ViewFamily, uint32 VisibilityMap, FMeshElementCollector& Collector) const override
	{
		const FMatrix& M = GetLocalToWorld();
		const FVector Base = M.GetOrigin();
		const FVector X = M.GetUnitAxis(EAxis::X);
		const FVector Y = M.GetUnitAxis(EAxis::Y);
		const FVector Z = M.GetUnitAxis(EAxis::Z);
		for (int32 ViewIndex = 0; ViewIndex < Views.Num(); ++ViewIndex)
		{
			if (!(VisibilityMap & (1 << ViewIndex)))
			{
				continue;
			}
			FPrimitiveDrawInterface* PDI = Collector.GetPDI(ViewIndex);
			const uint8 Depth = static_cast<uint8>(GetDepthPriorityGroup(Views[ViewIndex]));
			// DrawWireCylinder's Z argument is the cylinder axis: the habitat's X.
			DrawWireCylinder(PDI, Base, Y, Z, X, FloorColor, FloorRadius, HalfLength, 64, Depth, 4.0f);
			// Rings every tenth of the length show the floor curving overhead.
			for (int32 Ring = 1; Ring < 10; ++Ring)
			{
				const FVector At = Base + X * (-HalfLength + 2.0 * HalfLength * Ring / 10.0);
				DrawCircle(PDI, At, Y, Z, FloorColor, FloorRadius, 64, Depth, 2.0f);
			}
			if (OuterRadius > FloorRadius)
			{
				DrawWireCylinder(PDI, Base, Y, Z, X, ReachColor, OuterRadius, HalfLength, 32, Depth, 1.0f);
			}
			if (CoreRadius > 0.0)
			{
				DrawWireCylinder(PDI, Base, Y, Z, X, ReachColor, CoreRadius, HalfLength, 16, Depth, 2.0f);
			}
			PDI->DrawLine(Base - X * HalfLength, Base + X * HalfLength, FloorColor, Depth, 4.0f);
		}
	}

	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
	{
		FPrimitiveViewRelevance Result;
		Result.bDrawRelevance = IsShown(View);
		Result.bDynamicRelevance = true;
		Result.bShadowRelevance = false;
		Result.bEditorPrimitiveRelevance = UseEditorCompositing(View);
		return Result;
	}

	virtual uint32 GetMemoryFootprint() const override { return sizeof(*this) + GetAllocatedSize(); }

private:
	double FloorRadius;
	double OuterRadius;
	double CoreRadius;
	double HalfLength;
	FLinearColor FloorColor;
	FLinearColor ReachColor;
};
} // namespace

URotatingHabitatShapeComponent::URotatingHabitatShapeComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	bHiddenInGame = true;
	bUseEditorCompositing = true;
	SetGenerateOverlapEvents(false);
	SetCastShadow(false);
	bIsEditorOnly = false;
}

FPrimitiveSceneProxy* URotatingHabitatShapeComponent::CreateSceneProxy()
{
	return new FRotatingHabitatShapeSceneProxy(this);
}

FBoxSphereBounds URotatingHabitatShapeComponent::CalcBounds(const FTransform& LocalToWorld) const
{
	const double R = FMath::Max(FloorRadius, OuterRadius);
	const FBox Local(FVector(-Length * 0.5, -R, -R), FVector(Length * 0.5, R, R));
	return FBoxSphereBounds(Local).TransformBy(LocalToWorld);
}
