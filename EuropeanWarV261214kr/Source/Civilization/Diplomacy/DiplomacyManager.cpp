// Fill out your copyright notice in the Description page of Project Settings.

#include "DiplomacyManager.h"
#include "../SuperGameInstance.h"
#include "../SuperPlayerState.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

UDiplomacyManager::UDiplomacyManager()
{
}

bool UDiplomacyManager::IsLocalPlayerInvolved(int32 FromPlayerId, int32 ToPlayerId) const
{
	int32 LocalPlayerIndex = 0;
	if (UWorld* World = GetWorld())
	{
		if (USuperGameInstance* GameInstance = Cast<USuperGameInstance>(World->GetGameInstance()))
		{
			LocalPlayerIndex = GameInstance->GetLocalPlayerIndex();
		}
	}
	return FromPlayerId == LocalPlayerIndex || ToPlayerId == LocalPlayerIndex;
}

bool UDiplomacyManager::IsMultiplayerWarLocked() const
{
	if (UWorld* World = GetWorld())
	{
		if (USuperGameInstance* GameInstance = Cast<USuperGameInstance>(World->GetGameInstance()))
		{
			return GameInstance->IsInMultiplayerSession();
		}
	}
	return false;
}

void UDiplomacyManager::Initialize(int32 NumPlayers)
{
	PlayerCount = NumPlayers;

	// 기존 데이터 초기화
	PairStates.Empty();
	Attitudes.Empty();

	// 플레이어 쌍(A <-> B)의 기본 외교 상태 설정
	for (int32 PlayerA = 0; PlayerA < NumPlayers; ++PlayerA)
	{
		for (int32 PlayerB = PlayerA + 1; PlayerB < NumPlayers; ++PlayerB)
		{
			FDiplomacyPairKey PairKey(PlayerA, PlayerB);
			FDiplomacyPairState PairState;

			PairState.Status = EDiplomacyStatusType::Peace;
			PairState.LastWarRound = 0;
			PairState.LastPeaceRound = 0;
			PairState.LastAllianceRound = 0;
			PairState.LastDenounceRound = 0;
			PairState.LastGiftRound = 0;
			PairState.LastOfferPeaceRound = 0;
			PairState.LastOfferAllianceRound = 0;

			PairStates.Add(PairKey, PairState);
		}
	}

	// 1대1은 슬롯 0과 1을 전쟁으로 고정합니다. 이후 평화·동맹으로 바꾸지 않습니다.
	if (IsMultiplayerWarLocked())
	{
		FDiplomacyPairKey HumanPairKey(0, 1);
		if (FDiplomacyPairState* HumanPairState = PairStates.Find(HumanPairKey))
		{
			HumanPairState->Status = EDiplomacyStatusType::War;
			HumanPairState->LastWarRound = 1;
		}
	}

	// 방향성 호감도 초기화 (자기 자신은 제외, 기본 0)
	for (int32 FromPlayer = 0; FromPlayer < NumPlayers; ++FromPlayer)
	{
		TMap<int32, int32>& ToMap = Attitudes.FindOrAdd(FromPlayer);

		for (int32 ToPlayer = 0; ToPlayer < NumPlayers; ++ToPlayer)
		{
			if (FromPlayer == ToPlayer)
			{
				continue;
			}

			ToMap.Add(ToPlayer, 0);
		}
	}

	// 1대1 호감도는 양쪽 모두 -100으로 고정합니다.
	if (IsMultiplayerWarLocked())
	{
		Attitudes.FindOrAdd(0).Add(1, -100);
		Attitudes.FindOrAdd(1).Add(0, -100);
	}
}

EDiplomacyStatusType UDiplomacyManager::GetStatus(int32 PlayerA, int32 PlayerB) const
{
	// 유효하지 않은 플레이어 인덱스면 기본값(None) 반환
	if (PlayerA == PlayerB || PlayerA < 0 || PlayerB < 0 || PlayerA >= PlayerCount || PlayerB >= PlayerCount)
	{
		return EDiplomacyStatusType::None;
	}

	FDiplomacyPairKey PairKey(PlayerA, PlayerB);

	if (const FDiplomacyPairState* FoundState = PairStates.Find(PairKey))
	{
		return FoundState->Status;
	}

	// 맵에 없으면 기본적으로 None 상태로 간주
	return EDiplomacyStatusType::None;
}

