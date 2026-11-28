#include "SurfRampPaintHooks.h"
#include "SurfRampBuildable.h"
#include "SurfRampContent.h"
#include "SurfRamps.h"
#include "Equipment/FGBuildGunPaint.h"
#include "FGFactoryColoringTypes.h"
#include "Patching/NativeHookManager.h"

/*
 * FG applies a foundation material set by swapping the building for the set's variant (a different class +
 * recipe), previewed with a copy of the target's static meshes. A ramp is ONE class whose procedural mesh
 * just changes texture, so:
 *  - hover: FG hides the ramp ("invisible" set) and its preview copy is empty -> the ramp renders the
 *    selected set itself while hidden (ASurfRampBuildable::ApplyCustomizationData_Native);
 *  - click: the ramp takes the material set as customization data (the shape stays), instead of FG's swap.
 */
void SurfRampPaintHooks::Register()
{
#if !WITH_EDITOR
	SUBSCRIBE_METHOD(UFGBuildGunStatePaint::SpawnPreviewActor,
		[](auto& Scope, UFGBuildGunStatePaint* Self, AFGBuildable* Target, TSubclassOf<UFGRecipe> Recipe,
			TSubclassOf<UFGFactoryCustomizationDescriptor_Material>& TargetMaterialDesc)
		{
			if (ASurfRampBuildable* Ramp = Cast<ASurfRampBuildable>(Target))
			{
				Ramp->SetPaintPreviewMaterial(Self->GetActiveMaterialDesc());
			}
		});
	// FG also hides the target's meshes directly while previewing: show the ramp in the previewed set again.
	SUBSCRIBE_METHOD_AFTER(UFGBuildGunStatePaint::SpawnPreviewActor,
		[](UFGBuildGunStatePaint* Self, AFGBuildable* Target, TSubclassOf<UFGRecipe> Recipe,
			TSubclassOf<UFGFactoryCustomizationDescriptor_Material>& TargetMaterialDesc)
		{
			if (ASurfRampBuildable* Ramp = Cast<ASurfRampBuildable>(Target))
			{
				Ramp->ShowPaintPreview(Self->GetActiveMaterialDesc());
			}
		});
	SUBSCRIBE_METHOD_AFTER(UFGBuildGunStatePaint::SpawnPreviewForMaterial,
		[](UFGBuildGunStatePaint* Self, AFGBuildable* Target, TSubclassOf<UFGFactoryCustomizationDescriptor_Material>& TargetMaterialDesc)
		{
			if (ASurfRampBuildable* Ramp = Cast<ASurfRampBuildable>(Target))
			{
				Ramp->ShowPaintPreview(Self->GetActiveMaterialDesc());
			}
		});

	SUBSCRIBE_METHOD_VIRTUAL(UFGBuildGunStatePaint::Server_ExecutePaint_Implementation, GetMutableDefault<UFGBuildGunStatePaint>(),
		[](auto& Scope, UFGBuildGunStatePaint* Self, uint8 Mode, FFactoryCustomizationData Data, AActor* HitActor)
		{
			ASurfRampBuildable* Ramp = Cast<ASurfRampBuildable>(HitActor);
			if (Ramp == nullptr) { return; }
			// Swatches and patterns: FG's path works on ramps, leave it alone.
			if (Self->IsSwatchHitValid() || Self->IsPatternHitValid() || !Self->IsMaterialHitValid()) { return; }
			const TSubclassOf<UFGFactoryCustomizationDescriptor_Material> Active = Self->GetActiveMaterialDesc();
			if (Active == nullptr || SurfRampContent::IsInvisibleMaterialDesc(Active)) { return; }
			Scope.Cancel(); // no building swap
			if (Ramp->GetMaterialSet() == Active) { return; } // held click: already this set
			Ramp->SetMaterialSet(Active);
			UE_LOG(LogSurfRamps, Log, TEXT("[Surf] Ramp %s material set applied: %s (mode %d, data material %s)"),
				*Ramp->GetName(), *GetNameSafe(Active), Mode, *GetNameSafe(Data.MaterialDesc));
		});
#endif
}
