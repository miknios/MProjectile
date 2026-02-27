// Copyright (c) Miknios. All rights reserved.


#include "MProjectileLibrary.h"

#include "MDamageableComponent.h"
#include "MDamageLibrary.h"
#include "MDebug.h"
#include "MMath.h"
#include "MProjectileActor.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Team/MTeamLibrary.h"

namespace MProjectilePrivate
{
	float HitscanTraceDistanceMax = 1000000.f;
	FHitResult HitResultDefault(1.0f);
	FName PathLengthNiagaraParamName("PathLength");
	float ImpactFXNormalOffset = 5;

	void SpawnHitscanFXs(const UWorld& World,
	                     const UMHitscanProjectileDefinitionAsset& ProjectileDefinitionAsset,
	                     const FMProjectileHitscanHitResult& HitscanHitResult)
	{
		const FVector BulletDirection = MMath::FromToVectorNormalized(HitscanHitResult.HitResult.TraceStart,
		                                                              HitscanHitResult.HitResult.TraceEnd);
		const FVector BulletHitLocation = HitscanHitResult.HitResult.bBlockingHit
			                                  ? HitscanHitResult.HitResult.ImpactPoint
			                                  : HitscanHitResult.HitResult.TraceEnd;

		if (ProjectileDefinitionAsset.BulletFX != nullptr)
		{
			UNiagaraComponent* NiagaraComponent = UNiagaraFunctionLibrary::SpawnSystemAtLocation(&World, ProjectileDefinitionAsset.BulletFX,
				HitscanHitResult.HitResult.TraceStart,
				BulletDirection.Rotation(), FVector(1),
				true, true, ENCPoolMethod::AutoRelease);

			if (NiagaraComponent != nullptr)
			{
				const float PathLength = FVector::Distance(HitscanHitResult.HitResult.TraceStart, BulletHitLocation);
				NiagaraComponent->SetVariableFloat(PathLengthNiagaraParamName, PathLength);
			}
		}

		if (ProjectileDefinitionAsset.BulletImpactFX != nullptr)
		{
			const FVector BulletImpactFXLocation = HitscanHitResult.HitResult.ImpactPoint + BulletDirection * ImpactFXNormalOffset;

			UNiagaraFunctionLibrary::SpawnSystemAtLocation(&World, ProjectileDefinitionAsset.BulletImpactFX,
			                                               BulletImpactFXLocation,
			                                               HitscanHitResult.HitResult.ImpactNormal.Rotation(), FVector(1), true, true,
			                                               ENCPoolMethod::AutoRelease);
		}

		if (ProjectileDefinitionAsset.ShootSound != nullptr)
		{
			UGameplayStatics::SpawnSoundAtLocation(&World,
			                                       ProjectileDefinitionAsset.ShootSound,
			                                       HitscanHitResult.HitResult.TraceStart,
			                                       BulletDirection.Rotation());
		}

		if (ProjectileDefinitionAsset.ImpactSound != nullptr)
		{
			UGameplayStatics::SpawnSoundAtLocation(&World,
			                                       ProjectileDefinitionAsset.ImpactSound,
			                                       HitscanHitResult.HitResult.ImpactPoint,
			                                       HitscanHitResult.HitResult.ImpactNormal.Rotation());
		}
	}

	void DrawHitscanDebug(const UWorld& World,
	                      const FMProjectileHitscanHitResult& HitscanHitResult,
	                      const FCollisionShape CollisionShape)
	{
		const FColor DebugColor = HitscanHitResult.HitType == EMProjectileHitscanHitResultType::DamageableHit
			                          ? FColor::Red
			                          : (HitscanHitResult.HitType == EMProjectileHitscanHitResultType::NonDamageableHit
				                             ? FColor::Yellow
				                             : FColor::White);

		if (UMDamageLibrary::IsDamageCollidersDebugEnabled())
		{
			M::Physics::DrawTraceHitResult(&World, HitscanHitResult.HitResult, CollisionShape, HitscanHitResult.SweepShapeRot, DebugColor,
			                               false, 5);
		}
	}
}