bool UDiplomacyManager::IsAtWar(int32 PlayerA, int32 PlayerB) const
{
	return GetStatus(PlayerA, PlayerB) == EDiplomacyStatusType::War;
}

bool UDiplomacyManager::DeclareWar(int32 PlayerA, int32 PlayerB, int32 CurrentRound)
{
	// 자기 자신에게 전쟁 선포 불가 및 인덱스 검증
	if (PlayerA == PlayerB || PlayerA < 0 || PlayerB < 0 || PlayerA >= PlayerCount || PlayerB >= PlayerCount)
	{
		return false;
	}

	FDiplomacyPairKey PairKey(PlayerA, PlayerB);
	FDiplomacyPairState* State = PairStates.Find(PairKey);

	if (!State)
	{
		// 존재하지 않으면 기본 값으로 생성
		FDiplomacyPairState NewState;
		NewState.Status = EDiplomacyStatusType::None;
		NewState.LastWarRound = 0;
		NewState.LastPeaceRound = 0;
		NewState.LastAllianceRound = 0;
		NewState.LastDenounceRound = 0;
		NewState.LastGiftRound = 0;
		NewState.LastOfferPeaceRound = 0;
		NewState.LastOfferAllianceRound = 0;

		State = &PairStates.Add(PairKey, NewState);
	}

	// 동맹 상태면 전쟁 선포 불가
	if (State->Status == EDiplomacyStatusType::Alliance)
	{
		return false;
	}

	// 이미 전쟁 상태면 변경 없음
	if (State->Status == EDiplomacyStatusType::War)
	{
		return false;
	}

	State->Status = EDiplomacyStatusType::War;
	State->LastWarRound = CurrentRound;

	// 전쟁 상태 변경 델리게이트 브로드캐스트
	OnDiplomacyStatusChanged.Broadcast(PlayerA, PlayerB, EDiplomacyStatusType::War);

	return true;
}

bool UDiplomacyManager::MakePeace(int32 PlayerA, int32 PlayerB, int32 CurrentRound)
{
	// 1대1은 전쟁을 유지합니다.
	if (IsMultiplayerWarLocked())
	{
		return false;
	}

	// 자기 자신과의 평화 체결은 의미 없으므로 무시
	if (PlayerA == PlayerB || PlayerA < 0 || PlayerB < 0 || PlayerA >= PlayerCount || PlayerB >= PlayerCount)
	{
		return false;
	}

	FDiplomacyPairKey PairKey(PlayerA, PlayerB);
	FDiplomacyPairState* State = PairStates.Find(PairKey);

	if (!State)
	{
		// 존재하지 않으면 기본 값으로 생성
		FDiplomacyPairState NewState;
		NewState.Status = EDiplomacyStatusType::None;
		NewState.LastWarRound = 0;
		NewState.LastPeaceRound = 0;
		NewState.LastAllianceRound = 0;
		NewState.LastDenounceRound = 0;
		NewState.LastGiftRound = 0;
		NewState.LastOfferPeaceRound = 0;
		NewState.LastOfferAllianceRound = 0;

		State = &PairStates.Add(PairKey, NewState);
	}

	// 이미 평화 상태면 변경 없음
	if (State->Status == EDiplomacyStatusType::Peace)
	{
		return false;
	}

	State->Status = EDiplomacyStatusType::Peace;
	State->LastPeaceRound = CurrentRound;

	// 평화 상태 변경 델리게이트 브로드캐스트
	OnDiplomacyStatusChanged.Broadcast(PlayerA, PlayerB, EDiplomacyStatusType::Peace);

	return true;
}

