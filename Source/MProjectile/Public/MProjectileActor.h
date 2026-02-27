// Copyright (c) Miknios. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "MProjectileDataTypes.h"
#include "GameFramework/Actor.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "MProjectileActor.generated.h"

class UMTeamComponent;
class AMProjectileActor;
class USphereComponent;
class UNiagaraSystem;
class UProjectileMovementComponent;

/*
 * Override so it can continue movement when something was hit that should be filtered by affiliation filter
 */
UCLASS(ClassGroup=Movement, meta=(BlueprintSpawnableComponent), ShowCategories=(Velocity))
class UMProjectileMovementComponent : public UProjectileMovementComponent
{
	GENERATED_BODY()

public:
	UMProjectileMovementComponent();

	// UProjectileMovementComponent
	virtual void InitializeComponent() override;
	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	// ~ UProjectileMovementComponent

	FCollisionQueryParams TargetCollisionQueryParams;

protected:
	UPROPERTY(Transient)
	TWeakObjectPtr<AMProjectileActor> ProjectileActorOwner;
};

UCLASS()
class UMProjectileDebugComponent : public UPrimitiveComponent
{
	GENERATED_BODY()

public:
	UMProjectileDebugComponent();
	
	// UPrimitiveComponent
	virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;
	virtual struct FCollisionShape GetCollisionShape(float Inflation = 0) const override;
	// ~ UPrimitiveComponent
};

/*
 * Class defining a actor-based projectile
 * This version is heavier on resources than hitscan based, but is more flexible in configuration and allow to add custom logic when needed
 * 
 * SphereComponent (Root) is the component that collides with walls
 * Target hit detection is done by sweeping between previous and current location with a bigger radius
 */
UCLASS(Abstract)
class MPROJECTILE_API AMProjectileActor : public AActor
{
	GENERATED_BODY()

	friend class UMProjectileMovementComponent;
	friend class FMProjectileComponentVisualizer;

public:
	AMProjectileActor();

	// AActor
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	// ~ AActor
	
	UFUNCTION(BlueprintCallable)
	void ParryProjectile(AActor* ParryInstigator, float SpeedMultiplier = 1.0f);
	
	UFUNCTION(BlueprintCallable)
	FName GetAssignedTeamName() const;

	const FMProjectileConfig& GetProjectileConfig() const;

protected:
	UFUNCTION(BlueprintNativeEvent)
	void UpdateProjectileConfigDependentData();

	UFUNCTION(BlueprintNativeEvent)
	void OnProjectileHit(const FHitResult& ImpactResult);
	
	UFUNCTION(BlueprintNativeEvent)
	void OnProjectileParried(AActor* ParryInstigator);

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FMProjectileConfig ProjectileConfig;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UNiagaraSystem> BulletImpactFX;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float ActorDestroyDelay = 0;
	
	UPROPERTY(Transient, VisibleInstanceOnly)
	bool bProjectileDestroyed = false;

	// Default Components
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> WallCollision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UMProjectileMovementComponent> ProjectileMovementComponent;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UMTeamComponent> TeamComponent;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UMProjectileDebugComponent> DebugComponent;
	// ~ Default Components

private:
	UFUNCTION()
	void OnProjectileStop(const FHitResult& ImpactResult);
	
	void MatchTeamToOwner();
};
