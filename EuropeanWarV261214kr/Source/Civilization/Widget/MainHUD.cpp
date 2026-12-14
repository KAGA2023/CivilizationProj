// Fill out your copyright notice in the Description page of Project Settings.

#include "MainHUD.h"
#include "Components/TextBlock.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Spacer.h"
#include "Components/Button.h"
#include "../SuperGameInstance.h"
#include "../SuperPlayerState.h"
#include "../World/WorldComponent.h"
#include "../SuperGameState.h"
#include "../Turn/TurnComponent.h"
#include "../Turn/TurnStruct.h"
#include "../World/WorldTileActor.h"
#include "../Facility/FacilityManager.h"
#include "../World/WorldStruct.h"
#include "StrategicResourceSlotUI.h"
#include "LuxuryResourceSlotUI.h"
#include "CountrySlotUI.h"
#include "DiplomacyWidget/DiplomacyUI.h"
#include "PauseMenuWidget/PauseMenuUI.h"
#include "PauseMenuWidget/PlayerWinUI.h"
#include "PauseMenuWidget/PlayerLoseUI.h"
#include "PauseMenuWidget/AIPlayerLoseUI.h"
#include "PauseMenuWidget/OtherPlayerTurnUI.h"
#include "../Diplomacy/DiplomacyManager.h"
#include "../Diplomacy/DiplomacyStruct.h"
#include "UnitWidget/BuildFacilityUI.h"
#include "UnitWidget/UnitInfoUI.h"
#include "ResearchWidget/OpenResearchUI.h"
#include "LogWidget/LogUI.h"
#include "CombatWidget/UnitCombatUI.h"
#include "MouseWidget/MouseUI.h"
#include "../Unit/UnitManager.h"
#include "../Unit/UnitCharacterBase.h"
#include "../Combat/UnitCombatComponent.h"
#include "Engine/DataTable.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"

void UMainHUD::NativeConstruct()
{
	Super::NativeConstruct();

	// (MainHUD는 OnLoadingScreenFinished 이후 생성 가정 → 초기값 세팅 없이 아래 바인딩 후 한 번에 반영)

	// MainHUD는 로딩 완료 후 생성 → 타일/월드 이미 준비됨. 바로 바인딩
	BindCityTileClickedDelegates();
	BindBuilderTileClickedDelegates();
	BindGeneralTileClickedDelegates();
	BindCombatTileHoverDelegates();
	BindTileHoverDelegates();
	RefreshOpenResearchUI();

	// BuildFacilityUI 위젯 초기화 (Hidden으로 설정)
	if (BuildFacilityPanel)
	{
		BuildFacilityPanel->SetVisibility(ESlateVisibility::Hidden);
	}

	// UnitCombatUI 위젯 초기화 (Hidden으로 설정)
	if (UnitCombatPanel)
	{
		UnitCombatPanel->SetVisibility(ESlateVisibility::Hidden);
	}

	// UnitInfoUI 위젯 초기화 (Hidden으로 설정)
	if (UnitInfoPanel)
	{
		UnitInfoPanel->SetVisibility(ESlateVisibility::Hidden);
	}

	// DiplomacyUI 위젯 초기화 (Hidden으로 설정)
	if (DiplomacyPanel)
	{
		DiplomacyPanel->SetVisibility(ESlateVisibility::Hidden);
		// 닫기 버튼 델리게이트 바인딩
		DiplomacyPanel->OnDiplomacyUICloseButtonClicked.AddDynamic(this, &UMainHUD::CloseDiplomacyUI);
	}

	// PauseMenuUI 위젯 초기화 (Hidden으로 설정)
	if (PauseMenuPanel)
	{
		PauseMenuPanel->SetVisibility(ESlateVisibility::Hidden);
		// 델리게이트 바인딩
		BindPauseMenuUIDelegate();
	}

	// OtherPlayerTurnUI 위젯 초기화 (Hidden으로 설정)
	if (OtherPlayerTurnPanel)
	{
		OtherPlayerTurnPanel->SetVisibility(ESlateVisibility::Hidden);
	}

	// ========== 승리/패배 시스템 위젯 초기화 ==========
	// PlayerWinUI 위젯 초기화 (Hidden으로 설정)
	if (PlayerWinPanel)
	{
		PlayerWinPanel->SetVisibility(ESlateVisibility::Hidden);
	}

	// PlayerLoseUI 위젯 초기화 (Hidden으로 설정)
	if (PlayerLosePanel)
	{
		PlayerLosePanel->SetVisibility(ESlateVisibility::Hidden);
	}

	// AIPlayerLoseUI 위젯 초기화 (Hidden으로 설정)
	if (AIPlayerLosePanel)
	{
		AIPlayerLosePanel->SetVisibility(ESlateVisibility::Hidden);
		// 델리게이트 바인딩
		BindAIPlayerLoseUIDelegate();
	}

	// PauseBtn 클릭 이벤트 바인딩
	if (PauseBtn)
	{
		PauseBtn->OnClicked.AddDynamic(this, &UMainHUD::OnPauseButtonClicked);
	}

	// OpenResearchUI 위젯의 OpenResearchBtn 클릭 델리게이트 바인딩 (OpenResearchUI 애니메이션 재생)
	if (OpenResearchUIWidget)
	{
		OpenResearchUIWidget->OnOpenResearchButtonClicked.AddDynamic(this, &UMainHUD::OnResearchButtonClicked);
	}

	// PlayerState의 골드/인구 변경 델리게이트 바인딩
	BindPlayerStateDelegates();

	// FacilityManager의 시설 변경 델리게이트 바인딩
	BindFacilityDelegates();

	// UnitManager의 전투 실행 완료 델리게이트 바인딩
	BindCombatExecutedDelegate();

	// UnitManager의 선택 유닛 변경 델리게이트 바인딩
	BindSelectedUnitDelegate();

	// DiplomacyManager의 외교 델리게이트 바인딩
	BindDiplomacyDelegates();

	// 전략 자원 슬롯 초기화
	UpdateStrategicResourceSlots();

	// 사치 자원 슬롯 초기화
	UpdateLuxuryResourceSlots();

	// 국가 슬롯 초기화
	UpdateCountrySlots();


	// 골드/인구/과학 등 현재 값 한 번 반영 (MainHUD는 로딩 완료 후 생성 가정)
	UpdateHUDData();

	// OtherPlayerTurnPanel을 Hidden으로 둔 뒤에 묶어야 참가자 오버레이가 덮이지 않습니다.
	BindTurnComponent();
}

UTurnComponent* UMainHUD::GetTurnComponent() const
{
	if (UWorld* World = GetWorld())
	{
		if (const ASuperGameState* InGameState = World->GetGameState<ASuperGameState>())
		{
			return InGameState->GetTurnComponent();
		}
	}

	return nullptr;
}

void UMainHUD::BindTurnComponent()
{
	if (UTurnComponent* TurnComponent = GetTurnComponent())
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(BindTurnComponentTimerHandle);
		}

		TurnComponent->OnTurnChanged.RemoveDynamic(this, &UMainHUD::OnTurnChanged);
		TurnComponent->OnRoundChanged.RemoveDynamic(this, &UMainHUD::OnRoundChangedHandler);
		TurnComponent->OnTurnChanged.AddDynamic(this, &UMainHUD::OnTurnChanged);
		TurnComponent->OnRoundChanged.AddDynamic(this, &UMainHUD::OnRoundChangedHandler);

		const int32 RoundNum = TurnComponent->GetCurrentRoundNumber();
		if (RoundTxt)
		{
			RoundTxt->SetText(FText::FromString(FString::Printf(TEXT("%d"), RoundNum)));
		}
		if (LogUIWidget && !bInitialRoundLineAppended)
		{
			LogUIWidget->AppendRoundLine(RoundNum);
			LastAppendedRoundNumber = RoundNum;
			bInitialRoundLineAppended = true;
		}

		ApplyOtherPlayerTurnOverlay(TurnComponent->GetCurrentPlayerIndex());
		return;
	}

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			BindTurnComponentTimerHandle,
			this,
			&UMainHUD::BindTurnComponent,
			0.1f,
			true);
	}
}

