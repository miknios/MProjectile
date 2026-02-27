// Copyright (c) Miknios. All rights reserved.


#include "MProjectileDataTypes.h"

const FMProjectileHitscanHitResult FMProjectileHitscanHitResult::Invalid =
	FMProjectileHitscanHitResult(EMProjectileHitscanHitResultType::None, FHitResult(1.0f), FQuat::Identity);
