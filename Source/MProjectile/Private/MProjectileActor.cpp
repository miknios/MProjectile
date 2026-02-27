// Copyright (c) Miknios. All rights reserved.


#include "MProjectileActor.h"

#include "MDamageableComponent.h"
#include "MDamageLibrary.h"
#include "MDebug.h"
#include "MMath.h"
#include "NiagaraFunctionLibrary.h"
#include "Components/SphereComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Team/MTeamComponent.h"
#include "Team/MTeamLibrary.h"

class FProjectileDebugSceneProxy final : public FPrimitiveSceneProxy
{
public:
	virtual SIZE_T GetTypeHash() const override
	{
		static size_t UniquePointer;
		return reinterpret_cast<size_t>(&UniquePointer);
	}

	FProjectileDebugSceneProxy(
		const UPrimitiveComponent* InComponent,
		const AMProjectileActor& ProjectileActor)
		: FPrimitiveSceneProxy(InComponent),
		  ShapeRef(ProjectileActor.GetProjectileConfig().TargetCollisionShapeRef)
	{
	}

	virtual void GetDynamicMeshElements(
		const TArray<const FSceneView*>& Views,
		const FSceneViewFamily& ViewFamily,
		uint32 VisibilityMap,
		FMeshElementCollector& Collector) const override
	{
		for (int32 ViewIndex = 0; ViewIndex < Views.Num(); ViewIndex++)
		{
			if (!(VisibilityMap & (1 << ViewIndex)))
			{
				continue;
			}

			FPrimitiveDrawInterface* PDI = Collector.GetPDI(ViewIndex);
			const FTransform Transform = FTransform(GetLocalToWorld());
			M::Physics::DrawCollisionShapePDI(PDI, ShapeRef, Transform, FColor::Red, 1);
		}
	}

	virtual FPrimitiveViewRelevance GetViewRelevance(const FSceneView* View) const override
	{
		FPrimitiveViewRelevance Result;
		Result.bDrawRelevance = true;
		Result.bDynamicRelevance = true;
		Result.bShadowRelevance = false;
		return Result;
	}

	virtual uint32 GetMemoryFootprint() const override
	{
		return sizeof(*this);
	}

private:
	FMCollisionShapeRef ShapeRef;
};

UMProjectileMovementComponent::UMProjectileMovementComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UMProjectileMovementComponent::InitializeComponent()
{
	ProjectileActorOwner = Cast<AMProjectileActor>(GetOwner());
	if (ensureAlways(ProjectileActorOwner.IsValid()))
	{
		TargetCollisionQueryParams.AddIgnoredActor(ProjectileActorOwner.Get());
		TargetCollisionQueryParams.AddIgnoredActor(ProjectileActorOwner->GetOwner());
	}

	Super::InitializeComponent();
}

void UMProjectileMovementComponent::TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	if (UpdatedComponent == nullptr)
	{
		Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
		return;
	}

	const UWorld* World = GetWorld();
	if (!IsValid(World))
	{
		return;
	}

	if (!ProjectileActorOwner.IsValid())
	{
		StopSimulating(FHitResult(1.0f));
		return;
	}

	const FVector LocationPrevious = UpdatedComponent->GetComponentLocation();
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Handle the case of null UpdatedComponent, because it might be cleared when something was hit in Super::TickComponent
	if (UpdatedComponent == nullptr)
	{
		return;
	}

	const FVector LocationCurrent = UpdatedComponent->GetComponentLocation();

	const FCollisionShape CollisionShapeTarget = M::Physics::MakeCollisionShapeFromShapeRef(
		ProjectileActorOwner->ProjectileConfig.TargetCollisionShapeRef);

	FHitResult TargetSweepHitResult;
	const FQuat SweepShapeRot = ProjectileActorOwner->GetActorRotation().Quaternion();
	World->SweepSingleByProfile(TargetSweepHitResult, LocationPrevious, LocationCurrent, SweepShapeRot,
	                            ProjectileActorOwner->ProjectileConfig.TargetCollisionProfileName.Name, CollisionShapeTarget,
	                            TargetCollisionQueryParams);

	[&]
	{
		if (!TargetSweepHitResult.bBlockingHit)
		{
			return;
		}

		const AActor* ActorHit = TargetSweepHitResult.GetActor();
		if (!IsValid(ActorHit))
		{
			return;
		}

		const bool bAffiliationFilterPassed = UMTeamLibrary::EvaluateAffiliationFilterForActors(
			ProjectileActorOwner->ProjectileConfig.CollisionAffiliationFilter,
			ProjectileActorOwner.Get(),
			ActorHit
		);

		if (!bAffiliationFilterPassed)
		{
			return;
		}

		UMDamageableComponent* DamageableHit = ActorHit->FindComponentByClass<UMDamageableComponent>();
		if (!IsValid(DamageableHit))
		{
			return;
		}

		if (ProjectileActorOwner->ProjectileConfig.DamageConfig == nullptr)
		{
			M::Debug::LogUserError(
				LogTemp, TEXT("Can't deal damage from projectile, because Damage Config is not set in Projectile Actor Class %s"),
				ProjectileActorOwner.Get());
			return;
		}

		StopSimulating(TargetSweepHitResult);

		const FMDamageInstanceData DamageInstanceData
		{
			ProjectileActorOwner->ProjectileConfig.DamageConfig->DamageConfig,
			MMath::FromToVectorNormalized(LocationPrevious, LocationCurrent),
			ProjectileActorOwner.Get()
		};
		DamageableHit->DealDamage(DamageInstanceData);
	}();

	if (UMDamageLibrary::IsDamageCollidersDebugEnabled())
	{
		M::Physics::DrawCollisionShape(World, CollisionShapeTarget, FTransform(SweepShapeRot, LocationCurrent), FColor::Red, false, 0);
	}
}