void UMainHUD::ApplyOtherPlayerTurnOverlay(int32 CurrentPlayerIndex)
{
	int32 LocalPlayerIndex = 0;
	if (UWorld* World = GetWorld())
	{
		if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(World->GetGameInstance()))
		{
			LocalPlayerIndex = SuperGameInst->GetLocalPlayerIndex();
		}
	}

	if (OtherPlayerTurnPanel)
	{
		OtherPlayerTurnPanel->SetVisibility(
			CurrentPlayerIndex == LocalPlayerIndex
				? ESlateVisibility::Hidden
				: ESlateVisibility::Visible);
	}
}

void UMainHUD::UpdateHUDData()
{
	// GetGameInstance -> CastToSuperGameInstance -> GetLocalPlayerState()
	if (!GetWorld())
	{
		return;
	}

	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst)
	{
		return;
	}

	ASuperPlayerState* PlayerState = SuperGameInst->GetLocalPlayerState();
	if (!PlayerState)
	{
		return;
	}

	// Gold를 GoldTxt에 표시
	if (GoldTxt)
	{
		FString GoldString = FString::Printf(TEXT("%d"), PlayerState->Gold);
		GoldTxt->SetText(FText::FromString(GoldString));
	}

	// CalculateTotalScienceYield를 +x 형식으로 ScienceTxt에 표시
	if (ScienceTxt)
	{
		UWorldComponent* WorldComponent = SuperGameInst->GetGeneratedWorldComponent();
		if (WorldComponent)
		{
			int32 ScienceYield = PlayerState->CalculateTotalScienceYield(WorldComponent);
			FString ScienceString = FString::Printf(TEXT("+%d"), ScienceYield);
			ScienceTxt->SetText(FText::FromString(ScienceString));
		}
		else
		{
			ScienceTxt->SetText(FText::FromString(TEXT("+0")));
		}
	}

	// GetPopulation()과 GetLimitPopulation()을 x/y 형식으로 PopulationTxt에 표시
	if (PopulationTxt)
	{
		int32 Population = PlayerState->GetPopulation();
		int32 LimitPopulation = PlayerState->GetLimitPopulation();
		FString PopulationString = FString::Printf(TEXT("%d/%d"), Population, LimitPopulation);
		PopulationTxt->SetText(FText::FromString(PopulationString));
	}

	// 현재 라운드를 RoundTxt에 표시 (GameState → TurnComponent → GetCurrentRoundNumber)
	if (RoundTxt)
	{
		if (UTurnComponent* TurnComponent = GetTurnComponent())
		{
			int32 RoundNumber = TurnComponent->GetCurrentRoundNumber();
			RoundTxt->SetText(FText::FromString(FString::Printf(TEXT("%d"), RoundNumber)));
		}
	}
}

void UMainHUD::OnTurnChanged(FTurnStruct NewTurn)
{
	// 턴이 변경될 때마다 HUD 데이터 업데이트
	UpdateHUDData();
	
	// 턴 종료 시 전투 UI 및 시설 UI, 외교 UI, 유닛 정보 UI 닫기
	CloseCombatUI();
	CloseFacilityUI();
	CloseDiplomacyUI();
	CloseUnitInfoUI();

	int32 CurrentPlayerIndex = NewTurn.PlayerIndex;
	if (UTurnComponent* TurnComponent = GetTurnComponent())
	{
		CurrentPlayerIndex = TurnComponent->GetCurrentPlayerIndex();
	}
	ApplyOtherPlayerTurnOverlay(CurrentPlayerIndex);
}

void UMainHUD::OnRoundChangedHandler(FTurnStruct NewTurn)
{
	// RoundTxt에 현재 라운드 반영 (라운드 변경 시마다 갱신)
	if (RoundTxt)
	{
		RoundTxt->SetText(FText::FromString(FString::Printf(TEXT("%d"), NewTurn.RoundNumber)));
	}
	// 같은 라운드가 두 번 찍히는 것 방지 (델리게이트 중복 호출 또는 로드 직후 타이밍 이슈)
	if (LogUIWidget && NewTurn.RoundNumber != LastAppendedRoundNumber)
	{
		LogUIWidget->AppendRoundLine(NewTurn.RoundNumber);
		LastAppendedRoundNumber = NewTurn.RoundNumber;
	}
}

void UMainHUD::OnPlayerCityTileClicked()
{
	// 도시 타일 클릭 시 UI가 열려있으면 닫기
	if (bIsFacilityUIOpen)
	{
		CloseFacilityUI();
	}
	
	// 도시 타일 클릭 시 OnCityTileClicked 델리게이트 브로드캐스트
	OnCityTileClicked.Broadcast();
}

void UMainHUD::OnBuilderTileClickedHandler(UWorldTile* Tile, FVector2D TileCoordinate)
{
	if (!BuildFacilityPanel || !Tile)
	{
		return;
	}

	// 이미 열려있고 같은 타일이면 아무것도 안함 (중복 방지)
	if (bIsFacilityUIOpen && CurrentOpenFacilityTile == TileCoordinate)
	{
		return;
	}

	// 다른 타일이거나 새로 열어야 하는 경우: 기존 UI 닫고 새로 열기
	if (bIsFacilityUIOpen)
	{
		CloseFacilityUI();
	}

	// 새 타일로 UI 열기
	BuildFacilityPanel->SetupForTile(Tile);
	BuildFacilityPanel->SetVisibility(ESlateVisibility::Visible);
	CurrentOpenFacilityTile = TileCoordinate;
	bIsFacilityUIOpen = true;
}

void UMainHUD::BindCityTileClickedDelegates()
{
	if (!GetWorld())
	{
		return;
	}
	
	// 모든 WorldTileActor 찾기
	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AWorldTileActor::StaticClass(), FoundActors);

	// 각 WorldTileActor의 OnPlayerCityTileClicked 델리게이트 바인딩
	for (AActor* Actor : FoundActors)
	{
		if (AWorldTileActor* TileActor = Cast<AWorldTileActor>(Actor))
		{
			TileActor->OnPlayerCityTileClicked.AddDynamic(this, &UMainHUD::OnPlayerCityTileClicked);
		}
	}
}

void UMainHUD::BindBuilderTileClickedDelegates()
{
	if (!GetWorld())
	{
		return;
	}

	// 모든 WorldTileActor 찾기
	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AWorldTileActor::StaticClass(), FoundActors);

	// 각 WorldTileActor의 OnBuilderTileClicked 델리게이트 바인딩
	for (AActor* Actor : FoundActors)
	{
		if (AWorldTileActor* TileActor = Cast<AWorldTileActor>(Actor))
		{
			TileActor->OnBuilderTileClicked.AddDynamic(this, &UMainHUD::OnBuilderTileClickedHandler);
		}
	}
}

void UMainHUD::BindGeneralTileClickedDelegates()
{
	if (!GetWorld())
	{
		return;
	}

	// 모든 WorldTileActor 찾기
	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AWorldTileActor::StaticClass(), FoundActors);

	// 각 WorldTileActor의 OnGeneralTileClicked 델리게이트 바인딩
	for (AActor* Actor : FoundActors)
	{
		if (AWorldTileActor* TileActor = Cast<AWorldTileActor>(Actor))
		{
			TileActor->OnGeneralTileClicked.AddDynamic(this, &UMainHUD::OnGeneralTileClickedHandler);
		}
	}
}

