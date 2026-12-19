// Fill out your copyright notice in the Description page of Project Settings.

#include "WorldSpawner.h"
#include "../SuperGameInstance.h"
#include "../Unit/UnitManager.h"
#include "../Border/BorderManager.h"
#include "../Diplomacy/DiplomacyManager.h"
#include "../AIPlayer/AIPlayerManager.h"
#include "../City/CityActor.h"
#include "../SuperPlayerState.h"
#include "../City/CityComponent.h"
#include "../Research/ResearchComponent.h"
#include "../SuperCameraPawn.h"
#include "../SuperGameController.h"
#include "../SuperGameModeBase.h"
#include "../SaveLoad/SaveLoadManager.h"
#include "../SaveLoad/SaveLoadStruct.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "../Facility/FacilityManager.h"
#include "../Facility/FacilityActor.h"

AWorldSpawner::AWorldSpawner()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	RootComponent = RootScene;

	WorldComponent = nullptr;
	TileActorClass = AWorldTileActor::StaticClass();
	bIsSpawning = false;
	CurrentSpawnIndex = 0;
}

void AWorldSpawner::BeginPlay()
{
	Super::BeginPlay();
	
		if (UWorld* World = GetWorld())
		{
			if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(World->GetGameInstance()))
			{
				WorldComponent = SuperGameInst->GetGeneratedWorldComponent();
				
				if (WorldComponent)
				{
					UUnitManager* UnitManager = NewObject<UUnitManager>(this);
					if (UnitManager)
					{
						UnitManager->SetWorldComponent(WorldComponent);
						SuperGameInst->SetUnitManager(UnitManager);
					}
					
					// FacilityManager 생성 및 설정
					UFacilityManager* FacilityManager = NewObject<UFacilityManager>(this);
					if (FacilityManager)
					{
						// 데이터 테이블 로드 (BeginPlay가 호출되지 않을 수 있으므로 직접 호출)
						FacilityManager->LoadFacilityDataTable();
						SuperGameInst->SetFacilityManager(FacilityManager);
						
						// 시설 변경 델리게이트 구독 (자원 메시 제어용)
						FacilityManager->OnFacilityChanged.AddDynamic(this, &AWorldSpawner::OnFacilityChanged);
					}
					
					// BorderManager 생성 및 설정
					UBorderManager* BorderManager = NewObject<UBorderManager>(this);
					if (BorderManager)
					{
						BorderManager->Initialize(WorldComponent, this);
						SuperGameInst->SetBorderManager(BorderManager);
					}

					// DiplomacyManager 생성 및 설정
					UDiplomacyManager* DiplomacyManager = NewObject<UDiplomacyManager>(this);
					if (DiplomacyManager)
					{
						const int32 NumPlayers = FMath::Clamp(SuperGameInst->GetWorldConfig().PlayerCount, 2, 8);
						DiplomacyManager->Initialize(NumPlayers);
						SuperGameInst->SetDiplomacyManager(DiplomacyManager);
					}

					// AIPlayerManager 생성 및 설정
					UAIPlayerManager* AIPlayerManager = NewObject<UAIPlayerManager>(this);
					if (AIPlayerManager)
					{
						SuperGameInst->SetAIPlayerManager(AIPlayerManager);
						// Initialize()는 AssignCitiesToPlayers()에서 호출됨 (PlayerState들이 준비된 후)
					}
				}
				
			}
		}
}

