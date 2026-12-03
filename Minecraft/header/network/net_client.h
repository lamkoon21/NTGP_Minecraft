#pragma once

#include <winsock2.h> // 윈속2 메인 헤더
#include <ws2tcpip.h> // 윈속2 확장 헤더
#include <cstdint>
#include <vector>
#include "../protocol/protocol.h"

class Character;
class World;

struct JoinResult
{
	bool success = false;
	uint8_t playerId = MAX_PLAYERS;
	int32_t seed = 0;
	uint8_t tickRate = 0;
	uint32_t initialPacketCount = 0;
	bool hasSavedPos = false;
	float savedX = 0.0f;
	float savedY = 0.0f;
	float savedZ = 0.0f;
	uint8_t rejectReason = 0;
	const char* errorMessage = "";
};

// 원격 플레이어 목록 반환
const std::vector<Character*>& Remotes();

// 내 플레이어의 위치, 시선, 든 블록 정보를 서버로 전송
void SendMove(const Character* player);

// 추가
// 내 위치, 시선, 슬롯, 이동 모드가 바뀌었으면 이동 패킷을 송신 버퍼에 등록한다.
void QueueMove(const Character* player);

// 한 칸의 블록 변경 요청을 송신 버퍼에 등록하고 멀티플레이 처리 여부 반환
// x, y, z는 월드 좌표이고, blockType은 변경 후의 실제 블록 종류다.
bool QueueBlockChange(int x, int y, int z, uint8_t blockType);

// 메인 스레드에서 접속 작업을 시작하고, 시작 성공 여부를 반환
bool BeginConnect(const char* ipv4);

// 완료된 접속 결과를 한 번만 전달하고 전달 여부를 반환
bool TakeJoinResult(JoinResult& outResult);

// 수신 패킷을 게임 상태에 반영. 끊김 또는 패킷 오류 시 false 반환
bool ProcessPackets(World* world);

// 로딩 완료 판단에 사용할 초기 패킷 적용 수 반환
uint32_t InitialPacketsApplied();

// 네트워크 스레드에 연결 종료 요청
void RequestDisconnect();

// 네트워크 스레드 종료 확인 후 연결 자원 정리 및 완료 여부 반환
bool FinishDisconnect();

DWORD WINAPI ConnectThread(LPVOID arg);
DWORD WINAPI RecvThread(LPVOID arg);
DWORD WINAPI SendThread(LPVOID arg);
bool ConnectServer(const char* ipv4, uint8_t& outPlayerId, int& outSeed, HANDLE cancelEvent = NULL);
bool FinishServerJoin(bool acceptJoin);

// 메인 스레드의 고정 갱신에서 원격 캐릭터 상태를 적용한다.
void UpdateRemotes();