void UMainHUD::BindCombatTileHoverDelegates()
{
	if (!GetWorld())
	{
		return;
	}

	// 모든 WorldTileActor 찾기
	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AWorldTileActor::StaticClass(), FoundActors);

	// 각 WorldTileActor의 전투 호버 델리게이트 바인딩
	for (AActor* Actor : FoundActors)
	{
		if (AWorldTileActor* TileActor = Cast<AWorldTileActor>(Actor))
		{
			TileActor->OnCombatTileHoverBegin.AddDynamic(this, &UMainHUD::OnCombatTileHoverBeginHandler);
			TileActor->OnCombatTileHoverEnd.AddDynamic(this, &UMainHUD::OnCombatTileHoverEndHandler);
		}
	}
}

void UMainHUD::BindTileHoverDelegates()
{
	if (!GetWorld())
	{
		return;
	}

	// 모든 WorldTileActor 찾기
	TArray<AActor*> FoundActors;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AWorldTileActor::StaticClass(), FoundActors);

	// 각 WorldTileActor의 타일 호버 델리게이트 바인딩
	for (AActor* Actor : FoundActors)
	{
		if (AWorldTileActor* TileActor = Cast<AWorldTileActor>(Actor))
		{
			// 기존 바인딩 해제
			TileActor->OnTileHoverBegin.RemoveDynamic(this, &UMainHUD::OnTileHoverBeginHandler);
			TileActor->OnTileHoverEnd.RemoveDynamic(this, &UMainHUD::OnTileHoverEndHandler);
			
			// 새로운 바인딩
			TileActor->OnTileHoverBegin.AddDynamic(this, &UMainHUD::OnTileHoverBeginHandler);
			TileActor->OnTileHoverEnd.AddDynamic(this, &UMainHUD::OnTileHoverEndHandler);
		}
	}
}

void UMainHUD::BindCombatExecutedDelegate()
{
	if (!GetWorld())
	{
		return;
	}

	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst)
	{
		return;
	}

	UUnitManager* UnitManager = SuperGameInst->GetUnitManager();
	if (!UnitManager)
	{
		return;
	}

	// 기존 바인딩 해제
	UnitManager->OnCombatExecuted.RemoveDynamic(this, &UMainHUD::OnCombatExecutedHandler);

	// 새로운 바인딩
	UnitManager->OnCombatExecuted.AddDynamic(this, &UMainHUD::OnCombatExecutedHandler);
}

void UMainHUD::BindPlayerStateDelegates()
{
	if (!GetWorld()) return;
	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst) return;
	ASuperPlayerState* PlayerState = SuperGameInst->GetLocalPlayerState();
	if (!PlayerState) return;

	// 기존 바인딩 해제
	PlayerState->OnGoldChanged.RemoveDynamic(this, &UMainHUD::OnGoldChanged);
	PlayerState->OnPopulationChanged.RemoveDynamic(this, &UMainHUD::OnPopulationChanged);
	PlayerState->OnStrategicResourceStockChanged.RemoveDynamic(this, &UMainHUD::OnStrategicResourceStockChanged);
	PlayerState->OnLuxuryResourceChanged.RemoveDynamic(this, &UMainHUD::OnLuxuryResourceChanged);
	PlayerState->OnPlayerVictoryDelegate.RemoveDynamic(this, &UMainHUD::OnPlayerVictory);
	PlayerState->OnPlayerDefeatedDelegate.RemoveDynamic(this, &UMainHUD::OnPlayerDefeated);
	PlayerState->OnAIPlayerDefeatedDelegate.RemoveDynamic(this, &UMainHUD::OnAIPlayerDefeated);

	// 새로운 바인딩
	PlayerState->OnGoldChanged.AddDynamic(this, &UMainHUD::OnGoldChanged);
	PlayerState->OnPopulationChanged.AddDynamic(this, &UMainHUD::OnPopulationChanged);
	PlayerState->OnStrategicResourceStockChanged.AddDynamic(this, &UMainHUD::OnStrategicResourceStockChanged);
	PlayerState->OnLuxuryResourceChanged.AddDynamic(this, &UMainHUD::OnLuxuryResourceChanged);
	PlayerState->OnPlayerVictoryDelegate.AddDynamic(this, &UMainHUD::OnPlayerVictory);
	PlayerState->OnPlayerDefeatedDelegate.AddDynamic(this, &UMainHUD::OnPlayerDefeated);
	PlayerState->OnAIPlayerDefeatedDelegate.AddDynamic(this, &UMainHUD::OnAIPlayerDefeated);
}

void UMainHUD::OnGoldChanged(int32 NewGold)
{
	// 골드 변경 시 HUD 업데이트
	UpdateHUDData();
}

void UMainHUD::OnPopulationChanged(int32 NewPopulation)
{
	// 인구 변경 시 HUD 업데이트
	UpdateHUDData();
}

void UMainHUD::BindFacilityDelegates()
{
	if (!GetWorld())
	{
		return;
	}

	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst)
	{
		return;
	}

	UFacilityManager* FacilityManager = SuperGameInst->GetFacilityManager();
	if (!FacilityManager)
	{
		return;
	}

	// 기존 바인딩 해제 후 새로 바인딩
	UnbindFacilityDelegates();

	// 시설 변경 델리게이트 바인딩
	FacilityManager->OnFacilityChanged.AddDynamic(this, &UMainHUD::OnFacilityChanged);
}

void UMainHUD::UnbindFacilityDelegates()
{
	if (!GetWorld())
	{
		return;
	}

	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst)
	{
		return;
	}

	UFacilityManager* FacilityManager = SuperGameInst->GetFacilityManager();
	if (FacilityManager)
	{
		// 델리게이트 바인딩 해제
		FacilityManager->OnFacilityChanged.RemoveDynamic(this, &UMainHUD::OnFacilityChanged);
	}
}

void UMainHUD::OnFacilityChanged(FVector2D TileCoordinate)
{
	// 시설 변경 시 HUD 업데이트 (시설로 인한 타일 생산량 변화 반영)
	UpdateHUDData();
	
	// 현재 열린 타일에서 시설이 변경되었으면 UI 닫기 (건설 완료 후 닫기)
	if (bIsFacilityUIOpen && CurrentOpenFacilityTile == TileCoordinate)
	{
		CloseFacilityUI();
	}
}

void UMainHUD::OnGeneralTileClickedHandler(FVector2D TileCoordinate)
{
	// 일반 타일 클릭 시: UI가 열려있으면 닫기 (마지막 클릭한 타일이 건설자 타일이 아니면 닫기)
	if (bIsFacilityUIOpen)
	{
		CloseFacilityUI();
	}
}