void AWorldSpawner::SpawnAllTiles()
{
	// BeginPlay보다 NativeConstruct가 먼저 올 수 있음 → WorldComponent가 아직 null일 때 GI에서 한 번 더 조회
	if (!WorldComponent && GetWorld())
	{
		if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance()))
		{
			WorldComponent = SuperGameInst->GetGeneratedWorldComponent();
		}
	}
	if (!WorldComponent)
	{
		return;
	}

	if (bIsSpawning)
	{
		return;
	}

	// 기존 타일들 제거
	ClearAllTiles();

	TArray<UWorldTile*> AllTiles = WorldComponent->GetAllTiles();
	if (AllTiles.Num() == 0)
	{
		OnTileSpawnCompleted.Broadcast();
		return;
	}

	// 비동기 스폰 준비
	bIsSpawning = true;
	TilesToSpawn = AllTiles;
	CurrentSpawnIndex = 0;

	// 타이머로 비동기 스폰 시작 (매 프레임 여러 개씩 스폰)
	GetWorld()->GetTimerManager().SetTimer(
		SpawnTimerHandle,
		this,
		&AWorldSpawner::ProcessAsyncSpawn,
		0.016f, // ~60fps
		true
	);
}

void AWorldSpawner::ProcessAsyncSpawn()
{
	if (!bIsSpawning || CurrentSpawnIndex >= TilesToSpawn.Num())
	{
		bIsSpawning = false;
		GetWorld()->GetTimerManager().ClearTimer(SpawnTimerHandle);
		OnTileSpawnCompleted.Broadcast();
		return;
	}

	// 한 프레임에 여러 개 스폰 (성능 조절 가능)
	int32 SpawnPerFrame = 50; // 프레임당 50개씩 스폰
	int32 SpawnCount = 0;

	while (CurrentSpawnIndex < TilesToSpawn.Num() && SpawnCount < SpawnPerFrame)
	{
		UWorldTile* TileData = TilesToSpawn[CurrentSpawnIndex];
		if (TileData)
		{
			SpawnTileActor(TileData);
		}

		CurrentSpawnIndex++;
		SpawnCount++;
	}
}

AWorldTileActor* AWorldSpawner::SpawnTileActor(UWorldTile* TileData)
{
	if (!TileData || !GetWorld())
	{
		return nullptr;
	}

	// 스폰 파라미터 설정
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// 타일 액터 스폰
	FVector SpawnLocation = TileData->GetWorldPosition();
	FRotator SpawnRotation = FRotator::ZeroRotator;

	AWorldTileActor* TileActor = GetWorld()->SpawnActor<AWorldTileActor>(
		TileActorClass,
		SpawnLocation,
		SpawnRotation,
		SpawnParams
	);

	if (TileActor)
	{
		FVector2D HexPos = TileData->GetGridPosition();
		TileActors.Add(HexPos, TileActor);
		TileActor->SetTileData(TileData);
	}

	return TileActor;
}

void AWorldSpawner::UpdateTileVisual(FVector2D HexPosition)
{
	if (AWorldTileActor* TileActor = GetTileActorAtHex(HexPosition))
	{
		TileActor->UpdateVisual();
	}
}

AWorldTileActor* AWorldSpawner::GetTileActorAtHex(FVector2D HexPosition) const
{
	if (AWorldTileActor* const* FoundActor = TileActors.Find(HexPosition))
	{
		return *FoundActor;
	}
	return nullptr;
}

void AWorldSpawner::ClearAllTiles()
{
	ClearAllProps();

	// 모든 타일 액터 파괴
	for (auto& Pair : TileActors)
	{
		if (Pair.Value)
		{
			Pair.Value->Destroy();
		}
	}

	TileActors.Empty();
}

void AWorldSpawner::SpawnAllCities()
{
	if (!WorldComponent)
	{
		return;
	}

	ClearAllCities();
	TArray<FVector2D> CityHexes = WorldComponent->GetStartingCityHexes();
	for (const FVector2D& Hex : CityHexes)
	{
		SpawnCityActorAtHex(Hex);
	}
}

