// make by linshao

#pragma once

#include "CoreMinimal.h"
#include "Games/CGameMode.h"
#include "CMatchGameMode.generated.h"

class ACPlayerState;

/**
 * 联机对局基类：在 Single/Region 基类之上补人数、队伍、重连、重开与蓝图配置。
 * 区域作战流程已在 ACGameMode；Coop 只补策略，PvP 关闭区域流程。
 */
UCLASS(Abstract)
class ACTIONDEMO_API ACMatchGameMode : public ACGameMode
{
	GENERATED_BODY()

public:
	ACMatchGameMode();

	virtual void InitGameState() override;
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual AActor* FindPlayerStart_Implementation(AController* Player, const FString& IncomingName) override;

	/** 房主重新挑战：以当前模式 ServerTravel 重开本局 */
	UFUNCTION(BlueprintCallable, Category = "Match")
	void RestartMatch();

	/** 联机对局无本地自复活；Coop 区域重置/PvP 判负由对局流程接管 */
	virtual float GetRespawnCountdown(const APlayerController* ForPC) const override;
	virtual bool RequestPlayerRespawn(APlayerController* ForPC) override;

protected:
	virtual EMatchMode GetMatchMode() const override { return EMatchMode::Single; }
	virtual int32 GetMatchMaxPlayers() const { return 4; }
	virtual FName GetSpawnPointTagForTeam(int32 TeamId) const { return NAME_None; }

	/** GameState 全员确认重开的服务器落点 */
	UFUNCTION()
	void HandleAllRematchConfirmed();

	/** 对局玩家 Pawn 类：由蓝图子类配置 */
	UPROPERTY(EditDefaultsOnly, Category = "Match|Classes")
	TSubclassOf<APawn> MatchPawnClass;

	/** 对局 PlayerController 类：由蓝图子类配置 */
	UPROPERTY(EditDefaultsOnly, Category = "Match|Classes")
	TSubclassOf<APlayerController> MatchPlayerControllerClass;

	/** 重新挑战后等待全员重连的兜底超时（秒） */
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	float AutoBeginWaitTimeout = 10.0f;

	/** 满员后自动开局（PvP 满 2 人即开） */
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	bool bAutoBeginWhenFull = false;

private:
	void AssignTeamId(APlayerController* PC);
	void ApplyConfiguredClasses();

	int32 NextJoinNumber = 1;
	int32 ExpectedAutoBeginPlayers = 0;
	FTimerHandle AutoBeginTimeoutTimerHandle;
};