void UMainHUD::OnCombatTileHoverBeginHandler(UWorldTile* Tile)
{
	if (!Tile || !UnitCombatPanel || !GetWorld())
	{
		return;
	}

	int32 LocalPlayerIndex = 0;
	if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance()))
	{
		LocalPlayerIndex = SuperGameInst->GetLocalPlayerIndex();
	}
	if (UTurnComponent* TurnComponent = GetTurnComponent())
	{
		if (TurnComponent->GetCurrentPlayerIndex() != LocalPlayerIndex)
		{
			return;
		}
	}

	// UnitManager 가져오기
	if (UWorld* World = GetWorld())
	{
		if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(World->GetGameInstance()))
		{
			if (UUnitManager* UnitManager = SuperGameInst->GetUnitManager())
			{
				// 첫 번째 전투 선택이 있는지 확인
				if (!UnitManager->HasCombatFirstSelection())
				{
					return; // 첫 번째 전투 선택이 없으면 무시
				}

				FVector2D HoverHexPos = Tile->GetGridPosition();
				
				// WorldComponent 가져오기
				UWorldComponent* WorldComponent = SuperGameInst->GetGeneratedWorldComponent();
				if (!WorldComponent)
				{
					return;
				}
				
				// 호버한 타일에 유닛이 있는지 확인
				AUnitCharacterBase* Defender = UnitManager->GetUnitAtHex(HoverHexPos);
				// 도시 타일인지 확인
				bool bIsCityTile = WorldComponent->IsCityAtHex(HoverHexPos);
				
				// 유닛도 없고 도시도 아니면 무시
				if (!Defender && !bIsCityTile)
				{
					return;
				}

				// 첫 번째 선택된 타일의 공격자 가져오기
				UWorldTile* FirstSelectedTile = UnitManager->GetCombatFirstSelectedTile();
				if (!FirstSelectedTile)
				{
					return;
				}

				FVector2D AttackerHexPos = FirstSelectedTile->GetGridPosition();
				AUnitCharacterBase* Attacker = UnitManager->GetUnitAtHex(AttackerHexPos);
				if (!Attacker)
				{
					return;
				}

				// 공격 가능한 유닛인지 확인 (FUnitBaseStat::CanAttack)
				if (UUnitStatusComponent* AttackerStatus = Attacker->GetUnitStatusComponent())
				{
					FUnitBaseStat BaseStat = AttackerStatus->GetBaseStat();
					if (!BaseStat.CanAttack)
					{
						return; // 공격 불가능한 유닛
					}
				}
				else
				{
					return; // 상태 컴포넌트가 없으면 무시
				}

				const int32 AttackerPlayerIndex = Attacker->GetPlayerIndex();

				// 같은 타일을 호버한 경우 무시 (중복 방지)
				if (bIsCombatUIOpen && CurrentCombatHoverTile == HoverHexPos)
				{
					return;
				}

				// 다른 타일이거나 새로 열어야 하는 경우: 기존 UI 닫고 새로 열기
				if (bIsCombatUIOpen)
				{
					CloseCombatUI();
				}

				// 도시 공격인 경우
				if (bIsCityTile)
				{
					// 도시 소유 플레이어 찾기
					UCityComponent* CityComponent = nullptr;
					int32 CityOwnerPlayerIndex = -1;
					int32 TotalPlayerCount = SuperGameInst->GetPlayerStateCount();
					for (int32 i = 0; i < TotalPlayerCount; i++)
					{
						if (ASuperPlayerState* PlayerState = SuperGameInst->GetPlayerState(i))
						{
							if (PlayerState->HasCity() && PlayerState->GetCityCoordinate() == HoverHexPos)
							{
								CityComponent = PlayerState->GetCityComponent();
								CityOwnerPlayerIndex = i;
								break;
							}
						}
					}
					
					if (!CityComponent)
					{
						return;
					}

					// 아군 도시면 전투 예측 UI 표시 안 함
					if (AttackerPlayerIndex == CityOwnerPlayerIndex)
					{
						return;
					}
					
					// 도시 공격 가능 여부 확인
					if (UUnitCombatComponent* CombatComp = Attacker->GetUnitCombatComponent())
					{
						if (!CombatComp->CanExecuteCombatAgainstCity(Attacker, CityComponent, AttackerHexPos, HoverHexPos))
						{
							return; // 공격 불가능
						}
					}
					else
					{
						return; // 전투 컴포넌트가 없으면 무시
					}
					
					// 도시 공격 UI 설정 및 표시
					UnitCombatPanel->SetupForCombatAgainstCity(Attacker, CityComponent, AttackerHexPos, HoverHexPos);
					UnitCombatPanel->SetVisibility(ESlateVisibility::Visible);
					CurrentCombatHoverTile = HoverHexPos;
					bIsCombatUIOpen = true;
				}
				// 유닛 vs 유닛 전투인 경우
				else if (Defender)
				{
					// 아군 유닛이면 전투 예측 UI 표시 안 함
					if (AttackerPlayerIndex == Defender->GetPlayerIndex())
					{
						return;
					}

					// UnitCombatComponent를 통한 통합 검증 (단순화!)
					if (UUnitCombatComponent* CombatComp = Attacker->GetUnitCombatComponent())
					{
						if (!CombatComp->CanExecuteCombat(Attacker, Defender, AttackerHexPos, HoverHexPos))
						{
							return; // 공격 불가능
						}
					}
					else
					{
						return; // 전투 컴포넌트가 없으면 무시
					}

					// 전투 UI 설정 및 표시
					UnitCombatPanel->SetupForCombat(Attacker, Defender, AttackerHexPos, HoverHexPos);
					UnitCombatPanel->SetVisibility(ESlateVisibility::Visible);
					CurrentCombatHoverTile = HoverHexPos;
					bIsCombatUIOpen = true;
				}
			}
		}
	}
}

void UMainHUD::OnCombatTileHoverEndHandler(UWorldTile* Tile)
{
	// 호버 종료 시 UI 닫기
	CloseCombatUI();
}

void UMainHUD::OnTileHoverBeginHandler(UWorldTile* Tile)
{
	if (!MousePanel || !Tile)
	{
		return;
	}
	// 오버레이 위젯이 하나라도 보이면 타일 정보 숨김 (W_Mouse 잠깐 보였다 사라지는 현상 방지)
	auto IsInvisible = [](UWidget* W) { return !W || W->GetVisibility() != ESlateVisibility::Visible; };
	if (IsInvisible(DiplomacyPanel) && IsInvisible(PauseMenuPanel) && IsInvisible(OtherPlayerTurnPanel)
		&& IsInvisible(PlayerWinPanel) && IsInvisible(PlayerLosePanel) && IsInvisible(AIPlayerLosePanel))
	{
		MousePanel->ShowTileInfo(Tile);
	}
}

void UMainHUD::OnTileHoverEndHandler(UWorldTile* Tile)
{
	if (MousePanel)
	{
		MousePanel->HideTileInfo();
	}
}

void UMainHUD::OnCombatExecutedHandler()
{
	// 전투 실행 완료 시 UI 닫기
	CloseCombatUI();
}

void UMainHUD::CloseCombatUI()
{
	if (UnitCombatPanel)
	{
		UnitCombatPanel->SetVisibility(ESlateVisibility::Hidden);
	}
	CurrentCombatHoverTile = FVector2D::ZeroVector;
	bIsCombatUIOpen = false;
}

void UMainHUD::BindSelectedUnitDelegate()
{
	if (!GetWorld()) return;
	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst) return;
	UUnitManager* UnitManager = SuperGameInst->GetUnitManager();
	if (!UnitManager) return;
	UnitManager->OnSelectedUnitChanged.RemoveDynamic(this, &UMainHUD::OnSelectedUnitChangedHandler);
	UnitManager->OnSelectedUnitChanged.AddDynamic(this, &UMainHUD::OnSelectedUnitChangedHandler);
}

void UMainHUD::OnSelectedUnitChangedHandler(AUnitCharacterBase* NewSelectedUnit)
{
	if (!UnitInfoPanel)
	{
		return;
	}
	USuperGameInstance* SuperGameInstForSelect = GetWorld() ? Cast<USuperGameInstance>(GetWorld()->GetGameInstance()) : nullptr;
	const int32 LocalPlayerIndex = SuperGameInstForSelect ? SuperGameInstForSelect->GetLocalPlayerIndex() : 0;
	// 내 유닛 선택 시 UnitInfoUI 표시
	if (NewSelectedUnit && NewSelectedUnit->GetPlayerIndex() == LocalPlayerIndex)
	{
		UnitInfoPanel->SetupForUnit(NewSelectedUnit);
		UnitInfoPanel->SetVisibility(ESlateVisibility::Visible);

		UUnitManager* UnitManager = SuperGameInstForSelect ? SuperGameInstForSelect->GetUnitManager() : nullptr;
		UWorldComponent* WorldComponent = SuperGameInstForSelect ? SuperGameInstForSelect->GetGeneratedWorldComponent() : nullptr;

		if (UnitManager && UnitManager->IsBuilderUnit(NewSelectedUnit))
		{
			// 건설자 선택 시(타일 클릭 없이 유닛만 클릭한 경우 포함) BuildFacilityPanel을 건설자 타일로 열기
			if (BuildFacilityPanel && WorldComponent)
			{
				FVector2D BuilderHex = UnitManager->GetHexPositionForUnit(NewSelectedUnit);
				if (UWorldTile* BuilderTile = WorldComponent->GetTileAtHex(BuilderHex))
				{
					BuildFacilityPanel->SetupForTile(BuilderTile);
					BuildFacilityPanel->SetVisibility(ESlateVisibility::Visible);
					CurrentOpenFacilityTile = BuilderHex;
					bIsFacilityUIOpen = true;
				}
			}
		}
		else if (bIsFacilityUIOpen)
		{
			// 건설자가 아닌 유닛으로 바꾼 경우 BuildFacilityPanel 닫기
			CloseFacilityUI();
		}
	}
	else
	{
		CloseUnitInfoUI();
	}
}