bool UDiplomacyManager::MakeAlliance(int32 PlayerA, int32 PlayerB, int32 CurrentRound)
{
	// 1대1은 전쟁을 유지합니다.
	if (IsMultiplayerWarLocked())
	{
		return false;
	}

	// 자기 자신과의 동맹은 의미 없으므로 무시
	if (PlayerA == PlayerB || PlayerA < 0 || PlayerB < 0 || PlayerA >= PlayerCount || PlayerB >= PlayerCount)
	{
		return false;
	}

	FDiplomacyPairKey PairKey(PlayerA, PlayerB);
	FDiplomacyPairState* State = PairStates.Find(PairKey);

	if (!State)
	{
		// 존재하지 않으면 기본 값으로 생성
		FDiplomacyPairState NewState;
		NewState.Status = EDiplomacyStatusType::None;
		NewState.LastWarRound = 0;
		NewState.LastPeaceRound = 0;
		NewState.LastAllianceRound = 0;
		NewState.LastDenounceRound = 0;
		NewState.LastGiftRound = 0;
		NewState.LastOfferPeaceRound = 0;
		NewState.LastOfferAllianceRound = 0;

		State = &PairStates.Add(PairKey, NewState);
	}

	// 이미 동맹 상태면 변경 없음
	if (State->Status == EDiplomacyStatusType::Alliance)
	{
		return false;
	}

	State->Status = EDiplomacyStatusType::Alliance;
	State->LastAllianceRound = CurrentRound;

	// 동맹 상태 변경 델리게이트 브로드캐스트
	OnDiplomacyStatusChanged.Broadcast(PlayerA, PlayerB, EDiplomacyStatusType::Alliance);

	return true;
}

void UDiplomacyManager::OnRoundStarted(int32 CurrentRound)
{
	// 이미 처리한 라운드면 중복 처리 방지
	if (CurrentRound <= LastProcessedRound)
	{
		return;
	}
	LastProcessedRound = CurrentRound;
	CachedCurrentRound = CurrentRound;

	// 1대1은 전쟁으로 고정되어 동맹 만료로 평화가 되지 않습니다.
	if (IsMultiplayerWarLocked())
	{
		return;
	}

	// 동맹 만료 정리 (10라운드 지난 동맹은 자동으로 만료)
	for (TPair<FDiplomacyPairKey, FDiplomacyPairState>& Pair : PairStates)
	{
		FDiplomacyPairState& State = Pair.Value;
		const FDiplomacyPairKey& Key = Pair.Key;

		// 동맹 상태이고 10라운드가 지났으면 만료
		if (State.Status == EDiplomacyStatusType::Alliance && State.LastAllianceRound > 0)
		{
			const int32 AllianceDuration = CurrentRound - State.LastAllianceRound;
			if (AllianceDuration >= 10)
			{
				// 동맹 만료: 평화 상태로 변경
				State.Status = EDiplomacyStatusType::Peace;
				State.LastPeaceRound = CurrentRound;
				OnDiplomacyStatusChanged.Broadcast(Key.PlayerA, Key.PlayerB, EDiplomacyStatusType::Peace);
			}
		}
	}
}

int32 UDiplomacyManager::GetAttitude(int32 FromPlayerId, int32 ToPlayerId) const
{
	// 자기 자신에 대한 호감도는 0으로 고정
	if (FromPlayerId == ToPlayerId)
	{
		return 0;
	}

	// 인덱스 범위 검증
	if (FromPlayerId < 0 || ToPlayerId < 0 || FromPlayerId >= PlayerCount || ToPlayerId >= PlayerCount)
	{
		return 0;
	}

	// 1대1 호감도는 -100으로 고정합니다.
	if (IsMultiplayerWarLocked())
	{
		return -100;
	}

	const TMap<int32, int32>* ToMapPtr = Attitudes.Find(FromPlayerId);
	if (!ToMapPtr)
	{
		return 0;
	}

	const int32* ScorePtr = ToMapPtr->Find(ToPlayerId);
	if (!ScorePtr)
	{
		return 0;
	}

	// 안전하게 -100 ~ +100 범위로 클램프
	return FMath::Clamp(*ScorePtr, -100, 100);
}