UMProjectileDebugComponent::UMProjectileDebugComponent()
{
	SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetGenerateOverlapEvents(false);

	bHiddenInGame = true;
	bUseEditorCompositing = true;
	CastShadow = false;
}

FPrimitiveSceneProxy* UMProjectileDebugComponent::CreateSceneProxy()
{
	const AMProjectileActor* ProjectileActor = Cast<AMProjectileActor>(GetOwner());
	if (!IsValid(ProjectileActor))
	{
		return nullptr;
	}

	return new FProjectileDebugSceneProxy(this, *ProjectileActor);
}

FBoxSphereBounds UMProjectileDebugComponent::CalcBounds(
	const FTransform& LocalToWorld) const
{
	const FCollisionShape CollisionShape = GetCollisionShape();
	const FBoxSphereBounds SphereBounds = M::Physics::GetSphereBoundsFromCollisionShape(CollisionShape, LocalToWorld);
	return SphereBounds;
}

struct FCollisionShape UMProjectileDebugComponent::GetCollisionShape(float Inflation) const
{
	const AMProjectileActor* ProjectileActor = Cast<AMProjectileActor>(GetOwner());
	if (!IsValid(ProjectileActor))
	{
		return Super::GetCollisionShape(Inflation);
	}

	const FMCollisionShapeRef CollisionShape = ProjectileActor->GetProjectileConfig().TargetCollisionShapeRef;
	const FCollisionShape CollisionShapeFromRef = M::Physics::MakeCollisionShapeFromShapeRef(CollisionShape);
	const FCollisionShape CollisionShapeInflated = CollisionShapeFromRef.Inflate(Inflation);
	return CollisionShapeInflated;
}

AMProjectileActor::AMProjectileActor()
{
	PrimaryActorTick.bCanEverTick = true;

	WallCollision = CreateDefaultSubobject<USphereComponent>(TEXT("Sphere Component"));
	WallCollision->SetSimulatePhysics(false);
	WallCollision->SetEnableGravity(false);
	RootComponent = WallCollision;

	ProjectileMovementComponent = CreateDefaultSubobject<UMProjectileMovementComponent>(TEXT("Projectile Movement Component"));
	ProjectileMovementComponent->bRotationFollowsVelocity = true;
	ProjectileMovementComponent->InitialSpeed = 0;
	ProjectileMovementComponent->MaxSpeed = 0;
	ProjectileMovementComponent->ProjectileGravityScale = 0.f;
	ProjectileMovementComponent->bIsHomingProjectile = false;
	ProjectileMovementComponent->bShouldBounce = false;
	ProjectileMovementComponent->UpdatedComponent = WallCollision;


	DebugComponent = CreateDefaultSubobject<UMProjectileDebugComponent>(TEXT("Debug Component"));
	DebugComponent->SetupAttachment(RootComponent);

	TeamComponent = CreateDefaultSubobject<UMTeamComponent>(TEXT("Team Component"));
}

void AMProjectileActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	UpdateProjectileConfigDependentData();
}

void AMProjectileActor::BeginPlay()
{
	Super::BeginPlay();

	UpdateProjectileConfigDependentData();
	MatchTeamToOwner();

	SetLifeSpan(ProjectileConfig.LifetimeMax);

	AActor* OwnerActor = GetOwner();
	if (IsValid(OwnerActor))
	{
		WallCollision->IgnoreActorWhenMoving(OwnerActor, true);
	}

	ProjectileMovementComponent->OnProjectileStop.AddDynamic(this, &AMProjectileActor::OnProjectileStop);
}

void AMProjectileActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
}

