#include "SurfRampContent.h"
#include "SurfRampBuildable.h"
#include "Unlocks/FGUnlockRecipe.h"
#include "Resources/FGItemDescriptor.h"
#include "FGCategory.h"
#include "FGSchematicManager.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "FGFactoryColoringTypes.h"

#define LOCTEXT_NAMESPACE "SurfRamps"

DEFINE_LOG_CATEGORY_STATIC(LogSurfRamps, Log, All);

namespace
{
	const TCHAR* const ConcretePath  = TEXT("/Game/FactoryGame/Resource/Parts/Cement/Desc_Cement.Desc_Cement_C");
	const TCHAR* const BuildGunPath  = TEXT("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun.BP_BuildGun_C");
	const TCHAR* const CategoryPath  = TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/BC_Organization.BC_Organization_C");
	const TCHAR* const ConcreteSwatchPath = TEXT("/Game/FactoryGame/Buildable/-Shared/Customization/Swatches/SwatchDesc_Concrete.SwatchDesc_Concrete_C");
	const TCHAR* const SmallIconPath = TEXT("/Game/FactoryGame/Buildable/Building/Catwalk/UI/IconDesc_CatwalkRamp_256.IconDesc_CatwalkRamp_256");
	const TCHAR* const BigIconPath   = TEXT("/Game/FactoryGame/Buildable/Building/Catwalk/UI/IconDesc_CatwalkRamp_512.IconDesc_CatwalkRamp_512");

	struct FSurfVariant
	{
		TSubclassOf<AFGBuildable> Buildable;
		TSubclassOf<USurfRampDescriptor> Descriptor;
		TSubclassOf<USurfRampRecipe> Recipe;
		FText Name;
		bool bOneSided;
	};