void UDiplomacyManager::SetAttitude(int32 FromPlayerId, int32 ToPlayerId, int32 NewScore)
{
	// 자기 자신에 대한 호감도는 변경하지 않음
	if (FromPlayerId == ToPlayerId)
	{
		return;
	}

	// 인덱스 범위 검증
	if (FromPlayerId < 0 || ToPlayerId < 0 || FromPlayerId >= PlayerCount || ToPlayerId >= PlayerCount)
	{
		return;
	}

	// 1대1 호감도는 -100으로 고정합니다.
	if (IsMultiplayerWarLocked())
	{
		return;
	}

	// -100 ~ +100 범위로 클램프
	const int32 ClampedScore = FMath::Clamp(NewScore, -100, 100);

	// Attitudes[FromPlayerId][ToPlayerId]에 직접 설정
	TMap<int32, int32>& ToMap = Attitudes.FindOrAdd(FromPlayerId);
	int32& ScoreRef = ToMap.FindOrAdd(ToPlayerId);
	ScoreRef = ClampedScore;
}

void UDiplomacyManager::AddAttitude(int32 FromPlayerId, int32 ToPlayerId, int32 Delta)
{
	// 자기 자신에 대한 호감도는 변경하지 않음
	if (FromPlayerId == ToPlayerId)
	{
		return;
	}

	// 인덱스 범위 검증
	if (FromPlayerId < 0 || ToPlayerId < 0 || FromPlayerId >= PlayerCount || ToPlayerId >= PlayerCount)
	{
		return;
	}

	// 1대1 호감도는 -100으로 고정합니다.
	if (IsMultiplayerWarLocked())
	{
		return;
	}

	// Attitudes[FromPlayerId][ToPlayerId]에 직접 접근
	TMap<int32, int32>& ToMap = Attitudes.FindOrAdd(FromPlayerId);
	int32& ScoreRef = ToMap.FindOrAdd(ToPlayerId);
	ScoreRef = FMath::Clamp(ScoreRef + Delta, -100, 100);
}