void UMainHUD::CloseUnitInfoUI()
{
	if (UnitInfoPanel)
	{
		UnitInfoPanel->SetVisibility(ESlateVisibility::Hidden);
	}
	// UnitInfoPanel이 꺼질 때 BuildFacilityPanel도 동일 타이밍에 함께 숨김
	if (BuildFacilityPanel)
	{
		BuildFacilityPanel->SetVisibility(ESlateVisibility::Hidden);
	}
	CurrentOpenFacilityTile = FVector2D::ZeroVector;
	bIsFacilityUIOpen = false;
}

void UMainHUD::CloseFacilityUI()
{
	if (BuildFacilityPanel)
	{
		BuildFacilityPanel->SetVisibility(ESlateVisibility::Hidden);
	}
	CurrentOpenFacilityTile = FVector2D::ZeroVector;
	bIsFacilityUIOpen = false;
}

void UMainHUD::OnStrategicResourceStockChanged(EStrategicResource Resource, int32 NewStock)
{
	// 전략 자원 보유량 변경 시 슬롯 업데이트
	UpdateStrategicResourceSlots();
}

void UMainHUD::OnLuxuryResourceChanged(ELuxuryResource Resource, int32 NewAmount)
{
	UpdateLuxuryResourceSlots();
}

void UMainHUD::NativeDestruct()
{
	// 델리게이트 바인딩 해제
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(BindTurnComponentTimerHandle);

		if (UTurnComponent* TurnComponent = GetTurnComponent())
		{
			TurnComponent->OnTurnChanged.RemoveDynamic(this, &UMainHUD::OnTurnChanged);
			TurnComponent->OnRoundChanged.RemoveDynamic(this, &UMainHUD::OnRoundChangedHandler);
		}

		// 모든 WorldTileActor의 OnPlayerCityTileClicked 델리게이트 바인딩 해제
		TArray<AActor*> FoundActors;
		UGameplayStatics::GetAllActorsOfClass(GetWorld(), AWorldTileActor::StaticClass(), FoundActors);

		for (AActor* Actor : FoundActors)
		{
			if (AWorldTileActor* TileActor = Cast<AWorldTileActor>(Actor))
			{
				TileActor->OnPlayerCityTileClicked.RemoveDynamic(this, &UMainHUD::OnPlayerCityTileClicked);
				TileActor->OnBuilderTileClicked.RemoveDynamic(this, &UMainHUD::OnBuilderTileClickedHandler);
				TileActor->OnGeneralTileClicked.RemoveDynamic(this, &UMainHUD::OnGeneralTileClickedHandler);
				TileActor->OnCombatTileHoverBegin.RemoveDynamic(this, &UMainHUD::OnCombatTileHoverBeginHandler);
				TileActor->OnCombatTileHoverEnd.RemoveDynamic(this, &UMainHUD::OnCombatTileHoverEndHandler);
				TileActor->OnTileHoverBegin.RemoveDynamic(this, &UMainHUD::OnTileHoverBeginHandler);
				TileActor->OnTileHoverEnd.RemoveDynamic(this, &UMainHUD::OnTileHoverEndHandler);
			}
		}

		// DiplomacyManager 델리게이트 바인딩 해제
		UnbindDiplomacyDelegates();

		// PlayerState 델리게이트 바인딩 해제
		if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance()))
		{
			if (ASuperPlayerState* PlayerState = SuperGameInst->GetLocalPlayerState())
			{
				PlayerState->OnGoldChanged.RemoveDynamic(this, &UMainHUD::OnGoldChanged);
				PlayerState->OnPopulationChanged.RemoveDynamic(this, &UMainHUD::OnPopulationChanged);
				PlayerState->OnStrategicResourceStockChanged.RemoveDynamic(this, &UMainHUD::OnStrategicResourceStockChanged);
				PlayerState->OnLuxuryResourceChanged.RemoveDynamic(this, &UMainHUD::OnLuxuryResourceChanged);
			}
		}

		// FacilityManager 델리게이트 바인딩 해제
		UnbindFacilityDelegates();

		// UnitManager의 전투 실행 완료 / 선택 유닛 변경 델리게이트 바인딩 해제
		if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance()))
		{
			if (UUnitManager* UnitManager = SuperGameInst->GetUnitManager())
			{
				UnitManager->OnCombatExecuted.RemoveDynamic(this, &UMainHUD::OnCombatExecutedHandler);
				UnitManager->OnSelectedUnitChanged.RemoveDynamic(this, &UMainHUD::OnSelectedUnitChangedHandler);
			}
		}
	}

	// 전략 자원 슬롯 정리
	ClearStrategicResourceSlots();

	// 사치 자원 슬롯 정리
	ClearLuxuryResourceSlots();

	Super::NativeDestruct();
}

void UMainHUD::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// MouseUI가 설정되어 있으면 마우스 위치를 따라가도록 업데이트
	if (MousePanel)
	{
		// 뷰포트에서 마우스 위치 가져오기 (뷰포트 좌표 그대로 사용)
		FVector2D MousePositionViewport = UWidgetLayoutLibrary::GetMousePositionOnViewport(GetWorld());
		
		// 마우스 오른쪽으로 20픽셀 오프셋
		FVector2D WidgetPosition = MousePositionViewport;
		WidgetPosition.X += 20.0f;
		
		// 부모 위젯 기준으로 렌더링 위치 설정
		MousePanel->SetRenderTranslation(WidgetPosition);
	}
}

void UMainHUD::UpdateStrategicResourceSlots()
{
	if (!StrategicResourceHB)
	{
		return;
	}

	if (!GetWorld())
	{
		return;
	}

	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst)
	{
		return;
	}

	ASuperPlayerState* PlayerState = SuperGameInst->GetLocalPlayerState();
	if (!PlayerState)
	{
		return;
	}

	UWorldComponent* WorldComponent = SuperGameInst->GetGeneratedWorldComponent();
	if (!WorldComponent)
	{
		return;
	}

	UDataTable* StrategicResourceDataTable = WorldComponent->GetStrategicResourceDataTable();
	if (!StrategicResourceDataTable)
	{
		return;
	}

	// 기존 슬롯 제거
	ClearStrategicResourceSlots();

	const TMap<EStrategicResource, int32>& Stocks = PlayerState->OwnedStrategicResourceStocks;

	// 데이터 테이블 기준으로 모든 전략자원 슬롯 생성 (처음부터 0개여도 표시)
	TArray<FName> RowNames = StrategicResourceDataTable->GetRowNames();
	for (const FName& RowName : RowNames)
	{
		FStrategicResourceData* ResourceData = StrategicResourceDataTable->FindRow<FStrategicResourceData>(RowName, TEXT("StrategicResourceSlots"));
		if (!ResourceData || ResourceData->StrategicResource == EStrategicResource::None)
		{
			continue;
		}

		// 보유량은 플레이어 맵에서 조회 (없으면 0)
		int32 Stock = 0;
		if (const int32* Found = Stocks.Find(ResourceData->StrategicResource))
		{
			Stock = *Found;
		}

		// StrategicResourceSlotUI 클래스 로드
		UClass* SlotClass = LoadClass<UStrategicResourceSlotUI>(nullptr, TEXT("/Game/Civilization/Widget/W_StrategicResourceSlot.W_StrategicResourceSlot_C"));
		if (!SlotClass)
		{
			continue;
		}

		UStrategicResourceSlotUI* ResourceSlot = CreateWidget<UStrategicResourceSlotUI>(this, SlotClass);
		if (ResourceSlot)
		{
			// 아이콘 설정
			UTexture2D* ResourceIcon = nullptr;
			if (!ResourceData->ResourceIcon.IsNull())
			{
				ResourceIcon = ResourceData->ResourceIcon.LoadSynchronous();
			}
			ResourceSlot->SetResourceIcon(ResourceIcon);

			// 수량 설정 (0 포함)
			ResourceSlot->SetResourceStockText(Stock);

			StrategicResourceHB->AddChild(ResourceSlot);
			ResourceSlot->SetVisibility(ESlateVisibility::Visible);
		}
	}

	// 전략자원 0개여도 영역은 항상 표시
	StrategicResourceHB->SetVisibility(ESlateVisibility::Visible);
}