	TArray<FSurfVariant> Variants()
	{
		return {
			{ ASurfRamp_TwoSided_S::StaticClass(), UDesc_SurfRamp_TwoSided_S::StaticClass(), URecipe_SurfRamp_TwoSided_S::StaticClass(), LOCTEXT("RTwoS", "Small Ramp"), false },
			{ ASurfRamp_TwoSided_M::StaticClass(), UDesc_SurfRamp_TwoSided_M::StaticClass(), URecipe_SurfRamp_TwoSided_M::StaticClass(), LOCTEXT("RTwoM", "Medium Ramp"), false },
			{ ASurfRamp_TwoSided_L::StaticClass(), UDesc_SurfRamp_TwoSided_L::StaticClass(), URecipe_SurfRamp_TwoSided_L::StaticClass(), LOCTEXT("RTwoL", "Large Ramp"), false },
			{ ASurfRamp_OneSided_S::StaticClass(), UDesc_SurfRamp_OneSided_S::StaticClass(), URecipe_SurfRamp_OneSided_S::StaticClass(), LOCTEXT("ROneS", "Small Ramp"), true },
			{ ASurfRamp_OneSided_M::StaticClass(), UDesc_SurfRamp_OneSided_M::StaticClass(), URecipe_SurfRamp_OneSided_M::StaticClass(), LOCTEXT("ROneM", "Medium Ramp"), true },
			{ ASurfRamp_OneSided_L::StaticClass(), UDesc_SurfRamp_OneSided_L::StaticClass(), URecipe_SurfRamp_OneSided_L::StaticClass(), LOCTEXT("ROneL", "Large Ramp"), true },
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

void USurfRampSubCategory::Setup(const FText& DisplayName, float MenuPriority, UTexture2D* Icon)
{
	mDisplayName = DisplayName;
	mMenuPriority = MenuPriority;
	if (Icon)
	{
		mCategoryIcon.SetResourceObject(Icon);
		mCategoryIcon.ImageSize = FVector2D(64.0f, 64.0f);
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
	// Native CDOs are in the GC's "disregard" pool: their references are NOT scanned, so an object only
	// referenced from a CDO gets collected (that freed unlock crashed FG's FixupSave_FindBuiltByRecipe).
	Unlock->AddToRoot();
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
	UTexture2D* SmallIcon = LoadOrWarn<UTexture2D>(SmallIconPath, bOk);
	UTexture2D* BigIcon = LoadOrWarn<UTexture2D>(BigIconPath, bOk);
	const FSoftClassPath BuildGun(BuildGunPath);
	const TSubclassOf<UFGFactoryCustomizationDescriptor_Swatch> ConcreteSwatch =
		LoadClassOrWarn<UFGFactoryCustomizationDescriptor_Swatch>(ConcreteSwatchPath, bOk);
	// Same reason: these are only referenced from our native CDOs, so keep them alive explicitly.
	for (UObject* Obj : TArray<UObject*>{ Concrete.Get(), Category.Get(), SmallIcon, BigIcon, ConcreteSwatch.Get() })
	{
		if (Obj) { Obj->AddToRoot(); }
	}
	GetMutableDefault<USC_SurfRamps_TwoSided>()->Setup(LOCTEXT("SecTwo", "Surf Ramps (Two-Sided)"), 100.0f, SmallIcon);
	GetMutableDefault<USC_SurfRamps_OneSided>()->Setup(LOCTEXT("SecOne", "Surf Ramps (One-Sided)"), 101.0f, SmallIcon);

	TArray<TSubclassOf<UFGRecipe>> Recipes;
	float Priority = 0.0f;
	for (const FSurfVariant& V : Variants())
	{
		const TSubclassOf<UFGCategory> Section = V.bOneSided
			? TSubclassOf<UFGCategory>(USC_SurfRamps_OneSided::StaticClass())
			: TSubclassOf<UFGCategory>(USC_SurfRamps_TwoSided::StaticClass());
		V.Descriptor.GetDefaultObject()->Setup(V.Buildable, SmallIcon, BigIcon, Category, Section, Priority);
		V.Recipe.GetDefaultObject()->Setup(V.Name, V.Descriptor, Concrete, BuildGun);
		if (ConcreteSwatch)
		{
			CastChecked<ASurfRampBuildable>(V.Buildable->GetDefaultObject())->SetDefaultSwatchOverride(ConcreteSwatch);
		}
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

namespace
{
	// Registering a schematic only makes it exist; a free custom schematic still has to be granted.
	// The module runs early in world loading (the schematic manager / save may not be ready yet), so
	// retry on a timer until the manager exists, then grant it once (host only; skipped if owned).
	void GrantSurfRampsSchematic(TWeakObjectPtr<UWorld> WeakWorld, int32 TriesLeft)
	{
		UWorld* World = WeakWorld.Get();
		if (World == nullptr || World->GetNetMode() == NM_Client) { return; }
		AFGSchematicManager* Manager = AFGSchematicManager::Get(World);
		if (Manager == nullptr || !World->HasBegunPlay())
		{
			if (TriesLeft > 0)
			{
				FTimerHandle Handle;
				World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakWorld, TriesLeft]()
				{
					GrantSurfRampsSchematic(WeakWorld, TriesLeft - 1);
				}), 1.0f, false);
			}
			else
			{
				UE_LOG(LogSurfRamps, Error, TEXT("[Surf] Schematic manager never became available; Surf Ramps not unlocked."));
			}
			return;
		}
		const TSubclassOf<UFGSchematic> Schematic = USchematic_SurfRamps::StaticClass();
		if (!Manager->IsSchematicPurchased(Schematic))
		{
			Manager->GiveAccessToSchematic(Schematic, nullptr,
				ESchematicUnlockFlags::Force | ESchematicUnlockFlags::SuppressNarrativeMessages);
			UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Granted the Surf Ramps schematic."));
		}
		else
		{
			UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Surf Ramps schematic already unlocked."));
		}
	}
}

void USurfRampsGameWorldModule::DispatchLifecycleEvent(ELifecyclePhase Phase)
{
	if (Phase == ELifecyclePhase::CONSTRUCTION)
	{
		SurfRampContent::InitContentDefaults(); // before SML registers mSchematics (INITIALIZATION)
	}
	Super::DispatchLifecycleEvent(Phase);
	if (Phase == ELifecyclePhase::POST_INITIALIZATION)
	{
		// Give the save a moment to load before checking/granting the free schematic.
		if (UWorld* World = GetWorld())
		{
			const TWeakObjectPtr<UWorld> WeakWorld(World);
			FTimerHandle Handle;
			World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakWorld]()
			{
				GrantSurfRampsSchematic(WeakWorld, 30);
			}), 2.0f, false);
		}
	}
}

#undef LOCTEXT_NAMESPACE


UMaterialInterface* SurfRampContent::GetRampMaterial()
{
	static UMaterialInterface* Material = nullptr;
	static bool bTried = false;
	if (!bTried)
	{
		bTried = true;
		Material = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/FactoryGame/Buildable/Building/Foundation/ConcreteSet/MI_Ramp_Concrete.MI_Ramp_Concrete"));
		if (Material)
		{
			Material->AddToRoot(); // only referenced from code / our meshes: keep it alive
		}
		else
		{
			UE_LOG(LogSurfRamps, Warning, TEXT("[Surf] MI_Ramp_Concrete not found; using the default material."));
		}
	}
	return Material ? Material : UMaterial::GetDefaultMaterial(MD_Surface);
}