int32 UDiplomacyManager::IssueAction(const FDiplomacyAction& Action)
{
	// 플레이어 인덱스 유효성 검사
	if (Action.FromPlayerId < 0 || Action.ToPlayerId < 0 ||
		Action.FromPlayerId >= PlayerCount || Action.ToPlayerId >= PlayerCount)
	{
		return -1;
	}

	// 자기 자신에게 보내는 액션은 허용하지 않음 (필요 시 변경 가능)
	if (Action.FromPlayerId == Action.ToPlayerId)
	{
		return -1;
	}

	// 1대1에서는 외교 상태를 바꾸는 행동과 선물·비난을 받지 않습니다.
	if (IsMultiplayerWarLocked())
	{
		if (Action.Action == EDiplomacyActionType::DeclareWar
			|| Action.Action == EDiplomacyActionType::OfferPeace
			|| Action.Action == EDiplomacyActionType::OfferAlliance
			|| Action.Action == EDiplomacyActionType::Denounce
			|| Action.Action == EDiplomacyActionType::SendGift)
		{
			return -1;
		}
	}

	// ========== 생존 확인 (패배한 플레이어와는 외교 불가) ==========
	if (UWorld* World = GetWorld())
	{
		if (USuperGameInstance* GameInstance = Cast<USuperGameInstance>(World->GetGameInstance()))
		{
			ASuperPlayerState* FromState = GameInstance->GetPlayerState(Action.FromPlayerId);
			ASuperPlayerState* ToState = GameInstance->GetPlayerState(Action.ToPlayerId);
			
			if (!FromState || !FromState->IsAlive() || !ToState || !ToState->IsAlive())
			{
				return -1; // 패배한 플레이어와는 외교 불가
			}
		}
	}

	FDiplomacyPairKey PairKey(Action.FromPlayerId, Action.ToPlayerId);
	FDiplomacyPairState* State = PairStates.Find(PairKey);

	// 쿨다운 체크
	switch (Action.Action)
	{
	case EDiplomacyActionType::DeclareWar:
	{
		// 동맹 상태면 전쟁 선포 불가
		if (State && State->Status == EDiplomacyStatusType::Alliance)
		{
			return -1;
		}
		// 마지막 전쟁/평화 상태 변경 후 10라운드가 지나지 않았으면 불가
		if (State)
		{
			const int32 LastStatusRound = FMath::Max(State->LastWarRound, State->LastPeaceRound);
			if (LastStatusRound > 0 && (CachedCurrentRound - LastStatusRound) < 10)
			{
				return -1;
			}
		}
		// 즉시 실행
		DeclareWar(Action.FromPlayerId, Action.ToPlayerId, CachedCurrentRound);
		AddAttitude(Action.ToPlayerId, Action.FromPlayerId, -30);
		AddAttitude(Action.FromPlayerId, Action.ToPlayerId, -30);
		break;
	}

	case EDiplomacyActionType::OfferPeace:
	{
		// 전쟁 중이 아니면 평화 제안 불가
		if (!State || State->Status != EDiplomacyStatusType::War)
		{
			return -1;
		}
		// 마지막 전쟁/평화 상태 변경 후 10라운드가 지나지 않았으면 불가
		const int32 LastStatusRound = FMath::Max(State->LastWarRound, State->LastPeaceRound);
		if (LastStatusRound > 0 && (CachedCurrentRound - LastStatusRound) < 10)
		{
			return -1;
		}
		// 마지막 평화 제안 후 5라운드가 지나지 않았으면 불가
		if (State->LastOfferPeaceRound > 0 && (CachedCurrentRound - State->LastOfferPeaceRound) < 5)
		{
			return -1;
		}
		// 평화 제안 라운드 기록
		if (State)
		{
			State->LastOfferPeaceRound = CachedCurrentRound;
		}
		// 큐에 추가 (허락 필요)
		break;
	}

	case EDiplomacyActionType::Denounce:
	{
		// 마지막 비난 후 3라운드가 지나지 않았으면 불가
		if (State && State->LastDenounceRound > 0 && (CachedCurrentRound - State->LastDenounceRound) < 3)
		{
			return -1;
		}
		// 즉시 실행
		if (State)
		{
			State->LastDenounceRound = CachedCurrentRound;
		}
		AddAttitude(Action.ToPlayerId, Action.FromPlayerId, -20);
		AddAttitude(Action.FromPlayerId, Action.ToPlayerId, -20);
		break;
	}

	case EDiplomacyActionType::SendGift:
	{
		// 마지막 선물 후 3라운드가 지나지 않았으면 불가
		if (State && State->LastGiftRound > 0 && (CachedCurrentRound - State->LastGiftRound) < 3)
		{
			return -1;
		}
		// 즉시 실행
		if (State)
		{
			State->LastGiftRound = CachedCurrentRound;
		}
		AddAttitude(Action.ToPlayerId, Action.FromPlayerId, +10);
		AddAttitude(Action.FromPlayerId, Action.ToPlayerId, +10);
		break;
	}

	case EDiplomacyActionType::OfferAlliance:
	{
		// 동맹이 아니면서 전쟁 중이 아니어야 동맹 제안 가능
		if (State && State->Status == EDiplomacyStatusType::Alliance)
		{
			return -1;
		}
		if (State && State->Status == EDiplomacyStatusType::War)
		{
			return -1;
		}
		// 마지막 동맹 제안 후 5라운드가 지나지 않았으면 불가
		if (State && State->LastOfferAllianceRound > 0 && (CachedCurrentRound - State->LastOfferAllianceRound) < 5)
		{
			return -1;
		}
		// 동맹 제안 라운드 기록
		if (State)
		{
			State->LastOfferAllianceRound = CachedCurrentRound;
		}
		// 큐에 추가 (허락 필요)
		break;
	}

	default:
		return -1;
	}

	// 로컬 복사본 생성
	FDiplomacyAction NewAction = Action;

	// 액션 ID 부여 (아직 설정되지 않은 경우에만)
	if (NewAction.ActionId <= 0)
	{
		NewAction.ActionId = NextActionId++;
	}

	// 항상 현재 라운드를 기록
	NewAction.IssuedRound = CachedCurrentRound;

	// 즉시 실행 액션은 큐에 추가하지 않음
	if (Action.Action == EDiplomacyActionType::DeclareWar || 
		Action.Action == EDiplomacyActionType::Denounce || 
		Action.Action == EDiplomacyActionType::SendGift)
	{
		if (IsLocalPlayerInvolved(NewAction.FromPlayerId, NewAction.ToPlayerId))
		{
			if (NewAction.Action == EDiplomacyActionType::DeclareWar)
			{
				if (USoundBase* WarSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Civilization/Sound/War.War")))
				{
					UGameplayStatics::PlaySound2D(this, WarSound);
				}
			}
			else if (NewAction.Action == EDiplomacyActionType::Denounce || NewAction.Action == EDiplomacyActionType::SendGift)
			{
				if (USoundBase* LightDiplocySound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Civilization/Sound/LightDiplocy.LightDiplocy")))
				{
					UGameplayStatics::PlaySound2D(this, LightDiplocySound);
				}
			}
		}
		OnDiplomacyActionIssued.Broadcast(NewAction);
		return NewAction.ActionId;
	}

	// 큐에 추가 (OfferPeace, OfferAlliance)
	PendingActions.Add(NewAction);

	// 델리게이트 브로드캐스트
	OnDiplomacyActionIssued.Broadcast(NewAction);

	return NewAction.ActionId;
}

void UDiplomacyManager::ResolveAction(int32 ActionId, bool bAccepted)
{
	// 해당 ActionId를 가진 액션 찾기
	int32 FoundIndex = INDEX_NONE;
	for (int32 i = 0; i < PendingActions.Num(); ++i)
	{
		if (PendingActions[i].ActionId == ActionId)
		{
			FoundIndex = i;
			break;
		}
	}

	if (FoundIndex == INDEX_NONE)
	{
		// 이미 처리되었거나 존재하지 않는 액션
		return;
	}

	const FDiplomacyAction Action = PendingActions[FoundIndex];

	// ========== 생존 확인 (패배한 플레이어 관련 액션은 자동 취소) ==========
	if (UWorld* World = GetWorld())
	{
		if (USuperGameInstance* GameInstance = Cast<USuperGameInstance>(World->GetGameInstance()))
		{
			ASuperPlayerState* FromState = GameInstance->GetPlayerState(Action.FromPlayerId);
			ASuperPlayerState* ToState = GameInstance->GetPlayerState(Action.ToPlayerId);
			
			if (!FromState || !FromState->IsAlive() || !ToState || !ToState->IsAlive())
			{
				// 패배한 플레이어 관련 액션은 자동 취소 처리
				PendingActions.RemoveAtSwap(FoundIndex);
				return;
			}
		}
	}

	FDiplomacyPairKey PairKey(Action.FromPlayerId, Action.ToPlayerId);
	FDiplomacyPairState* State = PairStates.Find(PairKey);

	// 액션 타입에 따른 처리
	switch (Action.Action)
	{
	case EDiplomacyActionType::OfferPeace:
	{
		if (!State || State->Status != EDiplomacyStatusType::War)
		{
			// 이미 전쟁 상태가 아니면 무시
			break;
		}
		if (bAccepted)
		{
			MakePeace(Action.FromPlayerId, Action.ToPlayerId, CachedCurrentRound);
			AddAttitude(Action.ToPlayerId, Action.FromPlayerId, +10);
			AddAttitude(Action.FromPlayerId, Action.ToPlayerId, +10);
			if (IsLocalPlayerInvolved(Action.FromPlayerId, Action.ToPlayerId))
			{
				if (USoundBase* HeavyDiplocySound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Civilization/Sound/HeavyDiplocy.HeavyDiplocy")))
				{
					UGameplayStatics::PlaySound2D(this, HeavyDiplocySound);
				}
			}
		}
		break;
	}

	case EDiplomacyActionType::OfferAlliance:
	{
		if (State && State->Status == EDiplomacyStatusType::Alliance)
		{
			// 이미 동맹 상태면 무시
			break;
		}
		if (bAccepted)
		{
			MakeAlliance(Action.FromPlayerId, Action.ToPlayerId, CachedCurrentRound);
			AddAttitude(Action.ToPlayerId, Action.FromPlayerId, +10);
			AddAttitude(Action.FromPlayerId, Action.ToPlayerId, +10);
			if (IsLocalPlayerInvolved(Action.FromPlayerId, Action.ToPlayerId))
			{
				if (USoundBase* HeavyDiplocySound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Civilization/Sound/HeavyDiplocy.HeavyDiplocy")))
				{
					UGameplayStatics::PlaySound2D(this, HeavyDiplocySound);
				}
			}
		}
		break;
	}

	default:
		break;
	}

	// 결과 델리게이트 브로드캐스트
	OnDiplomacyActionResolved.Broadcast(Action, bAccepted);

	// 큐에서 제거
	PendingActions.RemoveAtSwap(FoundIndex);
}

TArray<FDiplomacyAction> UDiplomacyManager::GetPendingActionsForPlayer(int32 ToPlayerId) const
{
	TArray<FDiplomacyAction> Result;

	// 인덱스 범위 검증
	if (ToPlayerId < 0 || ToPlayerId >= PlayerCount)
	{
		return Result;
	}

	for (const FDiplomacyAction& Action : PendingActions)
	{
		if (Action.ToPlayerId == ToPlayerId)
		{
			Result.Add(Action);
		}
	}

	return Result;
}

void UDiplomacyManager::CleanupPlayerDiplomacy(int32 DefeatedPlayerId)
{
	// 인덱스 범위 검증
	if (DefeatedPlayerId < 0 || DefeatedPlayerId >= PlayerCount)
	{
		return;
	}

	// 1. 모든 외교 관계 종료 (PairStates에서 패배한 플레이어가 포함된 관계를 None으로 변경)
	for (TPair<FDiplomacyPairKey, FDiplomacyPairState>& Pair : PairStates)
	{
		const FDiplomacyPairKey& Key = Pair.Key;
		FDiplomacyPairState& State = Pair.Value;

		if (Key.PlayerA == DefeatedPlayerId || Key.PlayerB == DefeatedPlayerId)
		{
			// 기존 상태가 None이 아니면 델리게이트 브로드캐스트 (UI 업데이트용)
			if (State.Status != EDiplomacyStatusType::None)
			{
				State.Status = EDiplomacyStatusType::None;
				// 패배로 인한 외교 관계 종료는 조용히 처리 (델리게이트 브로드캐스트 안 함)
				// OnDiplomacyStatusChanged.Broadcast(Key.PlayerA, Key.PlayerB, EDiplomacyStatusType::None);
			}
		}
	}

	// 2. 대기 중인 외교 액션 모두 제거 (FromPlayerId 또는 ToPlayerId가 패배한 플레이어인 액션)
	PendingActions.RemoveAll([DefeatedPlayerId](const FDiplomacyAction& Action)
	{
		return Action.FromPlayerId == DefeatedPlayerId || Action.ToPlayerId == DefeatedPlayerId;
	});

	// 3. 호감도 초기화 (패배한 플레이어 관련 호감도 제거)
	// From 제거 (패배한 플레이어가 다른 플레이어에게 가진 호감도)
	Attitudes.Remove(DefeatedPlayerId);

	// To 제거 (다른 플레이어가 패배한 플레이어에게 가진 호감도)
	for (TPair<int32, TMap<int32, int32>>& FromPair : Attitudes)
	{
		FromPair.Value.Remove(DefeatedPlayerId);
	}
}