ACityActor* AWorldSpawner::SpawnCityActorAtHex(FVector2D Hex)
{
	if (!WorldComponent || !GetWorld())
	{
		return nullptr;
	}

	if (!CityActorClass)
	{
		CityActorClass = ACityActor::StaticClass();
	}

	FVector SpawnLocation = WorldComponent->HexToWorld(Hex);

	// 지형 타입에 따라 Z 오프셋 적용
	if (UWorldTile* Tile = WorldComponent->GetTileAtHex(Hex))
	{
		float ZOffset = 73.0f; // Plains 기본값
		ELandType LandType = Tile->GetLandType();
		if (LandType == ELandType::Hills)
		{
			ZOffset = 146.0f;
		}
		else if (LandType == ELandType::Mountains)
		{
			ZOffset = 219.0f;
		}
		SpawnLocation.Z += ZOffset;
	}
	FRotator SpawnRotation = FRotator::ZeroRotator;

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	ACityActor* City = GetWorld()->SpawnActor<ACityActor>(CityActorClass, SpawnLocation, SpawnRotation, SpawnParams);
	if (City)
	{
		CityActors.Add(Hex, City);
	}
	return City;
}

ACityActor* AWorldSpawner::GetCityActorAtHex(FVector2D Hex) const
{
	if (ACityActor* const* Found = CityActors.Find(Hex))
	{
		return *Found;
	}
	return nullptr;
}

void AWorldSpawner::DestroyCityActorAtHex(FVector2D Hex)
{
	// 헥스 좌표를 정수로 보정 (소수점으로 인한 맵 조회 실패 방지)
	const FVector2D IntHex(static_cast<float>(FMath::RoundToInt(Hex.X)), static_cast<float>(FMath::RoundToInt(Hex.Y)));

	if (ACityActor* const* Found = CityActors.Find(IntHex))
	{
		ACityActor* City = *Found;
		CityActors.Remove(IntHex);
		if (City)
		{
			City->Destroy();
		}
	}
}

void AWorldSpawner::ClearAllCities()
{
	for (auto& Pair : CityActors)
	{
		if (Pair.Value)
		{
			Pair.Value->Destroy();
		}
	}
	CityActors.Empty();
}

void AWorldSpawner::AssignCitiesToPlayers()
{
	USuperGameInstance* GameInstance = nullptr;
	if (UWorld* World = GetWorld())
	{
		GameInstance = Cast<USuperGameInstance>(World->GetGameInstance());
	}
	
	if (!GameInstance || !WorldComponent)
	{
		return;
	}
	
	TArray<FVector2D> CityHexes = WorldComponent->GetStartingCityHexes();
	
	for (int32 i = 0; i < CityHexes.Num(); i++)
	{
		// CityActor 가져오기
		ACityActor* City = GetCityActorAtHex(CityHexes[i]);
		if (!City)
		{
			continue;
		}
		
		ASuperPlayerState* PlayerState = GameInstance->GetPlayerState(i);
		if (!PlayerState)
		{
			continue;
		}
		
		UCityComponent* CityComponent = NewObject<UCityComponent>(PlayerState);
		if (CityComponent)
		{
			PlayerState->SetCityComponent(CityComponent);
		}
		
		PlayerState->SetCityCoordinate(CityHexes[i]);

		// 도시 머리 위 UI 초기값 설정 (국가 이름/이미지, 체력바)
		if (UCityComponent* CityComp = PlayerState->GetCityComponent())
		{
			City->UpdateCitySmogVisibility(CityComp->GetCurrentHealth(), CityComp->GetMaxHealth());
			City->UpdateSmallCityUI(PlayerState->GetCountryName(), PlayerState->GetCountryLargeImg(), CityComp->GetCurrentHealth(), CityComp->GetMaxHealth());
		}
		
		UResearchComponent* ResearchComponent = NewObject<UResearchComponent>(PlayerState);
		if (ResearchComponent)
		{
			PlayerState->SetResearchComponent(ResearchComponent);
			PlayerState->UpdateAvailableFacilities();
		}

		// 도시 중심 반경 1칸의 타일들을 소유로 설정 (초기 도시 영역)
		TArray<FVector2D> InitialTiles = WorldComponent->GetHexesInRadius(CityHexes[i], 1);
		for (const FVector2D& TileCoord : InitialTiles)
		{
			PlayerState->AddOwnedTile(TileCoord, WorldComponent);
		}
	}
	
	// 도시 배정 완료 후 초기 국경선 업데이트
	if (UBorderManager* BorderManager = GameInstance->GetBorderManager())
	{
		BorderManager->UpdateAllBorders();
	}
	
	if (UAIPlayerManager* AIPlayerManager = GameInstance->GetAIPlayerManager())
	{
		AIPlayerManager->Initialize();
	}

	if (UDiplomacyManager* DiplomacyManager = GameInstance->GetDiplomacyManager())
	{
		const int32 NumPlayers = GameInstance->GetPlayerStateCount();
		if (NumPlayers >= 2)
		{
			DiplomacyManager->Initialize(NumPlayers);
		}
	}
	
}

