// Copyright (c) Miknios. All rights reserved.

#pragma once

#include "CoreMinimal.h"
#include "MProjectileDataTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MProjectileLibrary.generated.h"

class AMProjectileActor;
class UMHitscanProjectileDefinitionAsset;

UCLASS()
class MPROJECTILE_API UMProjectileLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "MProjectile|Library")
	static FMProjectileHitscanHitResult SpawnProjectile_Hitscan(UMHitscanProjectileDefinitionAsset* ProjectileDefinitionAsset,
	                                                            AActor* Instigator, FVector Location, FVector Direction);

	UFUNCTION(BlueprintCallable, Category = "MProjectile|Library")
	static AMProjectileActor* SpawnProjectile_Physical(TSubclassOf<AMProjectileActor> ProjectileClass, AActor* Instigator,
	                                                   FVector Location, FVector Direction);
};
