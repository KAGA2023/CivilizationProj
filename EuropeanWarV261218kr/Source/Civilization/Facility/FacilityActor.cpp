// Fill out your copyright notice in the Description page of Project Settings.

#include "FacilityActor.h"
#include "Components/SceneComponent.h"

AFacilityActor::AFacilityActor()
{
	PrimaryActorTick.bCanEverTick = false;

	// 루트 씬 컴포넌트 생성
	RootSceneComponent = CreateDefaultSubobject<USceneComponent>(TEXT("RootSceneComponent"));
	RootComponent = RootSceneComponent;

	// 멤버 변수 초기화
	bIsPillaged = false;
	FacilityMeshAsset = nullptr;
	PillagedMeshAsset = nullptr;
}

void AFacilityActor::SetFacilityMesh(UStaticMesh* InFacilityMesh, UStaticMesh* InPillagedMesh)
{
	FacilityMeshAsset = InFacilityMesh;
	PillagedMeshAsset = InPillagedMesh;
}

void AFacilityActor::SetPillaged(bool bInIsPillaged)
{
	bIsPillaged = bInIsPillaged;
}

void AFacilityActor::RepairFacility()
{
	SetPillaged(false);
}

UStaticMesh* AFacilityActor::GetCurrentMesh() const
{
	if (bIsPillaged && PillagedMeshAsset)
	{
		return PillagedMeshAsset;
	}
	return FacilityMeshAsset;
}

