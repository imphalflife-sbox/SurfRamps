#include "SurfRampContent.h"
#include "SurfRampBuildable.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Resources/FGItemDescriptor.h"
#include "FGCategory.h"
#include "Engine/Texture2D.h"

#define LOCTEXT_NAMESPACE "SurfRamps"

DEFINE_LOG_CATEGORY_STATIC(LogSurfRamps, Log, All);

namespace
{
	const TCHAR* const ConcretePath  = TEXT("/Game/FactoryGame/Resource/Parts/Cement/Desc_Cement.Desc_Cement_C");
	const TCHAR* const BuildGunPath  = TEXT("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun.BP_BuildGun_C");
	const TCHAR* const CategoryPath  = TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/BC_Organization.BC_Organization_C");
	const TCHAR* const SubCatPath    = TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/Sub_Organisation/SC_Ramps.SC_Ramps_C");
	const TCHAR* const SmallIconPath = TEXT("/Game/FactoryGame/Buildable/Building/Catwalk/UI/IconDesc_CatwalkRamp_256.IconDesc_CatwalkRamp_256");
	const TCHAR* const BigIconPath   = TEXT("/Game/FactoryGame/Buildable/Building/Catwalk/UI/IconDesc_CatwalkRamp_512.IconDesc_CatwalkRamp_512");

	struct FSurfVariant
	{
		TSubclassOf<AFGBuildable> Buildable;
		TSubclassOf<USurfRampDescriptor> Descriptor;
		TSubclassOf<USurfRampRecipe> Recipe;
		FText Name;
	};

	TArray<FSurfVariant> Variants()
	{
		return {
			{ ASurfRamp_TwoSided_S::StaticClass(), UDesc_SurfRamp_TwoSided_S::StaticClass(), URecipe_SurfRamp_TwoSided_S::StaticClass(), LOCTEXT("RTwoS", "Surf Ramp (Two-Sided, Small)") },
			{ ASurfRamp_TwoSided_M::StaticClass(), UDesc_SurfRamp_TwoSided_M::StaticClass(), URecipe_SurfRamp_TwoSided_M::StaticClass(), LOCTEXT("RTwoM", "Surf Ramp (Two-Sided, Medium)") },
			{ ASurfRamp_TwoSided_L::StaticClass(), UDesc_SurfRamp_TwoSided_L::StaticClass(), URecipe_SurfRamp_TwoSided_L::StaticClass(), LOCTEXT("RTwoL", "Surf Ramp (Two-Sided, Large)") },
			{ ASurfRamp_OneSided_S::StaticClass(), UDesc_SurfRamp_OneSided_S::StaticClass(), URecipe_SurfRamp_OneSided_S::StaticClass(), LOCTEXT("ROneS", "Surf Ramp (One-Sided, Small)") },
			{ ASurfRamp_OneSided_M::StaticClass(), UDesc_SurfRamp_OneSided_M::StaticClass(), URecipe_SurfRamp_OneSided_M::StaticClass(), LOCTEXT("ROneM", "Surf Ramp (One-Sided, Medium)") },
			{ ASurfRamp_OneSided_L::StaticClass(), UDesc_SurfRamp_OneSided_L::StaticClass(), URecipe_SurfRamp_OneSided_L::StaticClass(), LOCTEXT("ROneL", "Surf Ramp (One-Sided, Large)") },
		};
	}

	template <typename T>
	T* LoadOrWarn(const TCHAR* Path, bool& bOk)
	{
		T* Obj = LoadObject<T>(nullptr, Path);
		if (Obj == nullptr)
		{
			UE_LOG(LogSurfRamps, Error, TEXT("[Surf] Could not load %s"), Path);
			bOk = false;
		}
		return Obj;
	}

	template <typename T>
	TSubclassOf<T> LoadClassOrWarn(const TCHAR* Path, bool& bOk)
	{
		UClass* Cls = LoadClass<T>(nullptr, Path);
		if (Cls == nullptr)
		{
			UE_LOG(LogSurfRamps, Error, TEXT("[Surf] Could not load class %s"), Path);
			bOk = false;
		}
		return Cls;
	}
}