void AMProjectileActor::ParryProjectile(AActor* ParryInstigator, float SpeedMultiplier)
{
	if (bProjectileDestroyed)
	{
		return;
	}

	AActor* OwnerPrevious = GetOwner();
	if (IsValid(WallCollision))
	{
		if (IsValid(OwnerPrevious))
		{
			WallCollision->IgnoreActorWhenMoving(OwnerPrevious, false);
		}

		WallCollision->IgnoreActorWhenMoving(ParryInstigator, true);
	}

	if (IsValid(ProjectileMovementComponent))
	{
		const FVector ProjectileDirectionNew = [OwnerPrevious, ParryInstigator]() -> FVector
		{
			if (!IsValid(OwnerPrevious))
			{
				return ParryInstigator->GetActorForwardVector();
			}

			const FVector InstigatorToPreviousOwner = MMath::FromToVectorNormalized(ParryInstigator->GetActorLocation(),
			                                                                        OwnerPrevious->GetActorLocation());
			return InstigatorToPreviousOwner;
		}();

		ProjectileMovementComponent->TargetCollisionQueryParams.ClearIgnoredSourceObjects();
		ProjectileMovementComponent->TargetCollisionQueryParams.AddIgnoredActor(ParryInstigator);
		ProjectileMovementComponent->TargetCollisionQueryParams.AddIgnoredActor(this);
		
		if (IsValid(OwnerPrevious))
		{
			ProjectileMovementComponent->bIsHomingProjectile = true;
			ProjectileMovementComponent->HomingTargetComponent = OwnerPrevious->GetRootComponent();
		}

		ProjectileMovementComponent->Velocity = ProjectileDirectionNew * ProjectileConfig.Speed * SpeedMultiplier;
		ProjectileMovementComponent->InitialSpeed = ProjectileConfig.Speed * SpeedMultiplier;
		ProjectileMovementComponent->MaxSpeed = ProjectileConfig.Speed * SpeedMultiplier;
		ProjectileMovementComponent->SetUpdatedComponent(WallCollision);
		ProjectileMovementComponent->UpdateComponentVelocity();
	}

	SetActorEnableCollision(true);
	SetLifeSpan(ProjectileConfig.LifetimeMax);
	SetOwner(ParryInstigator);
	MatchTeamToOwner();
	bProjectileDestroyed = false;

	OnProjectileParried(ParryInstigator);
}

FName AMProjectileActor::GetAssignedTeamName() const
{
	if (!IsValid(TeamComponent))
	{
		return FName();
	}

	return TeamComponent->GetAssignedTeam();
}

const FMProjectileConfig& AMProjectileActor::GetProjectileConfig() const
{
	return ProjectileConfig;
}

void AMProjectileActor::OnProjectileParried_Implementation(AActor* ParryInstigator)
{
}

void AMProjectileActor::UpdateProjectileConfigDependentData_Implementation()
{
	if (IsValid(ProjectileMovementComponent))
	{
		ProjectileMovementComponent->InitialSpeed = ProjectileConfig.Speed;
		ProjectileMovementComponent->MaxSpeed = ProjectileConfig.Speed;
	}

	WallCollision->SetSphereRadius(ProjectileConfig.WallCollisionRadius);
	WallCollision->SetCollisionProfileName(ProjectileConfig.WallCollisionProfileName.Name);

	if (IsValid(DebugComponent))
	{
		DebugComponent->MarkRenderStateDirty();
	}
}

void AMProjectileActor::OnProjectileHit_Implementation(const FHitResult& ImpactResult)
{
	if (ImpactResult.IsValidBlockingHit())
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, BulletImpactFX,
		                                               ImpactResult.ImpactPoint, ImpactResult.ImpactNormal.Rotation(), FVector(1),
		                                               true, true, ENCPoolMethod::AutoRelease);
	}


	if (ActorDestroyDelay > 0)
	{
		SetLifeSpan(ActorDestroyDelay);
	}
	else
	{
		// Hacky way of allowing the projectile to be parried without handling any parry logic here
		// I'd call Destroy() here instead, but then projectile could be destroyed before we call parry on it
		SetLifeSpan(0.05f);
	}
}

void AMProjectileActor::OnProjectileStop(const FHitResult& ImpactResult)
{
	OnProjectileHit(ImpactResult);
}

void AMProjectileActor::MatchTeamToOwner()
{
	const FName TeamName = [this]() -> FName
	{
		const AActor* OwnerActor = GetOwner();
		if (!IsValid(OwnerActor))
		{
			return NAME_None;
		}

		UMTeamComponent* OwnerTeamComponent = OwnerActor->FindComponentByClass<UMTeamComponent>();
		if (!IsValid(OwnerTeamComponent))
		{
			return NAME_None;
		}

		return OwnerTeamComponent->GetAssignedTeam();
	}();

	if (ensureAlways(TeamComponent != nullptr))
	{
		TeamComponent->SetTeam(TeamName);
	}
}