void AWorldSpawner::MoveCameraToPlayerCity()
{
	if (!GetWorld() || !WorldComponent)
	{
		return;
	}
	
	if (USuperGameInstance* GameInstance = Cast<USuperGameInstance>(GetWorld()->GetGameInstance()))
	{
		if (ASuperPlayerState* LocalPlayerState = GameInstance->GetLocalPlayerState())
		{
			if (LocalPlayerState->HasCity())
			{
				FVector2D CityHex = LocalPlayerState->GetCityCoordinate();
				
				// Hex 좌표를 World 좌표로 변환
				FVector CityWorldPos = WorldComponent->HexToWorld(CityHex);
				
				// PlayerController를 통해 카메라 Pawn 가져오기
				if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
				{
					if (ASuperCameraPawn* CameraPawn = Cast<ASuperCameraPawn>(PC->GetPawn()))
					{
						// 현재 카메라의 Z 좌표 유지 (높이는 그대로)
						FVector CurrentLocation = CameraPawn->GetActorLocation();
						CityWorldPos.Z = CurrentLocation.Z;
						
						CameraPawn->SetActorLocation(CityWorldPos);
						if (USpringArmComponent* SpringArm = CameraPawn->SpringArm)
						{
							const bool bLag = SpringArm->bEnableCameraLag;
							SpringArm->bEnableCameraLag = false;
							SpringArm->TickComponent(0.f, LEVELTICK_All, nullptr);
							SpringArm->bEnableCameraLag = bLag;
						}
					}
				}
			}
		}
	}
}

void AWorldSpawner::OnFacilityChanged(FVector2D TileCoordinate)
{
	RefreshHexProp(TileCoordinate);
}

UInstancedStaticMeshComponent* AWorldSpawner::GetPropComponent(UStaticMesh* Mesh, bool bDark)
{
	if (!Mesh)
	{
		return nullptr;
	}

	TMap<UStaticMesh*, UInstancedStaticMeshComponent*>& Components = bDark ? DarkPropComponents : NormalPropComponents;
	if (UInstancedStaticMeshComponent** Found = Components.Find(Mesh))
	{
		return *Found;
	}

	UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(this);
	Component->SetStaticMesh(Mesh);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetMobility(EComponentMobility::Movable);
	Component->SetRenderCustomDepth(true);
	Component->SetCustomDepthStencilValue(bDark ? 2 : 0);
	Component->SetRemoveSwap();
	Component->SetupAttachment(GetRootComponent());
	Component->RegisterComponent();
	Components.Add(Mesh, Component);
	return Component;
}

void AWorldSpawner::RemoveHexProp(FVector2D Hex)
{
	FHexPropInstance* Prop = HexProps.Find(Hex);
	if (!Prop || !Prop->Mesh || Prop->Index == INDEX_NONE)
	{
		HexProps.Remove(Hex);
		return;
	}

	TMap<UStaticMesh*, UInstancedStaticMeshComponent*>& Components = Prop->bDark ? DarkPropComponents : NormalPropComponents;
	UInstancedStaticMeshComponent** Found = Components.Find(Prop->Mesh);
	if (!Found || !*Found)
	{
		HexProps.Remove(Hex);
		return;
	}

	UInstancedStaticMeshComponent* Component = *Found;
	const int32 RemovedIndex = Prop->Index;
	const int32 LastIndex = Component->GetInstanceCount() - 1;
	const UStaticMesh* RemovedMesh = Prop->Mesh;
	const bool bRemovedDark = Prop->bDark;
	Component->RemoveInstance(RemovedIndex);

	if (RemovedIndex != LastIndex)
	{
		for (TPair<FVector2D, FHexPropInstance>& Pair : HexProps)
		{
			if (Pair.Key == Hex)
			{
				continue;
			}
			if (Pair.Value.Mesh == RemovedMesh && Pair.Value.bDark == bRemovedDark && Pair.Value.Index == LastIndex)
			{
				Pair.Value.Index = RemovedIndex;
				break;
			}
		}
	}

	HexProps.Remove(Hex);
}