void UMainHUD::ClearStrategicResourceSlots()
{
	if (StrategicResourceHB)
	{
		StrategicResourceHB->ClearChildren();
	}
}

void UMainHUD::UpdateLuxuryResourceSlots()
{
	if (!LuxuryResourceHB)
	{
		return;
	}

	if (!GetWorld())
	{
		return;
	}

	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst)
	{
		return;
	}

	ASuperPlayerState* PlayerState = SuperGameInst->GetLocalPlayerState();
	if (!PlayerState)
	{
		return;
	}

	UWorldComponent* WorldComponent = SuperGameInst->GetGeneratedWorldComponent();
	if (!WorldComponent)
	{
		return;
	}

	UDataTable* LuxuryResourceDataTable = WorldComponent->GetLuxuryResourceDataTable();
	if (!LuxuryResourceDataTable)
	{
		return;
	}

	ClearLuxuryResourceSlots();

	const TMap<ELuxuryResource, int32>& Resources = PlayerState->OwnedLuxuryResources;

	bool bHasAny = false;
	for (const auto& Pair : Resources)
	{
		ELuxuryResource Resource = Pair.Key;
		int32 Amount = Pair.Value;

		// 보유량이 0보다 큰 경우만 슬롯 생성
		if (Amount <= 0)
		{
			continue;
		}
		bHasAny = true;

		FString EnumString = UEnum::GetValueAsString(Resource);
		FString ResourceName = EnumString.RightChop(EnumString.Find(TEXT("::")) + 2);
		FLuxuryResourceData* ResourceData = LuxuryResourceDataTable->FindRow<FLuxuryResourceData>(FName(*ResourceName), TEXT("LuxuryResourceSlots"));
		if (!ResourceData)
		{
			continue;
		}

		UClass* SlotClass = LoadClass<ULuxuryResourceSlotUI>(nullptr, TEXT("/Game/Civilization/Widget/W_LuxuryResourceSlot.W_LuxuryResourceSlot_C"));
		if (!SlotClass)
		{
			continue;
		}

		ULuxuryResourceSlotUI* ResourceSlot = CreateWidget<ULuxuryResourceSlotUI>(this, SlotClass);
		if (ResourceSlot)
		{
			UTexture2D* ResourceIcon = nullptr;
			if (!ResourceData->ResourceIcon.IsNull())
			{
				ResourceIcon = ResourceData->ResourceIcon.LoadSynchronous();
			}
			ResourceSlot->SetResourceIcon(ResourceIcon);

			LuxuryResourceHB->AddChild(ResourceSlot);
			ResourceSlot->SetVisibility(ESlateVisibility::Visible);
		}
	}

	if (bHasAny)
	{
		LuxuryResourceHB->SetVisibility(ESlateVisibility::Visible);
	}
	else
	{
		LuxuryResourceHB->SetVisibility(ESlateVisibility::Hidden);
	}
}

void UMainHUD::ClearLuxuryResourceSlots()
{
	if (LuxuryResourceHB)
	{
		LuxuryResourceHB->ClearChildren();
	}
}

void UMainHUD::UpdateCountrySlots()
{
	if (!CountryHB)
	{
		return;
	}

	if (!GetWorld())
	{
		return;
	}

	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst)
	{
		return;
	}

	// 기존 슬롯 제거
	ClearCountrySlots();

	// 왼쪽 공간을 채울 Spacer 추가 (오른쪽 정렬을 위해)
	USpacer* LeftSpacer = NewObject<USpacer>(this);
	if (LeftSpacer)
	{
		CountryHB->AddChild(LeftSpacer);
		if (UHorizontalBoxSlot* SpacerSlot = Cast<UHorizontalBoxSlot>(LeftSpacer->Slot))
		{
			SpacerSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
	}

	TArray<ASuperPlayerState*> PlayerStates = SuperGameInst->PlayerStates;
	bool bHasAnyCountry = false;
	for (ASuperPlayerState* PlayerState : PlayerStates)
	{
		if (!PlayerState)
		{
			continue;
		}

		// 내 슬롯은 제외 (상대/AI만 표시)
		int32 PlayerIndex = PlayerState->PlayerIndex;
		if (PlayerIndex == SuperGameInst->GetLocalPlayerIndex())
		{
			continue;
		}
		bHasAnyCountry = true;

		// CountrySlotUI 클래스 로드 (패키징 시에도 동작하도록 World outer로 재시도)
		UClass* SlotClass = LoadClass<UCountrySlotUI>(nullptr, TEXT("/Game/Civilization/Widget/W_CountrySlot.W_CountrySlot_C"));
		if (!SlotClass && GetWorld())
		{
			SlotClass = LoadClass<UCountrySlotUI>(GetWorld(), TEXT("/Game/Civilization/Widget/W_CountrySlot.W_CountrySlot_C"));
		}
		if (SlotClass)
		{
			// 위젯 생성 (WorldContextObject를 GetWorld()로 하면 패키징에서 동작하는 경우 있음)
			UCountrySlotUI* CountrySlot = CreateWidget<UCountrySlotUI>(GetWorld(), SlotClass);
			if (!CountrySlot && this)
			{
				CountrySlot = CreateWidget<UCountrySlotUI>(this, SlotClass);
			}
			if (CountrySlot)
			{
				// 플레이어 정보 설정
				CountrySlot->SetupForPlayer(PlayerIndex, PlayerState);

			// 델리게이트 바인딩
			CountrySlot->OnCountrySlotClicked.AddDynamic(this, &UMainHUD::OnCountrySlotClicked);

			// HorizontalBox에 추가 (Spacer 다음에 추가되어 오른쪽 정렬)
			CountryHB->AddChild(CountrySlot);

			// 위젯 가시성 설정
			CountrySlot->SetVisibility(ESlateVisibility::Visible);
			}
		}
	}

	// 국가 슬롯이 하나도 없으면 HorizontalBox 숨김
	if (bHasAnyCountry)
	{
		CountryHB->SetVisibility(ESlateVisibility::Visible);
	}
	else
	{
		CountryHB->SetVisibility(ESlateVisibility::Hidden);
	}
}

void UMainHUD::ClearCountrySlots()
{
	if (CountryHB)
	{
		CountryHB->ClearChildren();
	}
}

void UMainHUD::OnCountrySlotClicked(int32 TargetPlayerIndex)
{
	// 외교 UI 열기
	OpenDiplomacyUI(TargetPlayerIndex);
}

