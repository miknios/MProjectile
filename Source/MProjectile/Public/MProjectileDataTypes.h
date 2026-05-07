// Copyright (c) Miknios. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "MPhysics.h"
#include "Team/MTeamTypes.h"
#include "UObject/Object.h"
#include "MProjectileDataTypes.generated.h"

class UNiagaraSystem;
class UMDamageConfigAsset;

USTRUCT(BlueprintType)
struct FMProjectileConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UMDamageConfigAsset> DamageConfig = nullptr;

	// Collision profile used for detecting target colliders
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FCollisionProfileName TargetCollisionProfileName = FCollisionProfileName(TEXT("BlockAll"));

	// Collision shape used for detecting target colliders
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FMCollisionShapeRef TargetCollisionShapeRef = FMCollisionShapeRef(EMCollisionShape::Capsule, FVector(20), 20, 20, 50);

	// Collision profile used for detecting wall colliders
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FCollisionProfileName WallCollisionProfileName = FCollisionProfileName(TEXT("BlockAll"));;

	// Sphere collision radius for detecting wall colliders
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float WallCollisionRadius = 3;

	// What entities we want to be able to collide with this bullet
	// This doesn't mean we are going to damage a collided entity - this is controlled in Damage Config itself
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FMTeamAffiliationFilter CollisionAffiliationFilter = FMTeamAffiliationFilter(true, true, true);

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float Speed = 1000.0f;

	// Lifetime is infinite if set to 0
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	float LifetimeMax = 10.0f;
};

/*
 * Definition for hitscan projectile
 * This is a lightweight way of shooting a projectile
 */
UCLASS(BlueprintType)
class UMHitscanProjectileDefinitionAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ShowOnlyInnerProperties))
	FMProjectileConfig ProjectileConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UNiagaraSystem> BulletFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UNiagaraSystem> BulletImpactFX;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<USoundBase> ShootSound;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<USoundBase> ImpactSound;
};

UENUM(BlueprintType)
enum class EMProjectileHitscanHitResultType : uint8
{
	None,
	DamageableHit,
	NonDamageableHit
};

USTRUCT(BlueprintType)
struct FMProjectileHitscanHitResult
{
	GENERATED_BODY()

	static const FMProjectileHitscanHitResult Invalid;

	FMProjectileHitscanHitResult() = default;

	FMProjectileHitscanHitResult(EMProjectileHitscanHitResultType HitType, const FHitResult& HitResult, const FQuat& SweepShapeRot)
		: HitType(HitType), HitResult(HitResult), SweepShapeRot(SweepShapeRot)
	{
	}

	UPROPERTY(BlueprintReadOnly)
	EMProjectileHitscanHitResultType HitType = EMProjectileHitscanHitResultType::None;

	// Hit Result of hitscan sweep
	UPROPERTY(BlueprintReadOnly)
	FHitResult HitResult = FHitResult();

	// Rotation of the collision shape that was sweeped for detecting hitscan hit
	UPROPERTY(BlueprintReadOnly)
	FQuat SweepShapeRot = FQuat::Identity;
};
