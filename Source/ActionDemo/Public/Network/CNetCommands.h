// make by linshao

#pragma once

#include "CoreMinimal.h"

/** 局域网联机默认端口（多个 cpp 共用，inline 定义在头文件，避免 Unity Build 下匿名命名空间重定义） */
inline constexpr int32 CDefaultNetPort = 7777;

class UWorld;

/**
 * 局域网联机控制台命令（Listen Server + 直接 IP 连接，无需任何在线插件）
 *
 * 按 ` 打开控制台输入：
 *   ActionDemo.HostCoop <地图路径> [端口] —— 以监听服务器开局「协作讨伐 Boss」模式（最多 4 人，自己即房主；缺省端口 7777）
 *   ActionDemo.HostPvP <地图路径> [端口]  —— 以监听服务器开局「PvP 1v1」模式（满 2 人自动进入倒计时；缺省端口 7777）
 *   ActionDemo.Join <IP>[:端口]           —— 客户端加入局域网房主（支持 "ip:port" 一体或 "ip port" 两参数，缺省端口 7777）
 *   ActionDemo.BeginMatch                  —— 房主手动开局（等待中 → 倒计时 → 生成 Boss；协作模式在队友到齐后执行）
 *   ActionDemo.RestartMatch                —— 房主以原模式与当前地图重开本局（所有客户端跟随旅行）
 *   ActionDemo.StopHost                    —— 房主结束联机回单机当前地图（客户端被断开）
 *
 * 地图路径不在 C++ 中硬编码：Host 命令必填地图参数（缺省回落当前地图并打警告）；RestartMatch / StopHost 始终用当前地图。
 */
class ACTIONDEMO_API FCNetCommands
{
public:
	/**
	 * 覆写进程默认监听端口
	 *
	 * UE 不消费 URL 的 ?port= 选项（FURL 只从 ini [URL] Port / 命令行 -port= 取默认端口），
	 * 监听端口在 IpNetDriver 绑定 socket 时直接取 FURL::UrlConfig.DefaultPort，
	 * 因此开局（?listen）前必须先调用本接口，自定义端口才会真正生效。
	 * Port <= 0 时回落默认端口 7777。
	 */
	static void ApplyListenPort(int32 Port);
	// UE5.8 命令委托签名：void(const TArray<FString>& Args, UWorld* World)
	static void HostCoop(const TArray<FString>& Args, UWorld* World);
	static void HostPvP(const TArray<FString>& Args, UWorld* World);
	static void JoinHost(const TArray<FString>& Args, UWorld* World);
	static void BeginMatch(const TArray<FString>& Args, UWorld* World);
	static void RestartMatch(const TArray<FString>& Args, UWorld* World);
	static void StopHost(const TArray<FString>& Args, UWorld* World);

private:
	/** 以监听服务器重开指定地图并指定对局 GameMode（?listen?game=...）；MapPath 为空时回落当前地图 */
	static void HostAsGameMode(const UClass* GameModeClass, const FString& MapPath, UWorld* World);
};
