#include "SurfRampContent.h"
#include "SurfRampBuildable.h"
#include "SurfBoosterBuildable.h"
#include "FGRecipeManager.h"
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

#include "SurfRamps.h"

namespace
{
	const TCHAR* const ConcretePath  = TEXT("/Game/FactoryGame/Resource/Parts/Cement/Desc_Cement.Desc_Cement_C");
	const TCHAR* const BuildGunPath  = TEXT("/Game/FactoryGame/Equipment/BuildGun/BP_BuildGun.BP_BuildGun_C");
	const TCHAR* const CategoryPath  = TEXT("/Game/FactoryGame/Interface/UI/InGame/BuildMenu/BuildCategories/BC_Organization.BC_Organization_C");
	const TCHAR* const SmallIconPath = TEXT("/Game/FactoryGame/Buildable/Building/Catwalk/UI/IconDesc_CatwalkRamp_256.IconDesc_CatwalkRamp_256");
	const TCHAR* const BigIconPath   = TEXT("/Game/FactoryGame/Buildable/Building/Catwalk/UI/IconDesc_CatwalkRamp_512.IconDesc_CatwalkRamp_512");

	struct FSurfVariant
	{
		TSubclassOf<AFGBuildable> Buildable;
		TSubclassOf<USurfRampDescriptor> Descriptor;
		TSubclassOf<USurfRampRecipe> Recipe;
		FText Name;
		bool bOneSided;
		const TCHAR* Icon; // /SurfRamps/Icons/IconDesc_SurfRamp_<Icon>_256|512
	};

