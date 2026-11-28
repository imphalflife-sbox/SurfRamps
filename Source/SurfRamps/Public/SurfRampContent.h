#pragma once

#include "CoreMinimal.h"
#include "Resources/FGBuildingDescriptor.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "Module/GameWorldModule.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "FGBuildSubCategory.h"
#include "SurfRampGeometry.h"
#include "FGCustomizationRecipe.h"
#include "SurfRampContent.generated.h"

class UMaterialInterface;

/**
 * Build-menu content, all in C++ (no editor assets): six building descriptors + recipes, one free
 * schematic, and the mod's native root game-world module that registers it. FG asset references
 * (Concrete, build gun, menu category, placeholder icon) are resolved at the module's CONSTRUCTION
 * phase via SurfRampContent::InitContentDefaults(), before SML registers the schematic.
 */

/** Our own build-menu sections (in the Foundations tab): one-sided ramps, two-sided ramps, boosters. */
UCLASS(Abstract)
class SURFRAMPS_API USurfRampSubCategory : public UFGBuildSubCategory
{
	GENERATED_BODY()
public:
	void Setup(const FText& DisplayName, float MenuPriority, UTexture2D* Icon);
};

UCLASS() class SURFRAMPS_API USC_SurfRamps_OneSided : public USurfRampSubCategory { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API USC_SurfRamps_TwoSided : public USurfRampSubCategory { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API USC_SurfBoosters : public USurfRampSubCategory { GENERATED_BODY() };

UCLASS(Abstract)
class SURFRAMPS_API USurfRampDescriptor : public UFGBuildingDescriptor
{
	GENERATED_BODY()
public:
	void Setup(TSubclassOf<AFGBuildable> Buildable, UTexture2D* SmallIcon, UTexture2D* BigIcon,
		TSubclassOf<UFGCategory> Category, TSubclassOf<UFGCategory> SubCategory, float MenuPriority);
};

UCLASS() class SURFRAMPS_API UDesc_SurfRamp_TwoSided_S : public USurfRampDescriptor { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API UDesc_SurfRamp_TwoSided_M : public USurfRampDescriptor { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API UDesc_SurfRamp_TwoSided_L : public USurfRampDescriptor { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API UDesc_SurfRamp_OneSided_S : public USurfRampDescriptor { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API UDesc_SurfRamp_OneSided_M : public USurfRampDescriptor { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API UDesc_SurfRamp_OneSided_L : public USurfRampDescriptor { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API UDesc_SurfBooster_Mk1 : public USurfRampDescriptor { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API UDesc_SurfBooster_Mk2 : public USurfRampDescriptor { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API UDesc_SurfBooster_Mk3 : public USurfRampDescriptor { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API UDesc_SurfBooster_Mk4 : public USurfRampDescriptor { GENERATED_BODY() };

UCLASS(Abstract)
class SURFRAMPS_API USurfRampRecipe : public UFGRecipe
{
	GENERATED_BODY()
public:
	void Setup(const FText& DisplayName, TSubclassOf<UFGItemDescriptor> Product, TSubclassOf<UFGItemDescriptor> Concrete,
		const FSoftClassPath& BuildGun);
	/** The paint gun only offers material sets for buildables whose recipe names its current material set. */
	void SetMaterialCustomizationRecipe(TSubclassOf<UFGCustomizationRecipe> InRecipe) { mMaterialCustomizationRecipe = InRecipe; }
	/** Boosters: the ingredients of a vanilla recipe (a belt tier), per unit of the cost multiplier. */
	void SetupWithIngredients(const FText& DisplayName, TSubclassOf<UFGItemDescriptor> Product, const TArray<FItemAmount>& Ingredients,
		const FSoftClassPath& BuildGun);
};

UCLASS() class SURFRAMPS_API URecipe_SurfRamp_TwoSided_S : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfRamp_TwoSided_M : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfRamp_TwoSided_L : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfRamp_OneSided_S : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfRamp_OneSided_M : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfRamp_OneSided_L : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfBooster_Mk1 : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfBooster_Mk2 : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfBooster_Mk3 : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfBooster_Mk4 : public USurfRampRecipe { GENERATED_BODY() };

/** UFGUnlockRecipe::Init is editor-only (WITH_EDITORONLY_DATA); this sets the recipes in any build. */
UCLASS()
class SURFRAMPS_API USurfRampUnlockRecipe : public UFGUnlockRecipe
{
	GENERATED_BODY()
public:
	void SetRecipes(const TArray<TSubclassOf<UFGRecipe>>& Recipes) { mRecipes = Recipes; }
};

UCLASS()
class SURFRAMPS_API USchematic_SurfRamps : public UFGSchematic
{
	GENERATED_BODY()
public:
	void Setup(const FText& DisplayName, const TArray<TSubclassOf<UFGRecipe>>& Recipes);
};

/** One per booster tier, granted once the vanilla belt of that tier is unlocked. */
UCLASS() class SURFRAMPS_API USchematic_SurfBooster_Mk1 : public USchematic_SurfRamps { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API USchematic_SurfBooster_Mk2 : public USchematic_SurfRamps { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API USchematic_SurfBooster_Mk3 : public USchematic_SurfRamps { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API USchematic_SurfBooster_Mk4 : public USchematic_SurfRamps { GENERATED_BODY() };

UCLASS()
class SURFRAMPS_API USurfRampsGameWorldModule : public UGameWorldModule
{
	GENERATED_BODY()
public:
	USurfRampsGameWorldModule();
	virtual void DispatchLifecycleEvent(ELifecyclePhase Phase) override;
};

namespace SurfRampContent
{
	/** Fill the content CDOs (idempotent). Returns false and logs if an FG asset couldn't be found. */
	bool InitContentDefaults();

	/** Add the ramps to FG's foundation material descriptors (customizer material sets). */
	void RegisterMaterialSets();

	/**
	 * The ramp surface material for a foundation material set (the customizer's MaterialDesc): FG's ramp
	 * material of that set (FICSIT when null/unknown), rooted; the engine default if FG content is missing.
	 */
	UMaterialInterface* GetRampMaterial(TSubclassOf<class UFGFactoryCustomizationDescriptor_Material> MaterialDesc = nullptr);

	/** The trim-sheet layout of that set's ramp texture (texture coordinates only; the shape never changes). */
	SurfRampGeometry::FTrimLayout GetRampLayout(TSubclassOf<class UFGFactoryCustomizationDescriptor_Material> MaterialDesc = nullptr);

	/** FG's MaterialDesc_Invisible: the paint gun hides its hover target with it. */
	inline bool IsInvisibleMaterialDesc(const UClass* MaterialDesc)
	{
		return MaterialDesc != nullptr && MaterialDesc->GetFName() == FName(TEXT("MaterialDesc_Invisible_C"));
	}
}