void AWorldSpawner::SetHexProp(FVector2D Hex, UStaticMesh* Mesh, const FTransform& Transform, bool bDark)
{
	if (FHexPropInstance* Existing = HexProps.Find(Hex))
	{
		if (Existing->Mesh == Mesh && Existing->bDark == bDark && Existing->Index != INDEX_NONE)
		{
			TMap<UStaticMesh*, UInstancedStaticMeshComponent*>& Components = bDark ? DarkPropComponents : NormalPropComponents;
			if (UInstancedStaticMeshComponent** Found = Components.Find(Mesh))
			{
				(*Found)->UpdateInstanceTransform(Existing->Index, Transform, true, true, true);
			}
			Existing->Transform = Transform;
			return;
		}
	}

	RemoveHexProp(Hex);
	if (!Mesh)
	{
		return;
	}

	UInstancedStaticMeshComponent* Component = GetPropComponent(Mesh, bDark);
	if (!Component)
	{
		return;
	}

	FHexPropInstance Prop;
	Prop.Mesh = Mesh;
	Prop.Index = Component->AddInstance(Transform, true);
	Prop.bDark = bDark;
	Prop.Transform = Transform;
	HexProps.Add(Hex, Prop);
}

void AWorldSpawner::SetHexPropDark(FVector2D Hex, bool bDark)
{
	if (bDark)
	{
		DarkHexes.Add(Hex);
	}
	else
	{
		DarkHexes.Remove(Hex);
	}

	FHexPropInstance* Prop = HexProps.Find(Hex);
	if (!Prop || !Prop->Mesh || Prop->bDark == bDark)
	{
		return;
	}

	UStaticMesh* Mesh = Prop->Mesh;
	const FTransform Transform = Prop->Transform;
	SetHexProp(Hex, Mesh, Transform, bDark);
}

void AWorldSpawner::ClearAllProps()
{
	for (TPair<UStaticMesh*, UInstancedStaticMeshComponent*>& Pair : NormalPropComponents)
	{
		if (Pair.Value)
		{
			Pair.Value->ClearInstances();
		}
	}
	for (TPair<UStaticMesh*, UInstancedStaticMeshComponent*>& Pair : DarkPropComponents)
	{
		if (Pair.Value)
		{
			Pair.Value->ClearInstances();
		}
	}
	HexProps.Empty();
	DarkHexes.Empty();
}

void AWorldSpawner::RefreshHexProp(FVector2D Hex)
{
	UStaticMesh* Mesh = nullptr;
	FTransform Transform = FTransform::Identity;
	bool bHasFacility = false;

	if (UWorld* World = GetWorld())
	{
		if (USuperGameInstance* GameInst = Cast<USuperGameInstance>(World->GetGameInstance()))
		{
			if (UFacilityManager* FacilityManager = GameInst->GetFacilityManager())
			{
				if (AFacilityActor* Facility = FacilityManager->GetFacilityActorAtHex(Hex))
				{
					bHasFacility = true;
					Mesh = Facility->GetCurrentMesh();
					FVector Location = Facility->GetActorLocation();
					Location.Z += 10.0f;
					Transform.SetLocation(Location);
				}
			}
		}
	}

	if (!bHasFacility)
	{
		if (AWorldTileActor* TileActor = GetTileActorAtHex(Hex))
		{
			float Height = 0.0f;
			TileActor->GetDecoration(Mesh, Height);
			if (Mesh)
			{
				FVector Location = TileActor->GetActorLocation();
				Location.Z += Height;
				Transform.SetLocation(Location);
			}
		}
	}

	SetHexProp(Hex, Mesh, Transform, DarkHexes.Contains(Hex));
}