	TArray<FSurfVariant> Variants()
	{
		return {
			{ ASurfRamp_TwoSided_S::StaticClass(), UDesc_SurfRamp_TwoSided_S::StaticClass(), URecipe_SurfRamp_TwoSided_S::StaticClass(), LOCTEXT("RTwoS", "Small Ramp"), false, TEXT("TwoSided_S") },
			{ ASurfRamp_TwoSided_M::StaticClass(), UDesc_SurfRamp_TwoSided_M::StaticClass(), URecipe_SurfRamp_TwoSided_M::StaticClass(), LOCTEXT("RTwoM", "Medium Ramp"), false, TEXT("TwoSided_M") },
			{ ASurfRamp_TwoSided_L::StaticClass(), UDesc_SurfRamp_TwoSided_L::StaticClass(), URecipe_SurfRamp_TwoSided_L::StaticClass(), LOCTEXT("RTwoL", "Large Ramp"), false, TEXT("TwoSided_L") },
			{ ASurfRamp_OneSided_S::StaticClass(), UDesc_SurfRamp_OneSided_S::StaticClass(), URecipe_SurfRamp_OneSided_S::StaticClass(), LOCTEXT("ROneS", "Small Ramp"), true, TEXT("OneSided_S") },
			{ ASurfRamp_OneSided_M::StaticClass(), UDesc_SurfRamp_OneSided_M::StaticClass(), URecipe_SurfRamp_OneSided_M::StaticClass(), LOCTEXT("ROneM", "Medium Ramp"), true, TEXT("OneSided_M") },
			{ ASurfRamp_OneSided_L::StaticClass(), UDesc_SurfRamp_OneSided_L::StaticClass(), URecipe_SurfRamp_OneSided_L::StaticClass(), LOCTEXT("ROneL", "Large Ramp"), true, TEXT("OneSided_L") },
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

void USchematic_SurfRamps::Setup(const FText& DisplayName, const TArray<TSubclassOf<UFGRecipe>>& Recipes)
{
	mType = ESchematicType::EST_Custom;
	mDisplayName = DisplayName;
	mTechTier = 0;
	mCost.Reset();
	USurfRampUnlockRecipe* Unlock = NewObject<USurfRampUnlockRecipe>(this, TEXT("UnlockSurfRamps"));
	Unlock->SetRecipes(Recipes);
	// Native CDOs are in the GC's "disregard" pool: their references are NOT scanned, so an object only
	// referenced from a CDO gets collected (that freed unlock crashed FG's FixupSave_FindBuiltByRecipe).
	Unlock->AddToRoot();
	mUnlocks = { Unlock };
}

void USurfRampRecipe::SetupWithIngredients(const FText& DisplayName, TSubclassOf<UFGItemDescriptor> Product,
	const TArray<FItemAmount>& Ingredients, const FSoftClassPath& BuildGun)
{
	mDisplayName = DisplayName;
	mIngredients = Ingredients; // per unit; the hologram's cost multiplier scales it by length
	mProduct = { FItemAmount(Product, 1) };
	mProducedIn = { TSoftClassPtr<UObject>(BuildGun) };
}

namespace
{
	// The vanilla belt recipe of a booster tier gives its ingredients and its unlock.
	const TCHAR* const BeltRecipePaths[4] = {
		TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_ConveyorBeltMk1.Recipe_ConveyorBeltMk1_C"),
		TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_ConveyorBeltMk2.Recipe_ConveyorBeltMk2_C"),
		TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_ConveyorBeltMk3.Recipe_ConveyorBeltMk3_C"),
		TEXT("/Game/FactoryGame/Recipes/Buildings/Recipe_ConveyorBeltMk4.Recipe_ConveyorBeltMk4_C"),
	};

	struct FBoosterTier
	{
		TSubclassOf<AFGBuildable> Buildable;
		TSubclassOf<USurfRampDescriptor> Descriptor;
		TSubclassOf<USurfRampRecipe> Recipe;
		TSubclassOf<UFGSchematic> Schematic;
		FText Name;
	};

	TArray<FBoosterTier> BoosterTiers()
	{
		return {
			{ ASurfBooster_Mk1::StaticClass(), UDesc_SurfBooster_Mk1::StaticClass(), URecipe_SurfBooster_Mk1::StaticClass(), USchematic_SurfBooster_Mk1::StaticClass(), LOCTEXT("BMk1", "Surf Booster Mk.1") },
			{ ASurfBooster_Mk2::StaticClass(), UDesc_SurfBooster_Mk2::StaticClass(), URecipe_SurfBooster_Mk2::StaticClass(), USchematic_SurfBooster_Mk2::StaticClass(), LOCTEXT("BMk2", "Surf Booster Mk.2") },
			{ ASurfBooster_Mk3::StaticClass(), UDesc_SurfBooster_Mk3::StaticClass(), URecipe_SurfBooster_Mk3::StaticClass(), USchematic_SurfBooster_Mk3::StaticClass(), LOCTEXT("BMk3", "Surf Booster Mk.3") },
			{ ASurfBooster_Mk4::StaticClass(), UDesc_SurfBooster_Mk4::StaticClass(), URecipe_SurfBooster_Mk4::StaticClass(), USchematic_SurfBooster_Mk4::StaticClass(), LOCTEXT("BMk4", "Surf Booster Mk.4") },
		};
	}

	// Loaded belt recipes (rooted), parallel to BoosterTiers(); null where missing.
	TSubclassOf<UFGRecipe> GBeltRecipes[4];

	void InitBoosterContent(TSubclassOf<UFGCategory> Category, UTexture2D* SmallIcon, UTexture2D* BigIcon,
		const FSoftClassPath& BuildGun, bool& bOk)
	{
		// Each tier its own icon (Tools/render_booster_icons.py); the catwalk icon if one is missing.
		auto Icon = [](int32 Tier, int32 Size, UTexture2D* Fallback)
		{
			const FString Name = FString::Printf(TEXT("IconDesc_SurfBooster_Mk%d_%d"), Tier, Size);
			UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/SurfRamps/Icons/%s.%s"), *Name, *Name));
			UE_CLOG(T == nullptr, LogSurfRamps, Warning, TEXT("[Surf] Icon missing: %s"), *Name);
			if (T) { T->AddToRoot(); }
			return T ? T : Fallback;
		};
		GetMutableDefault<USC_SurfBoosters>()->Setup(LOCTEXT("SecBoost", "Surf Boosters"), 102.0f, Icon(1, 256, SmallIcon));

		const TArray<FBoosterTier> Tiers = BoosterTiers();
		for (int32 i = 0; i < Tiers.Num(); ++i)
		{
			const FBoosterTier& T = Tiers[i];
			UClass* Belt = LoadClass<UFGRecipe>(nullptr, BeltRecipePaths[i]);
			if (Belt == nullptr)
			{
				UE_LOG(LogSurfRamps, Error, TEXT("[Surf] Could not load %s"), BeltRecipePaths[i]);
				bOk = false;
				continue;
			}
			Belt->AddToRoot();
			GBeltRecipes[i] = Belt;
			T.Descriptor.GetDefaultObject()->Setup(T.Buildable, Icon(i + 1, 256, SmallIcon), Icon(i + 1, 512, BigIcon),
				Category, USC_SurfBoosters::StaticClass(), float(i));
			T.Recipe.GetDefaultObject()->SetupWithIngredients(T.Name, T.Descriptor,
				Belt->GetDefaultObject<UFGRecipe>()->GetIngredients(), BuildGun);
			CastChecked<USchematic_SurfRamps>(T.Schematic->GetDefaultObject())->Setup(T.Name, { T.Recipe });
		}
	}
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
	// Same reason: these are only referenced from our native CDOs, so keep them alive explicitly.
	for (UObject* Obj : TArray<UObject*>{ Concrete.Get(), Category.Get(), SmallIcon, BigIcon })
	{
		if (Obj) { Obj->AddToRoot(); }
	}
	// Each ramp's own icon (rendered from the real mesh, Tools/render_icons.py); the catwalk icon if missing.
	auto LoadIcon = [&](const TCHAR* Variant, int32 Size, UTexture2D* Fallback)
	{
		const FString Name = FString::Printf(TEXT("IconDesc_SurfRamp_%s_%d"), Variant, Size);
		const FString Path = FString::Printf(TEXT("/SurfRamps/Icons/%s.%s"), *Name, *Name);
		UTexture2D* Icon = LoadObject<UTexture2D>(nullptr, *Path);
		UE_CLOG(Icon == nullptr, LogSurfRamps, Warning, TEXT("[Surf] Icon missing: %s"), *Path);
		if (Icon) { Icon->AddToRoot(); }
		return Icon ? Icon : Fallback;
	};
	GetMutableDefault<USC_SurfRamps_TwoSided>()->Setup(LOCTEXT("SecTwo", "Surf Ramps (Two-Sided)"), 100.0f, LoadIcon(TEXT("TwoSided_L"), 256, SmallIcon));
	GetMutableDefault<USC_SurfRamps_OneSided>()->Setup(LOCTEXT("SecOne", "Surf Ramps (One-Sided)"), 101.0f, LoadIcon(TEXT("OneSided_L"), 256, SmallIcon));

	TArray<TSubclassOf<UFGRecipe>> Recipes;
	float Priority = 0.0f;
	for (const FSurfVariant& V : Variants())
	{
		const TSubclassOf<UFGCategory> Section = V.bOneSided
			? TSubclassOf<UFGCategory>(USC_SurfRamps_OneSided::StaticClass())
			: TSubclassOf<UFGCategory>(USC_SurfRamps_TwoSided::StaticClass());
		V.Descriptor.GetDefaultObject()->Setup(V.Buildable, LoadIcon(V.Icon, 256, SmallIcon), LoadIcon(V.Icon, 512, BigIcon),
			Category, Section, Priority);
		V.Recipe.GetDefaultObject()->Setup(V.Name, V.Descriptor, Concrete, BuildGun);
		Recipes.Add(V.Recipe);
		Priority += 1.0f;
	}
	GetMutableDefault<USchematic_SurfRamps>()->Setup(LOCTEXT("Schematic", "Surf Ramps"), Recipes);
	InitBoosterContent(Category, SmallIcon, BigIcon, BuildGun, bOk);
	RegisterMaterialSets();

	UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Content defaults initialised (%d recipes, assets ok=%d)"), Recipes.Num(), bOk ? 1 : 0);
	bResult = bOk;
	return bOk;
}

USurfRampsGameWorldModule::USurfRampsGameWorldModule()
{
	bRootModule = true;
	mSchematics.Add(USchematic_SurfRamps::StaticClass());
	for (const FBoosterTier& T : BoosterTiers()) { mSchematics.Add(T.Schematic); }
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
		// Booster tiers follow the belts: grant MkN once the vanilla Conveyor Belt MkN is unlocked. Checked
		// now and then every few seconds (cheap), so a belt unlocked mid-game brings its booster along.
		FTimerHandle BoosterHandle;
		World->GetTimerManager().SetTimer(BoosterHandle, FTimerDelegate::CreateLambda([WeakWorld]()
		{
			UWorld* W = WeakWorld.Get();
			AFGSchematicManager* Schematics = W ? AFGSchematicManager::Get(W) : nullptr;
			AFGRecipeManager* Recipes = W ? AFGRecipeManager::Get(W) : nullptr;
			if (Schematics == nullptr || Recipes == nullptr) { return; }
			const TArray<FBoosterTier> Tiers = BoosterTiers();
			for (int32 i = 0; i < Tiers.Num(); ++i)
			{
				if (!GBeltRecipes[i] || Schematics->IsSchematicPurchased(Tiers[i].Schematic)) { continue; }
				if (!Recipes->IsRecipeAvailable(GBeltRecipes[i])) { continue; }
				Schematics->GiveAccessToSchematic(Tiers[i].Schematic, nullptr,
					ESchematicUnlockFlags::Force | ESchematicUnlockFlags::SuppressNarrativeMessages);
				UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Granted Surf Booster Mk.%d (belt Mk.%d unlocked)."), i + 1, i + 1);
			}
		}), 5.0f, true, 0.1f);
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


namespace
{
	// FG's foundation material sets: the customizer's material descriptor -> that set's ramp material.
	enum class ERampSheet : uint8 { Concrete, Ficsit, GripMetal }; // which trim-sheet layout the set's texture uses
	struct FRampMaterialSet { const TCHAR* Desc; const TCHAR* Material; ERampSheet Sheet; };
	const FRampMaterialSet GRampMaterialSets[] = {
		{ TEXT("/Game/FactoryGame/Buildable/-Shared/Customization/Materials/MaterialDesc_Foundation_Default.MaterialDesc_Foundation_Default_C"),
		  TEXT("/Game/FactoryGame/Buildable/Building/Foundation/FicsitSet/MI_Foundation_FicsitSet_Ramp_01.MI_Foundation_FicsitSet_Ramp_01"), ERampSheet::Ficsit },
		{ TEXT("/Game/FactoryGame/Buildable/-Shared/Customization/Materials/MaterialDesc_Foundation_Concrete.MaterialDesc_Foundation_Concrete_C"),
		  TEXT("/Game/FactoryGame/Buildable/Building/Foundation/ConcreteSet/MI_Ramp_Concrete.MI_Ramp_Concrete"), ERampSheet::Concrete },
		{ TEXT("/Game/FactoryGame/Buildable/-Shared/Customization/Materials/MaterialDesc_Foundation_PolishedConcrete.MaterialDesc_Foundation_PolishedConcrete_C"),
		  TEXT("/Game/FactoryGame/Buildable/Building/Foundation/PolishedConcreteSet/MI_Ramp_PolishedConcrete.MI_Ramp_PolishedConcrete"), ERampSheet::Concrete },
		{ TEXT("/Game/FactoryGame/Buildable/-Shared/Customization/Materials/MaterialDesc_Foundation_Asphalt.MaterialDesc_Foundation_Asphalt_C"),
		  TEXT("/Game/FactoryGame/Buildable/Building/Foundation/AsphaltSet/MI_AsphaltRamp.MI_AsphaltRamp"), ERampSheet::Concrete },
		{ TEXT("/Game/FactoryGame/Buildable/-Shared/Customization/Materials/MaterialDesc_Foundation_GripMetal.MaterialDesc_Foundation_GripMetal_C"),
		  TEXT("/Game/FactoryGame/Buildable/Building/Foundation/GripMetal/MI_GripMetal_Ramp.MI_GripMetal_Ramp"), ERampSheet::GripMetal },
	};

	struct FLoadedMaterialSets
	{
		TArray<UClass*> Descs;                 // parallel to Materials; null where the desc didn't load
		TArray<UMaterialInterface*> Materials; // null where the material didn't load
	};

	// Loaded once, rooted (only referenced from code and our meshes).
	const FLoadedMaterialSets& LoadedMaterialSets()
	{
		static FLoadedMaterialSets Sets;
		static bool bLoaded = false;
		if (!bLoaded)
		{
			bLoaded = true;
			for (const FRampMaterialSet& S : GRampMaterialSets)
			{
				UClass* Desc = LoadClass<UFGFactoryCustomizationDescriptor_Material>(nullptr, S.Desc);
				UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, S.Material);
				if (Desc) { Desc->AddToRoot(); }
				if (Mat) { Mat->AddToRoot(); }
				UE_CLOG(Desc == nullptr || Mat == nullptr, LogSurfRamps, Warning, TEXT("[Surf] Material set missing: desc %s=%d, material %s=%d"),
					S.Desc, Desc ? 1 : 0, S.Material, Mat ? 1 : 0);
				Sets.Descs.Add(Desc);
				Sets.Materials.Add(Mat);
			}
		}
		return Sets;
	}
}

UMaterialInterface* SurfRampContent::GetRampMaterial(TSubclassOf<UFGFactoryCustomizationDescriptor_Material> MaterialDesc)
{
	const FLoadedMaterialSets& Sets = LoadedMaterialSets();
	if (MaterialDesc)
	{
		const int32 Index = Sets.Descs.IndexOfByKey(MaterialDesc.Get());
		if (Index != INDEX_NONE && Sets.Materials[Index]) { return Sets.Materials[Index]; }
	}
	for (UMaterialInterface* Mat : Sets.Materials) // the first loaded set (FICSIT) is the default
	{
		if (Mat) { return Mat; }
	}
	return UMaterial::GetDefaultMaterial(MD_Surface);
}

SurfRampGeometry::FTrimLayout SurfRampContent::GetRampLayout(TSubclassOf<UFGFactoryCustomizationDescriptor_Material> MaterialDesc)
{
	const FLoadedMaterialSets& Sets = LoadedMaterialSets();
	int32 Index = MaterialDesc ? Sets.Descs.IndexOfByKey(MaterialDesc.Get()) : INDEX_NONE;
	if (Index == INDEX_NONE || Sets.Materials[Index] == nullptr)
	{
		Index = Sets.Materials.IndexOfByPredicate([](const UMaterialInterface* M) { return M != nullptr; }); // the default set
	}
	if (Index == INDEX_NONE) { return SurfRampGeometry::ConcreteRampLayout(); } // engine default material: any layout
	switch (GRampMaterialSets[Index].Sheet)
	{
	case ERampSheet::Ficsit:    return SurfRampGeometry::FicsitRampLayout();
	case ERampSheet::GripMetal: return SurfRampGeometry::GripMetalRampLayout();
	default:                    return SurfRampGeometry::ConcreteRampLayout();
	}
}

void SurfRampContent::RegisterMaterialSets()
{
	// Make the customizer offer our ramps for every foundation material set. Each maps a ramp to its OWN
	// recipe, so switching keeps the class (and the segment); the ramp swaps its render material itself.
	const FLoadedMaterialSets& Sets = LoadedMaterialSets();
	// Without a "current material" on the recipe the paint gun says "invalid customization target".
	// Ramps are built in the FICSIT set, like foundations.
	UClass* DefaultMaterialRecipe = LoadClass<UFGCustomizationRecipe>(nullptr,
		TEXT("/Game/FactoryGame/Buildable/-Shared/Customization/Materials/Recipe_Material_Foundation_Default.Recipe_Material_Foundation_Default_C"));
	UE_CLOG(DefaultMaterialRecipe == nullptr, LogSurfRamps, Warning, TEXT("[Surf] Recipe_Material_Foundation_Default missing"));
	if (DefaultMaterialRecipe)
	{
		DefaultMaterialRecipe->AddToRoot();
		for (const FSurfVariant& V : Variants())
		{
			if (V.Recipe) { V.Recipe.GetDefaultObject()->SetMaterialCustomizationRecipe(DefaultMaterialRecipe); }
		}
		UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Ramp recipes use material recipe %s"), *DefaultMaterialRecipe->GetName());
	}
	for (UClass* Desc : Sets.Descs)
	{
		if (Desc == nullptr) { continue; }
		UFGFactoryCustomizationDescriptor_Material* CDO = Cast<UFGFactoryCustomizationDescriptor_Material>(Desc->GetDefaultObject());
		if (CDO == nullptr) { continue; }
		// A non-empty whitelist limits the set to those buildables (and children): add ours. Empty = any.
		if (CDO->mValidBuildables.Num() > 0)
		{
			CDO->mValidBuildables.AddUnique(ASurfRampBuildable::StaticClass());
		}
		UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Material set %s valid buildables: %d"), *Desc->GetName(), CDO->mValidBuildables.Num());
		int32 Added = 0;
		for (const FSurfVariant& V : Variants())
		{
			if (V.Buildable && V.Recipe && CDO->AddType(V.Buildable, V.Recipe)) { ++Added; }
		}
		UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Material set %s: %d ramp types added"), *Desc->GetName(), Added);
	}
}
