#include "SurfRampBuildable.h"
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
	mSwatchGroup = UFGSwatchGroup_ConcreteFoundation::StaticClass(); // defaults like concrete foundations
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
}

void ASurfRampBuildable::BeginPlay()
{
	Super::BeginPlay();
	RebuildMesh();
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
	for (int32 i = 0; i < CustomizationData.Data.Num(); ++i)
	{
		mRampMesh->SetCustomPrimitiveDataFloat(i, CustomizationData.Data[i]);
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
	const FMeshData Visual = MakeRampVisualMesh(GetShape(), GetLocalSegment());
	const FMeshData Collision = BuildMeshFromState(GetLocalSegment(), GetShape());
	const TArray<FLinearColor> NoColors;
	mRampMesh->ClearAllMeshSections();
	mRampMesh->CreateMeshSection_LinearColor(0, Visual.Vertices, Visual.Triangles, Visual.Normals, Visual.UVs,
		NoColors, ToProcTangents(Visual), /*bCreateCollision*/ false);
	mRampMesh->CreateMeshSection_LinearColor(1, Collision.Vertices, Collision.Triangles, Collision.Normals, Collision.UVs,
		NoColors, ToProcTangents(Collision), /*bCreateCollision*/ true);
	mRampMesh->SetMeshSectionVisible(1, false);
	mRampMesh->SetMaterial(0, SurfRampContent::GetRampMaterial());
	// Re-apply paint (custom primitive data lives on the component, but keep it in sync after a rebuild).
	ApplyCustomizationData_Native(mCustomizationData);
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
