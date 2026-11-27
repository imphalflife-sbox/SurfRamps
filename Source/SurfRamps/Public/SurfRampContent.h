#pragma once

#include "CoreMinimal.h"
#include "Resources/FGBuildingDescriptor.h"
#include "FGRecipe.h"
#include "FGSchematic.h"
#include "Module/GameWorldModule.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "FGBuildSubCategory.h"
#include "SurfRampContent.generated.h"

class UMaterialInterface;

/**
 * Build-menu content, all in C++ (no editor assets): six building descriptors + recipes, one free
 * schematic, and the mod's native root game-world module that registers it. FG asset references
 * (Concrete, build gun, menu category, placeholder icon) are resolved at the module's CONSTRUCTION
 * phase via SurfRampContent::InitContentDefaults(), before SML registers the schematic.
 */

/** Our own build-menu sections (under Organization): one for one-sided, one for two-sided ramps. */
UCLASS(Abstract)
class SURFRAMPS_API USurfRampSubCategory : public UFGBuildSubCategory
{
	GENERATED_BODY()
public:
	void Setup(const FText& DisplayName, float MenuPriority, UTexture2D* Icon);
};

UCLASS() class SURFRAMPS_API USC_SurfRamps_OneSided : public USurfRampSubCategory { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API USC_SurfRamps_TwoSided : public USurfRampSubCategory { GENERATED_BODY() };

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

UCLASS(Abstract)
class SURFRAMPS_API USurfRampRecipe : public UFGRecipe
{
	GENERATED_BODY()
public:
	void Setup(const FText& DisplayName, TSubclassOf<UFGItemDescriptor> Product, TSubclassOf<UFGItemDescriptor> Concrete,
		const FSoftClassPath& BuildGun);
};

UCLASS() class SURFRAMPS_API URecipe_SurfRamp_TwoSided_S : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfRamp_TwoSided_M : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfRamp_TwoSided_L : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfRamp_OneSided_S : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfRamp_OneSided_M : public USurfRampRecipe { GENERATED_BODY() };
UCLASS() class SURFRAMPS_API URecipe_SurfRamp_OneSided_L : public USurfRampRecipe { GENERATED_BODY() };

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
	void Setup(const TArray<TSubclassOf<UFGRecipe>>& Recipes);
};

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

	/** The ramp surface material: FG's concrete ramp material (rooted), or the engine default. */
	UMaterialInterface* GetRampMaterial();
}