FMProjectileHitscanHitResult UMProjectileLibrary::SpawnProjectile_Hitscan(UMHitscanProjectileDefinitionAsset* ProjectileDefinitionAsset,
                                                                          AActor* Instigator, FVector Location, FVector Direction)
{
	if (ProjectileDefinitionAsset == nullptr)
	{
		M::Debug::LogUserError(LogTemp, TEXT("Can't spawn hitscan projectile because ProjectileConfigAsset is null"));
		return FMProjectileHitscanHitResult::Invalid;
	}

	FCollisionQueryParams CollisionQueryParams;

	if (Instigator != nullptr)
	{
		CollisionQueryParams.AddIgnoredActor(Instigator);
	}

	UWorld* World = Instigator->GetWorld();
	if (!IsValid(World))
	{
		return FMProjectileHitscanHitResult::Invalid;
	}

	const FRotator Rotation = Direction.Rotation();
	const FVector TraceStart = Location;
	const FVector TraceEnd = TraceStart + Direction * MProjectilePrivate::HitscanTraceDistanceMax;

	FQuat SweepShapeRot = Rotation.Quaternion();

	const FMCollisionShapeRef CollisionShapeRefTarget = ProjectileDefinitionAsset->ProjectileConfig.TargetCollisionShapeRef;
	const FName CollisionProfileTarget = ProjectileDefinitionAsset->ProjectileConfig.TargetCollisionProfileName.Name;
	const FCollisionShape CollisionShape = M::Physics::MakeCollisionShapeFromShapeRef(CollisionShapeRefTarget);
	FHitResult DamageSweepHitResult;
	World->SweepSingleByProfile(DamageSweepHitResult, TraceStart, TraceEnd, SweepShapeRot,
	                            CollisionProfileTarget, CollisionShape, CollisionQueryParams);

	const FCollisionShape CollisionShapeWalls =
		FCollisionShape::MakeSphere(ProjectileDefinitionAsset->ProjectileConfig.WallCollisionRadius);
	const FName CollisionProfileWalls = ProjectileDefinitionAsset->ProjectileConfig.WallCollisionProfileName.Name;
	FHitResult WallSweepHitResult;
	World->SweepSingleByProfile(WallSweepHitResult, TraceStart, TraceEnd, SweepShapeRot,
	                            CollisionProfileWalls, CollisionShapeWalls, CollisionQueryParams);

	const bool bDamageableHit = [&]
	{
		if (!DamageSweepHitResult.bBlockingHit)
		{
			return false;
		}

		const AActor* ActorHit = DamageSweepHitResult.GetActor();
		if (!IsValid(ActorHit))
		{
			return false;
		}

		if (Instigator != nullptr)
		{
			const bool bAffiliationFilterPassed = UMTeamLibrary::EvaluateAffiliationFilterForActors(
				ProjectileDefinitionAsset->ProjectileConfig.CollisionAffiliationFilter,
				Instigator,
				ActorHit
			);

			if (!bAffiliationFilterPassed)
			{
				return false;
			}
		}

		UMDamageableComponent* DamageableHit = ActorHit->FindComponentByClass<UMDamageableComponent>();
		if (!IsValid(DamageableHit))
		{
			return false;
		}

		const float DamageSweepDistance = FVector::Distance(TraceStart, DamageSweepHitResult.ImpactPoint);
		if (WallSweepHitResult.bBlockingHit && DamageSweepDistance > WallSweepHitResult.Distance)
		{
			return false;
		}

		if (ProjectileDefinitionAsset->ProjectileConfig.DamageConfig == nullptr)
		{
			M::Debug::LogUserError(
				LogTemp, TEXT("Can't deal damage from hitscan projectile, because Damage Config is not set in hitscan config asset"),
				ProjectileDefinitionAsset);

			return false;
		}

		const FMDamageInstanceData DamageInstanceData(ProjectileDefinitionAsset->ProjectileConfig.DamageConfig->DamageConfig,
		                                              MMath::FromToVectorNormalized(TraceStart, TraceEnd),
		                                              Instigator);
		DamageableHit->DealDamage(DamageInstanceData);
		return true;
	}();

	const EMProjectileHitscanHitResultType HitResultType = bDamageableHit
		                                                       ? EMProjectileHitscanHitResultType::DamageableHit
		                                                       : (WallSweepHitResult.bBlockingHit
			                                                          ? EMProjectileHitscanHitResultType::NonDamageableHit
			                                                          : EMProjectileHitscanHitResultType::None);
	FHitResult HitResult = bDamageableHit ? MoveTemp(DamageSweepHitResult) : MoveTemp(WallSweepHitResult);
	FMProjectileHitscanHitResult HitscanHitResult = FMProjectileHitscanHitResult(HitResultType, MoveTemp(HitResult), SweepShapeRot);

	MProjectilePrivate::SpawnHitscanFXs(*World, *ProjectileDefinitionAsset, HitscanHitResult);
	MProjectilePrivate::DrawHitscanDebug(*World, HitscanHitResult, CollisionShape);

	return MoveTemp(HitscanHitResult);
}

AMProjectileActor* UMProjectileLibrary::SpawnProjectile_Physical(TSubclassOf<AMProjectileActor> ProjectileClass,
                                                                 AActor* Instigator, const FVector Location, const FVector Direction)
{
	UWorld* World = Instigator->GetWorld();
	if (!IsValid(World))
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = Instigator;
	AMProjectileActor* ProjectileActor = World->SpawnActor<AMProjectileActor>(ProjectileClass, Location, Direction.Rotation(), SpawnParams);
	if (ProjectileActor == nullptr)
	{
		return nullptr;
	}

	return ProjectileActor;
}