void UMainHUD::OpenDiplomacyUI(int32 TargetPlayerIndex)
{
	if (!DiplomacyPanel || !GetWorld())
	{
		return;
	}

	// 델리게이트 바인딩 (아직 바인딩되지 않았을 경우를 대비)
	if (!DiplomacyPanel->OnDiplomacyUICloseButtonClicked.IsBound())
	{
		DiplomacyPanel->OnDiplomacyUICloseButtonClicked.AddDynamic(this, &UMainHUD::CloseDiplomacyUI);
	}

	// GameInstance에서 대상 PlayerState 가져오기
	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst)
	{
		return;
	}

	ASuperPlayerState* TargetPlayerState = SuperGameInst->GetPlayerState(TargetPlayerIndex);
	if (!TargetPlayerState)
	{
		return;
	}

	// 이미 열려있고 같은 플레이어면 아무것도 안함 (중복 방지)
	if (bIsDiplomacyUIOpen && CurrentDiplomacyTargetPlayer == TargetPlayerIndex)
	{
		return;
	}

	// 다른 플레이어이거나 새로 열어야 하는 경우: 기존 UI 닫고 새로 열기
	if (bIsDiplomacyUIOpen)
	{
		CloseDiplomacyUI();
	}

	// 외교 UI 설정 및 표시
	DiplomacyPanel->SetupForPlayer(TargetPlayerIndex, TargetPlayerState);
	DiplomacyPanel->SetVisibility(ESlateVisibility::Visible);
	CurrentDiplomacyTargetPlayer = TargetPlayerIndex;
	bIsDiplomacyUIOpen = true;
}

void UMainHUD::CloseDiplomacyUI()
{
	if (DiplomacyPanel)
	{
		DiplomacyPanel->SetVisibility(ESlateVisibility::Hidden);
	}
	CurrentDiplomacyTargetPlayer = -1;
	bIsDiplomacyUIOpen = false;
}

void UMainHUD::BindDiplomacyDelegates()
{
	if (!GetWorld()) return;
	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst) return;
	UDiplomacyManager* DiplomacyManager = SuperGameInst->GetDiplomacyManager();
	if (!DiplomacyManager) return;
	UnbindDiplomacyDelegates();
	DiplomacyManager->OnDiplomacyActionIssued.AddDynamic(this, &UMainHUD::OnDiplomacyActionIssuedHandler);
	DiplomacyManager->OnDiplomacyActionResolved.AddDynamic(this, &UMainHUD::OnDiplomacyActionResolvedHandler);
	DiplomacyManager->OnDiplomacyStatusChanged.AddDynamic(this, &UMainHUD::OnDiplomacyStatusChangedHandler);
}

void UMainHUD::UnbindDiplomacyDelegates()
{
	if (!GetWorld())
	{
		return;
	}

	USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance());
	if (!SuperGameInst)
	{
		return;
	}

	UDiplomacyManager* DiplomacyManager = SuperGameInst->GetDiplomacyManager();
	if (!DiplomacyManager)
	{
		return;
	}

	// 델리게이트 바인딩 해제
	DiplomacyManager->OnDiplomacyActionIssued.RemoveDynamic(this, &UMainHUD::OnDiplomacyActionIssuedHandler);
	DiplomacyManager->OnDiplomacyActionResolved.RemoveDynamic(this, &UMainHUD::OnDiplomacyActionResolvedHandler);
	DiplomacyManager->OnDiplomacyStatusChanged.RemoveDynamic(this, &UMainHUD::OnDiplomacyStatusChangedHandler);
}

void UMainHUD::OnDiplomacyActionIssuedHandler(const FDiplomacyAction& Action)
{
	// 즉시 실행 액션(선물/비난/전쟁 선포)은 Resolve를 호출하지 않으므로 여기서 로그 추가
	if (LogUIWidget)
	{
		if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance()))
		{
			ASuperPlayerState* FromState = SuperGameInst->GetPlayerState(Action.FromPlayerId);
			ASuperPlayerState* ToState = SuperGameInst->GetPlayerState(Action.ToPlayerId);
			if (FromState && ToState)
			{
				const FString FromName = FromState->CountryName;
				const FString ToName = ToState->CountryName;
				FString Message;
				switch (Action.Action)
				{
				case EDiplomacyActionType::SendGift:
					Message = FString::Printf(TEXT("%s가 %s와 우호 회담을 진행했습니다"), *FromName, *ToName);
					break;
				case EDiplomacyActionType::Denounce:
					Message = FString::Printf(TEXT("%s가 %s를 비난했습니다"), *FromName, *ToName);
					break;
				case EDiplomacyActionType::DeclareWar:
					Message = FString::Printf(TEXT("%s가 %s에게 전쟁을 선포했습니다"), *FromName, *ToName);
					break;
				default:
					break;
				}
				if (!Message.IsEmpty())
				{
					LogUIWidget->AppendLine(Message);
				}
			}
		}
	}

	// 나와 현재 외교 대상 사이의 액션이면 버튼 상태 업데이트
	if (bIsDiplomacyUIOpen && DiplomacyPanel)
	{
		int32 LocalPlayerIndex = 0;
		if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance()))
		{
			LocalPlayerIndex = SuperGameInst->GetLocalPlayerIndex();
		}
		if (Action.FromPlayerId == LocalPlayerIndex && Action.ToPlayerId == CurrentDiplomacyTargetPlayer)
		{
			DiplomacyPanel->UpdateButtonStates();
		}
		else if (Action.ToPlayerId == LocalPlayerIndex && Action.FromPlayerId == CurrentDiplomacyTargetPlayer)
		{
			DiplomacyPanel->UpdateButtonStates();
		}
	}
}

void UMainHUD::OnDiplomacyActionResolvedHandler(const FDiplomacyAction& Action, bool bAccepted)
{
	// LogTxt에 외교 액션 문장 추가
	if (LogUIWidget)
	{
		if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance()))
		{
			ASuperPlayerState* FromState = SuperGameInst->GetPlayerState(Action.FromPlayerId);
			ASuperPlayerState* ToState = SuperGameInst->GetPlayerState(Action.ToPlayerId);
			if (FromState && ToState)
			{
				const FString FromName = FromState->CountryName;
				const FString ToName = ToState->CountryName;
				FString Message;
				switch (Action.Action)
				{
				case EDiplomacyActionType::SendGift:
					Message = FString::Printf(TEXT("%s가 %s와 우호 회담을 진행했습니다"), *FromName, *ToName);
					break;
				case EDiplomacyActionType::Denounce:
					Message = FString::Printf(TEXT("%s가 %s를 비난했습니다"), *FromName, *ToName);
					break;
				case EDiplomacyActionType::DeclareWar:
					Message = FString::Printf(TEXT("%s가 %s에게 전쟁을 선포했습니다"), *FromName, *ToName);
					break;
				case EDiplomacyActionType::OfferPeace:
					if (bAccepted)
					{
						Message = FString::Printf(TEXT("%s와 %s가 평화 협정을 맺었습니다"), *FromName, *ToName);
					}
					break;
				case EDiplomacyActionType::OfferAlliance:
					if (bAccepted)
					{
						Message = FString::Printf(TEXT("%s와 %s가 동맹을 맺었습니다"), *FromName, *ToName);
					}
					break;
				default:
					break;
				}
				if (!Message.IsEmpty())
				{
					LogUIWidget->AppendLine(Message);
				}
			}
		}
	}

	// 나와 현재 외교 대상 사이의 액션이면 버튼 상태 업데이트
	if (bIsDiplomacyUIOpen && DiplomacyPanel)
	{
		int32 LocalPlayerIndex = 0;
		if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance()))
		{
			LocalPlayerIndex = SuperGameInst->GetLocalPlayerIndex();
		}
		if (Action.FromPlayerId == LocalPlayerIndex && Action.ToPlayerId == CurrentDiplomacyTargetPlayer)
		{
			DiplomacyPanel->UpdateButtonStates();
		}
		else if (Action.ToPlayerId == LocalPlayerIndex && Action.FromPlayerId == CurrentDiplomacyTargetPlayer)
		{
			DiplomacyPanel->UpdateButtonStates();
		}
	}
}

