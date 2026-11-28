#include "SurfRampBuildable.h"
#include "SurfRamps.h"
#include "SurfRampHologram.h"
#include "SurfRampContent.h"
#include "FGSwatchGroup.h"
#include "ProceduralMeshComponent.h"
#include "Materials/Material.h"
#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "SurfRamps"

using namespace SurfRampGeometry;

ASurfRampBuildable::ASurfRampBuildable(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	mRampMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("RampMesh"));
	if (RootComponent)
	{
		mRampMesh->SetupAttachment(RootComponent);
	}
	else
	{
		SetRootComponent(mRampMesh);
	}
	SetupRampMeshComponent(mRampMesh, true);

	// Paintable with the standard swatches, like other FG structures.
	mAllowColoring = true;
	mAllowPatterning = false;
	mSwatchGroup = UFGSwatchGroup_FicsitFoundation::StaticClass(); // defaults like FICSIT foundations (the default material set)
}

void ASurfRampBuildable::SetupRampMeshComponent(UProceduralMeshComponent* Mesh, bool bCollision)
{
	if (Mesh == nullptr) { return; }
	// Collide against the exact render triangles (one welded trimesh), as proven by the spike.
	Mesh->bUseComplexAsSimpleCollision = true;
	Mesh->bUseAsyncCooking = false;
	Mesh->SetCanEverAffectNavigation(false);
	if (bCollision)
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Mesh->SetCollisionObjectType(ECC_WorldStatic);
		// Block everything: HL's surf floor trace uses ECC_Visibility, the player capsule uses Pawn.
		Mesh->SetCollisionResponseToAllChannels(ECR_Block);
		// A surf ramp is never a floor: no landing on faces, ridge or joins.
		Mesh->SetWalkableSlopeOverride(FWalkableSlopeOverride(WalkableSlope_Unwalkable, 0.0f));
	}
	else
	{
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void ASurfRampBuildable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ASurfRampBuildable, mP0);
	DOREPLIFETIME(ASurfRampBuildable, mT0);
	DOREPLIFETIME(ASurfRampBuildable, mP1);
	DOREPLIFETIME(ASurfRampBuildable, mT1);
	DOREPLIFETIME(ASurfRampBuildable, mStartUp);
	DOREPLIFETIME(ASurfRampBuildable, mRoll0);
	DOREPLIFETIME(ASurfRampBuildable, mRoll1);
	DOREPLIFETIME(ASurfRampBuildable, mMirrored);
	DOREPLIFETIME(ASurfRampBuildable, mMaterialSet);
}

void ASurfRampBuildable::BeginPlay()
{
	Super::BeginPlay();
	RebuildMesh();
	UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Ramp %s BeginPlay (material set %s)"), *GetName(), *GetNameSafe(mCustomizationData.MaterialDesc));
}

void ASurfRampBuildable::EndPlay(const EEndPlayReason::Type Reason)
{
	UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Ramp %s EndPlay (reason %d)"), *GetName(), int32(Reason));
	Super::EndPlay(Reason);
}

void ASurfRampBuildable::PlayBuildEffect()
{
	UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Ramp %s PlayBuildEffect"), *GetName());
	Super::PlayBuildEffect();
}

void ASurfRampBuildable::OnBuildEffectFinished()
{
	UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Ramp %s build effect finished"), *GetName());
	Super::OnBuildEffectFinished();
}

void ASurfRampBuildable::OnRep_MaterialSet()
{
	ApplyCustomizationData_Native(mCustomizationData);
}

void ASurfRampBuildable::SetMaterialSet(TSubclassOf<UFGFactoryCustomizationDescriptor_Material> Desc)
{
	mMaterialSet = Desc;
	mCustomizationData.MaterialDesc = Desc; // what FG saves/samples, though FG may overwrite it (hover restore)
	ApplyCustomizationData_Native(mCustomizationData);
	ForceNetUpdate();
}

void ASurfRampBuildable::ShowPaintPreview(TSubclassOf<UFGFactoryCustomizationDescriptor_Material> Desc)
{
	if (mRampMesh == nullptr) { return; }
	static int32 Logged = 0;
	if (Logged < 4)
	{
		++Logged;
		UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Paint preview on %s (%s): visible %d, hidden in game %d, main pass %d, material %s, actor hidden %d"),
			*GetName(), *GetNameSafe(Desc), mRampMesh->IsVisible() ? 1 : 0, mRampMesh->bHiddenInGame ? 1 : 0,
			mRampMesh->bRenderInMainPass ? 1 : 0, *GetNameSafe(mRampMesh->GetMaterial(0)), IsHidden() ? 1 : 0);
	}
	if (Desc == nullptr || SurfRampContent::IsInvisibleMaterialDesc(Desc)) { return; }
	mPaintPreviewDesc = Desc;
	SetActorHiddenInGame(false);
	mRampMesh->SetHiddenInGame(false);
	mRampMesh->SetVisibility(true);
	mRampMesh->SetRenderInMainPass(true);
	if (mVisualMaterialDesc != Desc) { RebuildVisual(Desc); }
	mRampMesh->SetMaterial(0, SurfRampContent::GetRampMaterial(Desc));
	ApplyRealPrimitiveData();
}