void AWorldSpawner::RestoreGameStateFromSave(const FGameSaveData& SaveData)
{
	if (!GetWorld())
	{
		return;
	}

	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst || !SuperGameInst->GetSaveLoadManager())
	{
		return;
	}

	USaveLoadManager* SaveLoadManager = SuperGameInst->GetSaveLoadManager();

	// GameInstance의 국가 목록을 세이브 데이터로 맞춤 (다른 시스템이 GetCountryNames()를 참조할 때 일치하도록)
	TArray<FName> RestoredCountryNames;
	for (const FPlayerSaveData& PlayerData : SaveData.PlayerDataArray)
	{
		int32 PlayerIndex = PlayerData.PlayerIndex;
		while (RestoredCountryNames.Num() <= PlayerIndex)
		{
			RestoredCountryNames.Add(NAME_None);
		}
		if (PlayerIndex >= 0 && PlayerIndex < RestoredCountryNames.Num())
		{
			RestoredCountryNames[PlayerIndex] = PlayerData.CountryRowName;
		}
	}
	SuperGameInst->SetCountryNames(RestoredCountryNames);

	// 라운드 정보 복원
	ASuperGameModeBase* GameMode = Cast<ASuperGameModeBase>(GetWorld()->GetAuthGameMode());
	if (GameMode && GameMode->GetTurnComponent())
	{
		GameMode->GetTurnComponent()->InitializeTurn(SaveData.CurrentRound);
	}

	// 플레이어 데이터 복원 (도시 데이터 포함)
	for (const FPlayerSaveData& PlayerData : SaveData.PlayerDataArray)
	{
		ASuperPlayerState* PlayerState = SuperGameInst->GetPlayerState(PlayerData.PlayerIndex);
		if (PlayerState)
		{
			SaveLoadManager->RestorePlayerData(PlayerData, PlayerState);
		}
	}

	// 시설 정보 복원 (월드는 이미 GenerateWorldFromSaveData()로 생성되었으므로 시설만 복원)
	if (WorldComponent && SuperGameInst->GetFacilityManager())
	{
		SaveLoadManager->RestoreWorldData(SaveData.WorldDataMap, WorldComponent, SuperGameInst->GetFacilityManager());
	}

	// 외교 데이터 복원
	if (SuperGameInst->GetDiplomacyManager())
	{
		SaveLoadManager->RestoreDiplomacyData(
			SaveData.DiplomacyStateMap,
			SaveData.DiplomacyActionHistory,
			SaveData.Attitudes,
			SaveData.NextActionId,
			SuperGameInst->GetDiplomacyManager()
		);
	}

	// 유닛 데이터 복원 (마지막에 - 스폰이 필요하므로)
	if (SuperGameInst->GetUnitManager())
	{
		for (const FPlayerSaveData& PlayerData : SaveData.PlayerDataArray)
		{
			for (const FUnitSaveData& UnitData : PlayerData.UnitDataArray)
			{
				SaveLoadManager->RestoreUnitData(UnitData, PlayerData.PlayerIndex);
			}
		}
	}

	// 타일 소유권 복원 완료 후 국경선 업데이트
	if (UBorderManager* BorderManager = SuperGameInst->GetBorderManager())
	{
		BorderManager->UpdateAllBorders();
	}

	// AIPlayerManager 초기화 (로드 시에는 플레이어 데이터 복원 후에 초기화해야 함)
	if (UAIPlayerManager* AIPlayerManager = SuperGameInst->GetAIPlayerManager())
	{
		AIPlayerManager->Initialize();
	}
}