void USurfRampDescriptor::Setup(TSubclassOf<AFGBuildable> Buildable, UTexture2D* SmallIcon, UTexture2D* BigIcon,
	TSubclassOf<UFGCategory> Category, TSubclassOf<UFGCategory> SubCategory, float MenuPriority)
{
	mBuildableClass = Buildable;
	mSmallIcon = SmallIcon;
	mPersistentBigIcon = BigIcon;
	mCategory = Category;
	mSubCategories.Reset();
	if (SubCategory) { mSubCategories.Add(SubCategory); }
	mMenuPriority = MenuPriority;
}

void USurfRampRecipe::Setup(const FText& DisplayName, TSubclassOf<UFGItemDescriptor> Product, TSubclassOf<UFGItemDescriptor> Concrete,
	const FSoftClassPath& BuildGun)
{
	mDisplayName = DisplayName;
	// One Concrete per "unit"; the hologram's cost multiplier scales it by segment length and size.
	mIngredients = { FItemAmount(Concrete, 1) };
	mProduct = { FItemAmount(Product, 1) };
	mProducedIn = { TSoftClassPtr<UObject>(BuildGun) };
}

void USchematic_SurfRamps::Setup(const TArray<TSubclassOf<UFGRecipe>>& Recipes)
{
	mType = ESchematicType::EST_Custom;
	mDisplayName = LOCTEXT("Schematic", "Surf Ramps");
	mTechTier = 0;
	mCost.Reset();
	USurfRampUnlockRecipe* Unlock = NewObject<USurfRampUnlockRecipe>(this, TEXT("UnlockSurfRamps"));
	Unlock->SetRecipes(Recipes);
	mUnlocks = { Unlock };
}

bool SurfRampContent::InitContentDefaults()
{
	static bool bDone = false;
	static bool bResult = false;
	if (bDone) { return bResult; }
	bDone = true;

	bool bOk = true;
	const TSubclassOf<UFGItemDescriptor> Concrete = LoadClassOrWarn<UFGItemDescriptor>(ConcretePath, bOk);
	const TSubclassOf<UFGCategory> Category = LoadClassOrWarn<UFGCategory>(CategoryPath, bOk);
	const TSubclassOf<UFGCategory> SubCategory = LoadClassOrWarn<UFGCategory>(SubCatPath, bOk);
	UTexture2D* SmallIcon = LoadOrWarn<UTexture2D>(SmallIconPath, bOk);
	UTexture2D* BigIcon = LoadOrWarn<UTexture2D>(BigIconPath, bOk);
	const FSoftClassPath BuildGun(BuildGunPath);

	TArray<TSubclassOf<UFGRecipe>> Recipes;
	float Priority = 0.0f;
	for (const FSurfVariant& V : Variants())
	{
		V.Descriptor.GetDefaultObject()->Setup(V.Buildable, SmallIcon, BigIcon, Category, SubCategory, Priority);
		V.Recipe.GetDefaultObject()->Setup(V.Name, V.Descriptor, Concrete, BuildGun);
		Recipes.Add(V.Recipe);
		Priority += 1.0f;
	}
	GetMutableDefault<USchematic_SurfRamps>()->Setup(Recipes);

	UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Content defaults initialised (%d recipes, assets ok=%d)"), Recipes.Num(), bOk ? 1 : 0);
	bResult = bOk;
	return bOk;
}

USurfRampsGameWorldModule::USurfRampsGameWorldModule()
{
	bRootModule = true;
	mSchematics.Add(USchematic_SurfRamps::StaticClass());
}

void USurfRampsGameWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	if (Phase == ELifecyclePhase::CONSTRUCTION)
	{
		SurfRampContent::InitContentDefaults(); // before SML registers mSchematics (INITIALIZATION)
	}
	Super::DispatchLifecycleEvent(Phase);
}

#undef LOCTEXT_NAMESPACE