void ASurfRampBuildable::OnRep_Segment()
{
	RebuildMesh();
}

FRampShape ASurfRampBuildable::GetShape() const
{
	FRampShape Shape;
	Shape.bOneSided = mOneSided;
	Shape.FaceAngleDeg = mFaceAngleDeg;
	Shape.Height = mProfileHeight;
	Shape.bMirrored = mMirrored;
	return Shape;
}

FSegment ASurfRampBuildable::GetLocalSegment() const
{
	FSegment S;
	S.P0 = mP0;
	S.T0 = mT0;
	S.P1 = mP1;
	S.T1 = mT1;
	S.StartUp = mStartUp;
	S.Roll0Deg = mRoll0;
	S.Roll1Deg = mRoll1;
	return S;
}

void ASurfRampBuildable::SetSegment(const FSegment& WorldSeg, bool bMirrored)
{
	const FTransform& X = GetActorTransform();
	mP0 = X.InverseTransformPosition(WorldSeg.P0);
	mP1 = X.InverseTransformPosition(WorldSeg.P1);
	mT0 = X.InverseTransformVectorNoScale(WorldSeg.T0);
	mT1 = X.InverseTransformVectorNoScale(WorldSeg.T1);
	mStartUp = X.InverseTransformVectorNoScale(WorldSeg.StartUp);
	mRoll0 = WorldSeg.Roll0Deg;
	mRoll1 = WorldSeg.Roll1Deg;
	mMirrored = bMirrored;
	if (HasActorBegunPlay())
	{
		RebuildMesh();
	}
}

FSegment ASurfRampBuildable::GetWorldSegment() const
{
	const FTransform& X = GetActorTransform();
	FSegment S = GetLocalSegment();
	S.P0 = X.TransformPosition(S.P0);
	S.P1 = X.TransformPosition(S.P1);
	S.T0 = X.TransformVectorNoScale(S.T0);
	S.T1 = X.TransformVectorNoScale(S.T1);
	S.StartUp = X.TransformVectorNoScale(S.StartUp);
	return S;
}

FSegmentEnd ASurfRampBuildable::GetOpenEnd(bool bEnd) const
{
	const FSegment S = GetWorldSegment();
	return bEnd ? GetSegmentEnd(S) : ReverseStart(S);
}

void ASurfRampBuildable::ApplyCustomizationData_Native(const FFactoryCustomizationData& CustomizationData)
{
	Super::ApplyCustomizationData_Native(CustomizationData);
	if (mRampMesh == nullptr) { return; }
	// The chosen material set: texture only, the shape never changes. The paint gun's hover hides the target
	// ("invisible" set) to show its own preview copy of the static meshes; ramps preview themselves instead.
	// A painted set (mMaterialSet) wins over the data, which the hover overwrites and restores.
	TSubclassOf<UFGFactoryCustomizationDescriptor_Material> Shown = CustomizationData.MaterialDesc;
	const bool bHoverPreview = SurfRampContent::IsInvisibleMaterialDesc(Shown);
	if (bHoverPreview)
	{
		Shown = mPaintPreviewDesc ? mPaintPreviewDesc : mVisualMaterialDesc;
	}
	else if (mMaterialSet)
	{
		Shown = mMaterialSet;
	}
	else if (!mHasRenderedMaterial || mRenderedMaterialDesc != Shown)
	{
		UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Ramp %s material set: %s -> %s"), *GetName(),
			mHasRenderedMaterial ? *GetNameSafe(mRenderedMaterialDesc) : TEXT("(none)"), *GetNameSafe(Shown));
		mHasRenderedMaterial = true;
		mRenderedMaterialDesc = Shown;
	}
	if (mVisualMaterialDesc != Shown) { RebuildVisual(Shown); }
	mRampMesh->SetMaterial(0, SurfRampContent::GetRampMaterial(Shown));
	// The hover's "invisible" data also hides the mesh through its primitive data (FG's materials read it):
	// keep the ramp's real colours while previewing.
	if (bHoverPreview)
	{
		static int32 Logged = 0;
		if (Logged < 2)
		{
			++Logged;
			FString Hover, Real;
			for (float F : CustomizationData.Data) { Hover += FString::Printf(TEXT("%.2f "), F); }
			for (float F : mRealPrimitiveData) { Real += FString::Printf(TEXT("%.2f "), F); }
			UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Hover data on %s: [%s] vs real [%s]"), *GetName(), *Hover, *Real);
		}
	}
	else
	{
		mRealPrimitiveData = CustomizationData.Data;
	}
	ApplyRealPrimitiveData();
}