void UMainHUD::OnDiplomacyStatusChangedHandler(int32 PlayerA, int32 PlayerB, EDiplomacyStatusType NewStatus)
{
	// LogUI에 전쟁/평화/동맹 상태 변경 로그 추가
	if (LogUIWidget && GetWorld())
	{
		if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance()))
		{
			ASuperPlayerState* StateA = SuperGameInst->GetPlayerState(PlayerA);
			ASuperPlayerState* StateB = SuperGameInst->GetPlayerState(PlayerB);
			if (StateA && StateB)
			{
				FString Message;
				switch (NewStatus)
				{
				case EDiplomacyStatusType::War:
					Message = FString::Printf(TEXT("%s와 %s가 전쟁 상태가 되었습니다"), *StateA->CountryName, *StateB->CountryName);
					break;
				case EDiplomacyStatusType::Peace:
					Message = FString::Printf(TEXT("%s와 %s가 평화 협정을 맺었습니다"), *StateA->CountryName, *StateB->CountryName);
					break;
				case EDiplomacyStatusType::Alliance:
					Message = FString::Printf(TEXT("%s와 %s가 동맹을 맺었습니다"), *StateA->CountryName, *StateB->CountryName);
					break;
				default:
					break;
				}
				if (!Message.IsEmpty())
				{
					LogUIWidget->AppendLine(Message);
				}
			}
		}
	}

	// 전쟁/동맹 종료 즉시: 해당 두 플레이어가 서로 땅 위에 있는 유닛 쫓아내기
	if (NewStatus == EDiplomacyStatusType::Peace || NewStatus == EDiplomacyStatusType::None)
	{
		if (UWorld* World = GetWorld())
		{
			if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(World->GetGameInstance()))
			{
				if (UUnitManager* UnitManager = SuperGameInst->GetUnitManager())
				{
					UnitManager->EvictUnitsOnForeignTilesBetweenPlayers(PlayerA, PlayerB);
				}
			}
		}
	}

	// 나와 현재 외교 대상 사이의 상태 변경이면 버튼 상태 업데이트
	if (bIsDiplomacyUIOpen && DiplomacyPanel)
	{
		int32 LocalPlayerIndex = 0;
		if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance()))
		{
			LocalPlayerIndex = SuperGameInst->GetLocalPlayerIndex();
		}
		if ((PlayerA == LocalPlayerIndex && PlayerB == CurrentDiplomacyTargetPlayer) ||
			(PlayerB == LocalPlayerIndex && PlayerA == CurrentDiplomacyTargetPlayer))
		{
			// 버튼 상태 업데이트 (외교 상태 변경 반영)
			DiplomacyPanel->UpdateButtonStates();
		}
	}
}

void UMainHUD::OnPauseButtonClicked()
{
	// PauseMenuUI 위젯 표시
	if (PauseMenuPanel)
	{
		PauseMenuPanel->SetVisibility(ESlateVisibility::Visible);
	}
}

void UMainHUD::OnResearchButtonClicked()
{
	// W_MainHUD에 만든 "OpenResearchUI" 위젯 애니메이션 재생
	if (OpenResearchUI)
	{
		PlayAnimation(OpenResearchUI, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
	}
}

void UMainHUD::RefreshOpenResearchUI()
{
	// ResearchComponent 준비 후 OpenResearchUI 개발 중 기술(NoSelect 포함) 표시 갱신
	if (OpenResearchUIWidget)
	{
		OpenResearchUIWidget->UpdateResearchInfo();
	}
}

void UMainHUD::BindPauseMenuUIDelegate()
{
	if (PauseMenuPanel)
	{
		// 기존 바인딩 제거 후 새로 바인딩
		PauseMenuPanel->OnBackButtonClickedDelegate.RemoveDynamic(this, &UMainHUD::HidePauseMenu);
		PauseMenuPanel->OnBackButtonClickedDelegate.AddDynamic(this, &UMainHUD::HidePauseMenu);
	}
}

void UMainHUD::HidePauseMenu()
{
	// PauseMenuUI 위젯 숨기기
	if (PauseMenuPanel)
	{
		PauseMenuPanel->SetVisibility(ESlateVisibility::Hidden);
	}
}

void UMainHUD::BindAIPlayerLoseUIDelegate()
{
	if (AIPlayerLosePanel)
	{
		// 기존 바인딩 제거 후 새로 바인딩
		AIPlayerLosePanel->OnContinueButtonClickedDelegate.RemoveDynamic(this, &UMainHUD::HideAIPlayerLoseUI);
		AIPlayerLosePanel->OnContinueButtonClickedDelegate.AddDynamic(this, &UMainHUD::HideAIPlayerLoseUI);
	}
}

void UMainHUD::HideAIPlayerLoseUI()
{
	// AIPlayerLoseUI 위젯 숨기기 (게임으로 복귀)
	if (AIPlayerLosePanel)
	{
		AIPlayerLosePanel->SetVisibility(ESlateVisibility::Hidden);
	}
}

// ========== 승리/패배 위젯 표시 함수 ==========
void UMainHUD::ShowVictoryWidget()
{
	if (bLocalVictoryShown)
	{
		return;
	}
	bLocalVictoryShown = true;

	// 플레이어 승리 위젯 표시 + OpenPlayerWinUI 애니메이션 재생
	if (PlayerWinPanel)
	{
		PlayerWinPanel->SetVisibility(ESlateVisibility::Visible);
		if (OpenPlayerWinUI)
		{
			PlayAnimation(OpenPlayerWinUI, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
		}
	}
}

void UMainHUD::ShowDefeatWidget()
{
	// 플레이어 패배 위젯 표시 + OpenPlayerLoseUI 애니메이션 재생
	if (PlayerLosePanel)
	{
		PlayerLosePanel->SetVisibility(ESlateVisibility::Visible);
		if (OpenPlayerLoseUI)
		{
			PlayAnimation(OpenPlayerLoseUI, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
		}
	}
}

void UMainHUD::ShowAIDefeatWidget(int32 DefeatedPlayerIndex)
{
	// AI 플레이어 패배 위젯 표시 + OpenAIPlayerLoseUI 애니메이션 재생
	if (AIPlayerLosePanel)
	{
		AIPlayerLosePanel->SetupForDefeatedPlayer(DefeatedPlayerIndex);
		AIPlayerLosePanel->SetVisibility(ESlateVisibility::Visible);
		if (OpenAIPlayerLoseUI)
		{
			PlayAnimation(OpenAIPlayerLoseUI, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
		}
	}
}

// ========== 승리/패배 시스템 델리게이트 핸들러 ==========
void UMainHUD::OnPlayerVictory()
{
	ShowVictoryWidget();
}

void UMainHUD::OnPlayerDefeated()
{
	ShowDefeatWidget();
}

void UMainHUD::OnAIPlayerDefeated(int32 DefeatedPlayerIndex)
{
	// 로그에 "England가 패망했습니다" 형식으로 추가
	if (LogUIWidget)
	{
		if (USuperGameInstance* SuperGameInst = Cast<USuperGameInstance>(GetWorld()->GetGameInstance()))
		{
			if (ASuperPlayerState* DefeatedState = SuperGameInst->GetPlayerState(DefeatedPlayerIndex))
			{
				FString Message = DefeatedState->CountryName + TEXT("가 패배했습니다");
				LogUIWidget->AppendLine(Message);
			}
		}
	}
	ShowAIDefeatWidget(DefeatedPlayerIndex);
}