void ASurfRampBuildable::ApplyRealPrimitiveData()
{
	if (mRampMesh == nullptr) { return; }
	for (int32 i = 0; i < mRealPrimitiveData.Num(); ++i)
	{
		mRampMesh->SetCustomPrimitiveDataFloat(i, mRealPrimitiveData[i]);
	}
}

int32 ASurfRampBuildable::GetDismantleRefundReturnsMultiplier() const
{
	return CostUnits(SegmentLength(GetLocalSegment()), mProfileHeight);
}

TArray<FProcMeshTangent> ASurfRampBuildable::ToProcTangents(const FMeshData& Mesh)
{
	TArray<FProcMeshTangent> Out;
	Out.Reserve(Mesh.Tangents.Num());
	for (const FVector& T : Mesh.Tangents) { Out.Add(FProcMeshTangent(T, false)); }
	return Out;
}

FMeshData ASurfRampBuildable::BuildMeshFromState(const FSegment& LocalSeg, const FRampShape& Shape)
{
	return MakeRampMesh(Shape, LocalSeg);
}

void ASurfRampBuildable::RebuildMesh()
{
	if (mRampMesh == nullptr) { return; }
	// Section 0: what you see (trim-sheet mapped, finer quads), no collision.
	// Section 1: what you surf on (the smooth welded sweep), collision only, hidden.
	const FMeshData Collision = BuildMeshFromState(GetLocalSegment(), GetShape());
	const TArray<FLinearColor> NoColors;
	mRampMesh->ClearAllMeshSections();
	mRampMesh->CreateMeshSection_LinearColor(1, Collision.Vertices, Collision.Triangles, Collision.Normals, Collision.UVs,
		NoColors, ToProcTangents(Collision), /*bCreateCollision*/ true);
	mRampMesh->SetMeshSectionVisible(1, false);
	RebuildVisual(mCustomizationData.MaterialDesc);
	// Re-apply paint (custom primitive data lives on the component, but keep it in sync after a rebuild).
	ApplyCustomizationData_Native(mCustomizationData);
}

void ASurfRampBuildable::RebuildVisual(TSubclassOf<UFGFactoryCustomizationDescriptor_Material> MaterialDesc)
{
	if (mRampMesh == nullptr) { return; }
	// Section 0: what you see (trim-sheet mapped for this material set, finer quads), no collision.
	const FMeshData Visual = MakeRampVisualMesh(GetShape(), GetLocalSegment(), SurfRampContent::GetRampLayout(MaterialDesc));
	mRampMesh->CreateMeshSection_LinearColor(0, Visual.Vertices, Visual.Triangles, Visual.Normals, Visual.UVs,
		TArray<FLinearColor>(), ToProcTangents(Visual), /*bCreateCollision*/ false);
	mVisualMaterialDesc = MaterialDesc;
	mRampMesh->SetMaterial(0, SurfRampContent::GetRampMaterial(MaterialDesc));
}

// --- Variants ------------------------------------------------------------------------------------

#define SURF_RAMP_VARIANT(Class, bOne, Height, Name, Desc) \
	Class::Class(const FObjectInitializer& OI) : Super(OI) \
	{ \
		mOneSided = bOne; \
		mProfileHeight = Height; \
		mDisplayName = Name; \
		mDescription = Desc; \
		mHologramClass = ASurfRampHologram::StaticClass(); \
	}

SURF_RAMP_VARIANT(ASurfRamp_TwoSided_S, false, 200.0f, LOCTEXT("TwoS", "Small Ramp"),  LOCTEXT("TwoSD", "A 2 m two-sided surf ramp. Draw it like a pipe, straight into the air."))
SURF_RAMP_VARIANT(ASurfRamp_TwoSided_M, false, 400.0f, LOCTEXT("TwoM", "Medium Ramp"), LOCTEXT("TwoMD", "A 4 m two-sided surf ramp. Draw it like a pipe, straight into the air."))
SURF_RAMP_VARIANT(ASurfRamp_TwoSided_L, false, 800.0f, LOCTEXT("TwoL", "Large Ramp"),  LOCTEXT("TwoLD", "An 8 m two-sided surf ramp. Draw it like a pipe, straight into the air."))
SURF_RAMP_VARIANT(ASurfRamp_OneSided_S, true,  200.0f, LOCTEXT("OneS", "Small Ramp"),  LOCTEXT("OneSD", "A 2 m one-sided surf ramp with a flat back for walls."))
SURF_RAMP_VARIANT(ASurfRamp_OneSided_M, true,  400.0f, LOCTEXT("OneM", "Medium Ramp"), LOCTEXT("OneMD", "A 4 m one-sided surf ramp with a flat back for walls."))
SURF_RAMP_VARIANT(ASurfRamp_OneSided_L, true,  800.0f, LOCTEXT("OneL", "Large Ramp"),  LOCTEXT("OneLD", "An 8 m one-sided surf ramp with a flat back for walls."))

#undef SURF_RAMP_VARIANT
#undef LOCTEXT_NAMESPACE
