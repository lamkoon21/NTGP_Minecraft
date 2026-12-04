#include "net_client.h"
#include "../protocol/protocol.h"
#include <atomic>
#include <deque>
#include <map>
#include <queue>
#include <tuple>
#include <cmath>
#include "../character/character.h"
#include "../chunk/chunk.h"
#include "../world/world.h"
#include "../block/voxel_data.h"
#include "remote_player.h"

static constexpr int SELECT_TIMEOUT_MS = 200;
static constexpr DWORD PING_INTERVAL_MS = 1000;
static constexpr DWORD CONNECT_TIMEOUT_MS = 5000;
static constexpr DWORD JOIN_TIMEOUT_MS = 10000;
static constexpr DWORD SEND_TIMEOUT_MS = 5 * 60 * 1000;

// 수신 큐에 복사해서 보관할 패킷 데이터
typedef struct ReceivedPacket
{
	char data[MAX_PACKET_SIZE];
} ReceivedPacket;

// 서버 처리 완료 응답을 기다리는 블록 변경 요청 정보
struct PendingBlockRequest
{
	uint32_t seq = 0;
	int x = 0;
	int y = 0;
	int z = 0;
};

// 예측 반영된 좌표의 서버 확정 블록과 남은 대기 요청 수
struct BlockSyncState
{
	BlockType confirmed = BlockType::AIR;
	uint32_t pendingCount = 0;
};

typedef struct NetClient
{
	SOCKET sock = INVALID_SOCKET;
	HANDLE recvThread = NULL;
	// 서버의 플레이어 ID별 원격 캐릭터와 보간 상태
	std::vector<Character*> remotes{ MAX_PLAYERS, nullptr };	// 내 캐릭터를 제외한 원격 플레이어 목록
	RemotePlayer remoteStates[MAX_PLAYERS];	// 원격 플레이어의 스냅샷 보간 버퍼
	uint32_t initialPacketsApplied = 0;	// 게임에 적용을 마친 초기 패킷 수
	uint32_t lastSnapshotTick = 0;		// 보간 시간의 기준이 되는 서버 틱
	ULONGLONG lastSnapshotTime = 0;		// 최신 스냅샷 처리 시각 (ms)
	bool hasSnapshot = false;			// 첫 스냅샷 처리 여부
	bool winsockStarted = false;		// Winsock 초기화 성공 여부 기록, 재접속 시 중복 초기화 방지

	std::queue<ReceivedPacket> packets;	// 게임 갱신에서 처리할 수신 패킷 목록
	CRITICAL_SECTION queueCS;			// 수신 스레드와 게임 갱신의 큐 동시 접근 방지
	bool queueCSInitialized = false;	// 연결 해제 시 임계 영역 정리 여부 확인
	std::atomic<bool> disconnected{};	// 게임 갱신에서 서버 연결 끊김 확인
	uint8_t playerId = MAX_PLAYERS;		// 원격 플레이어 처리에서 내 ID 구분
	HANDLE quitEvent = NULL;				// 종료 요청 (수동 리셋)
	HANDLE sendEvent = NULL;				// 송신 알림 (자동 리셋)
	CRITICAL_SECTION sendCS;
	bool sendCSInitialized = false;	// 연결 해제 시 송신 임계 영역 정리 여부 확인
	std::vector<char> sendBuf;

	//추가
	// 송신 버퍼에 마지막으로 등록한 내 상태. 다음 이동 패킷과 비교할 때 사용한다.
	PlayerState lastQueuedMove{};

	// 첫 등록 전에는 비교 대상이 없으므로 무조건 첫 상태를 등록한다.
	bool hasQueuedMove = false;
	std::deque<PendingBlockRequest> pendingBlockRequests;	// 전송 순서대로 보관하는 블록 변경 대기 큐
	std::map<std::tuple<int, int, int>, BlockSyncState> blockSyncStates;	// 예측 중인 좌표별 확정 블록과 대기 수
	uint32_t nextBlockSeq = 1;								// 다음 블록 변경 요청에 부여할 번호

	// ConnectThread에서 사용하는 접속 정보와 결과, 송신 스레드 핸들
	char connectIp[INET_ADDRSTRLEN]{};
	HANDLE connectThread = NULL;
	HANDLE connectDoneEvent = NULL;
	HANDLE sendThread = NULL;
	JoinResult joinResult;

	SOCKET pendingJoinSocket = INVALID_SOCKET;	// 입장 결과 승인 전 보관하는 소켓
	uint8_t pendingJoinPlayerId = MAX_PLAYERS;	// 입장 결과 승인 전 보관하는 내 ID
	bool closing = false;						// 연결 종료 요청 진행 여부

} NetClient;

// 서버 접속 결과와 송수신 관리 정보를 저장하는 전역 변수
static NetClient net{};

bool BeginConnect(const char* ipv4)
{
	// 진행 중이거나 정리되지 않은 접속 작업 유지
	if (net.connectThread != NULL || net.closing ||
		net.recvThread != NULL || net.sendThread != NULL || net.quitEvent != NULL)
		return false;
	if (ipv4 == nullptr || ipv4[0] == '\0' || strlen(ipv4) >= sizeof(net.connectIp) ||
		net.sock != INVALID_SOCKET || net.pendingJoinSocket != INVALID_SOCKET)
		return false;

	strcpy_s(net.connectIp, sizeof(net.connectIp), ipv4);
	net.quitEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
	if (net.quitEvent == NULL)
		return false;

	net.connectDoneEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
	if (net.connectDoneEvent == NULL) {
		CloseHandle(net.quitEvent);
		net.quitEvent = NULL;
		return false;
	}

	net.connectThread = CreateThread(NULL, 0, ConnectThread, &net, 0, NULL);
	if (net.connectThread == NULL) {
		CloseHandle(net.connectDoneEvent);
		net.connectDoneEvent = NULL;
		CloseHandle(net.quitEvent);
		net.quitEvent = NULL;
		return false;
	}
	return true;
}

bool TakeJoinResult(JoinResult& outResult)
{
	if (net.connectThread == NULL)
		return false;
	// 접속 스레드의 종료 여부를 대기 없이 확인
	if (WaitForSingleObject(net.connectThread, 0) != WAIT_OBJECT_0)
		return false;

	outResult = net.joinResult;
	// 입장 성공 시 초기 패킷 적용 수와 보간 시간 기준 초기화
	if (outResult.success) {
		net.initialPacketsApplied = 0;
		net.lastSnapshotTick = 0;
		net.lastSnapshotTime = 0;
		net.hasSnapshot = false;
		//추가
		// 새 접속의 첫 상태는 이전 접속의 마지막 상태와 같아도 서버에 알려야 한다.
		net.hasQueuedMove = false;
		net.pendingBlockRequests.clear();
		net.blockSyncStates.clear();
		net.nextBlockSeq = 1;
	}
	CloseHandle(net.connectThread);
	net.connectThread = NULL;
	CloseHandle(net.connectDoneEvent);
	net.connectDoneEvent = NULL;

	// 성공한 연결의 종료 이벤트는 송수신 스레드가 계속 사용
	if (!outResult.success) {
		CloseHandle(net.quitEvent);
		net.quitEvent = NULL;
	}
	return true;
}

DWORD WINAPI ConnectThread(LPVOID arg)
{
	NetClient* client = (NetClient*)arg;
	if (client == NULL)
		return 0;

	// 접속에 필요한 이벤트와 이전 연결 자원의 정리 여부 확인
	if (client->quitEvent == NULL || client->connectDoneEvent == NULL ||
		client->sock != INVALID_SOCKET || client->recvThread != NULL ||
		client->sendThread != NULL || client->sendEvent != NULL ||
		client->queueCSInitialized || client->sendCSInitialized ||
		client->pendingJoinSocket != INVALID_SOCKET) {
		client->joinResult = {};
		client->joinResult.errorMessage = "Connection is not ready";
		if (client->connectDoneEvent != NULL)
			SetEvent(client->connectDoneEvent);
		return 0;
	}

	client->disconnected = false;
	JoinResult result;
	SOCKET sock = INVALID_SOCKET;
	WSAEVENT socketEvent = WSA_INVALID_EVENT;
	const char* error = "Connection failed";

	// 각 단계에서 실패하면 아래의 공통 자원 정리로 이동
	do {
		DWORD quitStatus = WaitForSingleObject(client->quitEvent, 0);
		if (quitStatus != WAIT_TIMEOUT) {
			error = quitStatus == WAIT_OBJECT_0 ? "Connection cancelled" : "Cancel event failed";
			break;
		}

		// Winsock 초기화 및 재접속 시 중복 초기화 방지
		if (!client->winsockStarted) {
			WSADATA data{};
			if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
				error = "Winsock initialization failed";
				break;
			}
			client->winsockStarted = true;
		}

		// IPv4 형식 검사 및 서버 접속 주소 구성
		sockaddr_in address{};
		address.sin_family = AF_INET;
		address.sin_port = htons(SERVER_PORT);
		if (inet_pton(AF_INET, client->connectIp, &address.sin_addr) != 1) {
			error = "Invalid IPv4 address";
			break;
		}
		sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
		if (sock == INVALID_SOCKET)
			break;

		// 연결 이벤트 등록 및 소켓의 논블로킹 모드 전환
		socketEvent = WSACreateEvent();
		if (socketEvent == WSA_INVALID_EVENT ||
			WSAEventSelect(sock, socketEvent, FD_CONNECT) == SOCKET_ERROR)
			break;

		// 취소 이벤트를 먼저 두어 두 신호가 겹치면 취소 우선
		const HANDLE events[2] = { client->quitEvent, socketEvent };

		// TCP 연결 요청 및 최대 5초 동안 연결 결과 대기
		const ULONGLONG connectDeadline = GetTickCount64() + CONNECT_TIMEOUT_MS;
		bool connected = connect(sock, (const sockaddr*)&address, sizeof(address)) == 0;
		if (!connected && WSAGetLastError() != WSAEWOULDBLOCK)
			break;

		while (!connected) {
			quitStatus = WaitForSingleObject(client->quitEvent, 0);
			if (quitStatus != WAIT_TIMEOUT) {
				error = quitStatus == WAIT_OBJECT_0 ? "Connection cancelled" : "Cancel event failed";
				break;
			}
			const ULONGLONG now = GetTickCount64();
			if (now >= connectDeadline) {
				error = "Connection timed out";
				break;
			}

			const DWORD waitResult = WaitForMultipleObjects(2, events, FALSE, (DWORD)(connectDeadline - now));
			quitStatus = WaitForSingleObject(client->quitEvent, 0);
			if (quitStatus != WAIT_TIMEOUT) {
				error = quitStatus == WAIT_OBJECT_0 ? "Connection cancelled" : "Cancel event failed";
				break;
			}
			if (waitResult != WAIT_OBJECT_0 + 1) {
				error = waitResult == WAIT_TIMEOUT ? "Connection timed out" : "Socket event wait failed";
				break;
			}

			WSANETWORKEVENTS socketEvents{};
			if (WSAEnumNetworkEvents(sock, socketEvent, &socketEvents) == SOCKET_ERROR) {
				error = "Socket event read failed";
				break;
			}
			if (socketEvents.lNetworkEvents & FD_CONNECT) {
				connected = socketEvents.iErrorCode[FD_CONNECT_BIT] == 0;
				break;
			}
		}
		if (!connected)
			break;

		quitStatus = WaitForSingleObject(client->quitEvent, 0);
		if (quitStatus != WAIT_TIMEOUT) {
			error = quitStatus == WAIT_OBJECT_0 ? "Connection cancelled" : "Cancel event failed";
			break;
		}

		// TCP_NODELAY와 블로킹 송신 제한 시간 설정, 송수신 및 연결 종료 이벤트 등록
		BOOL nodelay = TRUE;
		DWORD sendTimeout = SEND_TIMEOUT_MS;
		if (setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char*)&nodelay, sizeof(nodelay)) == SOCKET_ERROR ||
			setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&sendTimeout, sizeof(sendTimeout)) == SOCKET_ERROR ||
			WSAEventSelect(sock, socketEvent, FD_READ | FD_WRITE | FD_CLOSE) == SOCKET_ERROR) {
			error = "Socket setup failed";
			break;
		}

		// CS_HELLO 전송부터 입장 응답 수신까지 10초 제한
		const ULONGLONG joinDeadline = GetTickCount64() + JOIN_TIMEOUT_MS;
		CS_HELLO_PACKET hello{};
		PacketHeader header{};
		char buffer[MAX_PACKET_SIZE];
		int sent = 0;
		int received = 0;
		int packetSize = sizeof(PacketHeader);
		bool responseComplete = false;

		while (!responseComplete) {
			quitStatus = WaitForSingleObject(client->quitEvent, 0);
			if (quitStatus != WAIT_TIMEOUT) {
				error = quitStatus == WAIT_OBJECT_0 ? "Connection cancelled" : "Cancel event failed";
				break;
			}
			if (GetTickCount64() >= joinDeadline) {
				error = "Join response timed out";
				break;
			}

			// 인사 패킷을 모두 보낸 뒤 응답을 수신, 일부만 처리되면 남은 바이트를 이어서 처리
			const bool sending = sent < (int)sizeof(hello);
			int bytes;
			if (sending)
				bytes = send(sock, (const char*)&hello + sent, (int)sizeof(hello) - sent, 0);
			else
				bytes = recv(sock, buffer + received, packetSize - received, 0);

			if (bytes > 0) {
				if (sending) {
					sent += bytes;
				}
				else {
					received += bytes;
					// 헤더로 승인과 거절을 구분하고, 해당 패킷 크기만큼만 수신
					if (received == (int)sizeof(PacketHeader)) {
						memcpy(&header, buffer, sizeof(header));
						if ((header.type != SC_JOIN_OK || header.size != sizeof(SC_JOIN_OK_PACKET)) &&
							(header.type != SC_JOIN_REJECT || header.size != sizeof(SC_JOIN_REJECT_PACKET))) {
							error = "Invalid join response";
							break;
						}
						packetSize = header.size;
					}
					responseComplete = received == packetSize;
				}
				continue;
			}
			if (bytes == 0 || WSAGetLastError() != WSAEWOULDBLOCK) {
				error = "Server connection closed during join";
				break;
			}

			// 송수신할 수 있을 때까지 소켓 이벤트와 취소 이벤트 대기
			const ULONGLONG now = GetTickCount64();
			if (now >= joinDeadline) {
				error = "Join response timed out";
				break;
			}
			const DWORD waitResult = WaitForMultipleObjects(2, events, FALSE, (DWORD)(joinDeadline - now));
			quitStatus = WaitForSingleObject(client->quitEvent, 0);
			if (quitStatus != WAIT_TIMEOUT) {
				error = quitStatus == WAIT_OBJECT_0 ? "Connection cancelled" : "Cancel event failed";
				break;
			}
			if (waitResult != WAIT_OBJECT_0 + 1) {
				error = waitResult == WAIT_TIMEOUT ? "Join response timed out" : "Socket event wait failed";
				break;
			}

			WSANETWORKEVENTS socketEvents{};
			if (WSAEnumNetworkEvents(sock, socketEvent, &socketEvents) == SOCKET_ERROR) {
				error = "Socket event read failed";
				break;
			}
		}
		if (!responseComplete)
			break;

		// 입장 거절 사유와 오류 문구 저장
		if (header.type == SC_JOIN_REJECT) {
			SC_JOIN_REJECT_PACKET reject{};
			memcpy(&reject, buffer, sizeof(reject));
			result.rejectReason = reject.reason;
			error = reject.reason == JOIN_REJECT_FULL ? "Server is full" :
				reject.reason == JOIN_REJECT_VERSION ? "Protocol version mismatch" : "Join rejected";
			break;
		}

		// 입장 승인 정보와 플레이어 ID, 틱 속도 검사
		SC_JOIN_OK_PACKET packet{};
		memcpy(&packet, buffer, sizeof(packet));
		if (packet.id >= MAX_PLAYERS || packet.tick_rate == 0) {
			error = "Invalid join response";
			break;
		}
		quitStatus = WaitForSingleObject(client->quitEvent, 0);
		if (quitStatus != WAIT_TIMEOUT) {
			error = quitStatus == WAIT_OBJECT_0 ? "Connection cancelled" : "Cancel event failed";
			break;
		}

		// 소켓 이벤트 등록 해제 및 블로킹 모드 복구
		u_long nonblocking = 0;
		if (WSAEventSelect(sock, NULL, 0) == SOCKET_ERROR ||
			ioctlsocket(sock, FIONBIO, &nonblocking) == SOCKET_ERROR) {
			error = "Socket setup failed";
			break;
		}
		WSACloseEvent(socketEvent);
		socketEvent = WSA_INVALID_EVENT;

		// 송수신 임계 영역과 송신 알림 이벤트 초기화
		error = "Network worker setup failed";
		if (!InitializeCriticalSectionAndSpinCount(&client->queueCS, 0))
			break;
		client->queueCSInitialized = true;
		if (!InitializeCriticalSectionAndSpinCount(&client->sendCS, 0))
			break;
		client->sendCSInitialized = true;
		client->sendEvent = CreateEvent(NULL, FALSE, FALSE, NULL);
		if (client->sendEvent == NULL)
			break;
		client->sock = sock;
		client->playerId = packet.id;

		quitStatus = WaitForSingleObject(client->quitEvent, 0);
		if (quitStatus != WAIT_TIMEOUT) {
			error = quitStatus == WAIT_OBJECT_0 ? "Connection cancelled" : "Cancel event failed";
			break;
		}

		// 후속 패킷 수신과 버퍼 전송을 담당할 스레드 생성
		client->recvThread = CreateThread(NULL, 0, RecvThread, client, 0, NULL);
		if (client->recvThread == NULL)
			break;
		client->sendThread = CreateThread(NULL, 0, SendThread, client, 0, NULL);
		if (client->sendThread == NULL)
			break;

		// 송수신 시작 후에는 취소와 연결 끊김이 같은 종료 이벤트를 사용
		quitStatus = WaitForSingleObject(client->quitEvent, 0);
		if (quitStatus != WAIT_TIMEOUT) {
			error = quitStatus == WAIT_OBJECT_0 ? "Connection interrupted" : "Cancel event failed";
			break;
		}
		if (client->disconnected.load()) {
			error = "Connection interrupted";
			break;
		}

		// 메인 스레드에 전달할 입장 결과 저장
		result.success = true;
		result.playerId = packet.id;
		result.seed = packet.seed;
		result.tickRate = packet.tick_rate;
		result.initialPacketCount = packet.initial_packet_count;
		result.hasSavedPos = packet.has_saved_pos != 0;
		result.savedX = packet.saved_x;
		result.savedY = packet.saved_y;
		result.savedZ = packet.saved_z;
	} while (false);

	if (!result.success) {
		client->disconnected = true;
		SetEvent(client->quitEvent);

		// 생성된 스레드의 종료 확인 후 소켓과 공유 자원 정리
		HANDLE* threads[2] = { &client->recvThread, &client->sendThread };
		for (int i = 0; i < 2; ++i) {
			if (*threads[i] != NULL) {
				WaitForSingleObject(*threads[i], INFINITE);
				CloseHandle(*threads[i]);
				*threads[i] = NULL;
			}
		}
		if (sock != INVALID_SOCKET)
			closesocket(sock);
		client->sock = INVALID_SOCKET;
		client->playerId = MAX_PLAYERS;
		if (client->sendEvent != NULL) {
			CloseHandle(client->sendEvent);
			client->sendEvent = NULL;
		}
		if (client->sendCSInitialized) {
			DeleteCriticalSection(&client->sendCS);
			client->sendCSInitialized = false;
		}
		if (client->queueCSInitialized) {
			DeleteCriticalSection(&client->queueCS);
			client->queueCSInitialized = false;
		}
		std::queue<ReceivedPacket>().swap(client->packets);
		client->sendBuf.clear();
		result.errorMessage = error;
	}
	if (socketEvent != WSA_INVALID_EVENT)
		WSACloseEvent(socketEvent);

	// 결과 저장 후 완료 이벤트로 메인 스레드에 알림
	client->joinResult = result;
	SetEvent(client->connectDoneEvent);
	return 0;
}

DWORD WINAPI RecvThread(LPVOID arg)
{
	NetClient* client = (NetClient*)arg;

	if (client == NULL || client->sock == INVALID_SOCKET)
		return 0;

	const SOCKET sock = client->sock;
	const int BUF_SIZE = 4096;
	char buf[BUF_SIZE];
	int len = 0;

	bool receiving = true;
	while (receiving && (client->quitEvent == NULL ||
		WaitForSingleObject(client->quitEvent, 0) == WAIT_TIMEOUT))
	{
		fd_set readset;
		FD_ZERO(&readset);
		FD_SET(sock, &readset);
		timeval timeout = { 0, SELECT_TIMEOUT_MS * 1000 };
		const int ready = select(0, &readset, NULL, NULL, &timeout);
		if ((client->quitEvent != NULL && WaitForSingleObject(client->quitEvent, 0) != WAIT_TIMEOUT) ||
			ready == SOCKET_ERROR)
			break;
		if (ready == 0)
			continue;

		// 버퍼의 남은 공간에 서버 데이터 수신
		const int received = recv(sock, buf + len, BUF_SIZE - len, 0);
		if (received <= 0)
			break;
		len += received;

		while (client->quitEvent == NULL || WaitForSingleObject(client->quitEvent, 0) == WAIT_TIMEOUT)
		{
			// 완성된 패킷 추출, 아직 덜 받은 데이터는 다음 수신까지 보관
			ReceivedPacket packet{};
			const ExtractResult result = ExtractPacket(buf, len, packet.data);
			if (result == EXTRACT_INCOMPLETE)
				break;

			// 잘못된 패킷 크기 수신 시 끊김 표시 후 수신 종료
			if (result == EXTRACT_INVALID)
			{
				receiving = false;
				break;
			}

			// 임계 영역 안에서 수신 패킷을 큐에 복사
			EnterCriticalSection(&client->queueCS);
			client->packets.push(packet);
			LeaveCriticalSection(&client->queueCS);
		}
	}

	// 서버 종료 또는 수신 오류를 게임 갱신에 전달
	client->disconnected = true;
	if (client->quitEvent != NULL)
		SetEvent(client->quitEvent);

	return 0;
}

// 송신 버퍼 전송
DWORD WINAPI SendThread(LPVOID arg)
{
	NetClient* client = (NetClient*)arg;
	if (client == NULL || client->sock == INVALID_SOCKET ||
		client->quitEvent == NULL || client->sendEvent == NULL)
		return 0;

	const HANDLE events[] = { client->quitEvent, client->sendEvent };
	std::vector<char> buffer;
	ULONGLONG nextPing = GetTickCount64() + PING_INTERVAL_MS;
	while (true)
	{
		const ULONGLONG now = GetTickCount64();
		const DWORD timeout = now < nextPing ? static_cast<DWORD>(nextPing - now) : 0;
		const DWORD result = WaitForMultipleObjects(2, events, FALSE, timeout);
		if ((result != WAIT_OBJECT_0 + 1 && result != WAIT_TIMEOUT) ||
			WaitForSingleObject(client->quitEvent, 0) != WAIT_TIMEOUT)
			break;

		EnterCriticalSection(&client->sendCS);
		buffer.swap(client->sendBuf);
		LeaveCriticalSection(&client->sendCS);

		// 1초마다 핑 추가
		if (GetTickCount64() >= nextPing)
		{
			CS_PING_PACKET ping{};
			const char* data = reinterpret_cast<const char*>(&ping);
			buffer.insert(buffer.end(), data, data + sizeof(ping));
			nextPing = GetTickCount64() + PING_INTERVAL_MS;
		}

		if (!buffer.empty() && !SendBuffer(client->sock, buffer.data(), static_cast<int>(buffer.size())))
			break;
		buffer.clear();
	}

	client->disconnected = true;
	SetEvent(client->quitEvent);
	return 0;
}

// 수신 패킷을 월드와 원격 플레이어에 반영
bool ProcessPackets(World* world)
{
	if (net.connectThread != NULL || net.sock == INVALID_SOCKET)
		return true;
	if (net.disconnected.load())
		return false;
	if (world == nullptr)
		return true;

	// 수신 큐를 지역 큐로 교환하고 잠금 밖에서 처리
	std::queue<ReceivedPacket> packets;
	EnterCriticalSection(&net.queueCS);
	packets.swap(net.packets);
	LeaveCriticalSection(&net.queueCS);

	// 플레이어 좌표와 각도의 유효성, 슬롯과 이동 모드 범위 검사
	auto isValidState = [](const PlayerState& state) {
		return std::isfinite(state.x) && std::isfinite(state.y) && std::isfinite(state.z) &&
			std::isfinite(state.yaw) && std::isfinite(state.pitch) &&
			state.pitch >= -89.0f && state.pitch <= 89.0f &&
			state.block_kind < 9 && state.flags <= 2;
	};

	bool packetError = false;
	while (!packets.empty()) {
		ReceivedPacket received = packets.front();
		packets.pop();
		PacketHeader header{};
		memcpy(&header, received.data, sizeof(header));

		const bool initialPacket = net.initialPacketsApplied < net.joinResult.initialPacketCount;
		// 초기 동기화 중 블록 변경과 플레이어 추가 패킷만 허용
		if (initialPacket && header.type != SC_BLOCK_CHANGE && header.type != SC_ADD_PLAYER) {
			packetError = true;
			break;
		}

		switch (header.type) {
		case SC_ADD_PLAYER: {
			if (header.size != sizeof(SC_ADD_PLAYER_PACKET)) {
				packetError = true;
				break;
			}
			SC_ADD_PLAYER_PACKET packet{};
			memcpy(&packet, received.data, sizeof(packet));
			if (packet.id >= MAX_PLAYERS || packet.has_moved > 1) {
				packetError = true;
				break;
			}
			if (packet.has_moved != 0 && !isValidState(packet.state)) {
				packetError = true;
				break;
			}
			if (packet.id == net.playerId) {
				if (initialPacket)
					packetError = true;
				break;
			}

			// 해당 ID에 아직 없는 원격 캐릭터 생성
			if (net.remotes[packet.id] == nullptr) {
				net.remotes[packet.id] = new Character(world);
				net.remotes[packet.id]->Init();
			}
			// has_moved가 설정된 경우 서버의 최초 상태 적용
			if (packet.has_moved != 0) {
				Character* remote = net.remotes[packet.id];
				const PlayerState& state = packet.state;
				remote->ApplyRemoteState(glm::vec3(state.x, state.y, state.z),
					state.yaw, state.pitch, state.block_kind, state.flags);
			}
			break;
		}
		case SC_REMOVE_PLAYER: {
			if (header.size != sizeof(SC_REMOVE_PLAYER_PACKET)) {
				packetError = true;
				break;
			}
			SC_REMOVE_PLAYER_PACKET packet{};
			memcpy(&packet, received.data, sizeof(packet));
			if (packet.id >= MAX_PLAYERS) {
				packetError = true;
				break;
			}
			if (packet.id == net.playerId)
				break;

			// 퇴장한 캐릭터와 해당 ID의 보간 기록 삭제
			delete net.remotes[packet.id];
			net.remotes[packet.id] = nullptr;
			net.remoteStates[packet.id] = RemotePlayer{};
			break;
		}
		case SC_SNAPSHOT: {
			if (header.size < SNAPSHOT_BASE_SIZE || header.size > sizeof(SC_SNAPSHOT_PACKET)) {
				packetError = true;
				break;
			}
			SC_SNAPSHOT_PACKET packet{};
			memcpy(&packet, received.data, header.size);
			if (packet.count > MAX_PLAYERS - 1 ||
				header.size != SNAPSHOT_BASE_SIZE + packet.count * sizeof(SnapshotEntry)) {
				packetError = true;
				break;
			}
			// 보간 버퍼에 저장하기 전 모든 플레이어 상태 검사
			for (int i = 0; i < packet.count; ++i) {
				const SnapshotEntry& entry = packet.players[i];
				if (entry.id >= MAX_PLAYERS || !isValidState(entry.state)) {
					packetError = true;
					break;
				}
			}
			if (packetError)
				break;
			// ID별 보간 버퍼에 서버 틱과 플레이어 상태 저장
			for (int i = 0; i < packet.count; ++i) {
				const SnapshotEntry& entry = packet.players[i];
				if (entry.id != net.playerId && net.remotes[entry.id] != nullptr)
					net.remoteStates[entry.id].Push(packet.tick, entry.state);
			}
			// 최신 스냅샷의 틱과 시각으로 보간 시간 기준 갱신
			if (!net.hasSnapshot || packet.tick > net.lastSnapshotTick) {
				net.lastSnapshotTick = packet.tick;
				net.lastSnapshotTime = GetTickCount64();
				net.hasSnapshot = true;
			}
			break;
		}
		case SC_BLOCK_CHANGE: {
			if (header.size != sizeof(SC_BLOCK_CHANGE_PACKET)) {
				packetError = true;
				break;
			}
			SC_BLOCK_CHANGE_PACKET packet{};
			memcpy(&packet, received.data, sizeof(packet));
			const int minCoord = -(WORLD_MAX - 1) * ChunkWidth;
			const int maxCoord = WORLD_MAX * ChunkWidth;
			if (packet.x < minCoord || packet.x >= maxCoord ||
				packet.z < minCoord || packet.z >= maxCoord ||
				packet.y < 0 || packet.y >= ChunkHeight || packet.block_type > BlockType::BRICK) {
				packetError = true;
				break;
			}
			const BlockType serverType = static_cast<BlockType>(packet.block_type);
			const auto stateIt = net.blockSyncStates.find(std::make_tuple(packet.x, packet.y, packet.z));
			// 대기 요청이 남아 있는 좌표는 확정 값만 갱신하고 없는 좌표는 월드에 반영
			if (stateIt != net.blockSyncStates.end())
				stateIt->second.confirmed = serverType;
			else
				world->SetBlock(packet.x, packet.y, packet.z, serverType, false);
			break;
		}
		case SC_BLOCK_ACK: {
			if (header.size != sizeof(SC_BLOCK_ACK_PACKET)) {
				packetError = true;
				break;
			}
			SC_BLOCK_ACK_PACKET packet{};
			memcpy(&packet, received.data, sizeof(packet));
			if (net.pendingBlockRequests.empty() || net.pendingBlockRequests.front().seq != packet.seq) {
				packetError = true;
				break;
			}
			const PendingBlockRequest completed = net.pendingBlockRequests.front();
			net.pendingBlockRequests.pop_front();

			const auto stateIt = net.blockSyncStates.find(
				std::make_tuple(completed.x, completed.y, completed.z));
			if (stateIt == net.blockSyncStates.end() || stateIt->second.pendingCount == 0) {
				packetError = true;
				break;
			}
			// 해당 좌표의 대기 요청이 모두 끝나면 서버 확정 블록으로 보정
			if (--stateIt->second.pendingCount == 0) {
				world->SetBlock(completed.x, completed.y, completed.z, stateIt->second.confirmed, false);
				net.blockSyncStates.erase(stateIt);
			}
			break;
		}
		default:
			packetError = true;
			break;
		}

		if (packetError)
			break;

		// 처리를 마친 초기 패킷만 적용 개수에 포함
		if (initialPacket)
			++net.initialPacketsApplied;
	}

	// 이번 수신 묶음에서 변경된 청크의 메시를 한 번씩 갱신
	world->UpdateChangedMeshes();

	// 패킷 오류를 연결 끊김으로 표시하고 송수신 종료 요청
	if (packetError) {
		net.disconnected = true;
		if (net.quitEvent != NULL)
			SetEvent(net.quitEvent);
		return false;
	}
	return !net.disconnected.load();
}

uint32_t InitialPacketsApplied()
{
	return net.initialPacketsApplied;
}

void RequestDisconnect()
{
	// 진행 중인 접속이나 연결 자원이 없으면 요청 생략
	if (net.connectThread == NULL && net.recvThread == NULL && net.sendThread == NULL &&
		net.sock == INVALID_SOCKET && net.quitEvent == NULL)
		return;

	net.closing = true;
	net.disconnected = true;
	if (net.quitEvent != NULL)
		SetEvent(net.quitEvent);
}

bool FinishDisconnect()
{
	if (!net.closing)
		return true;

	// 접속 스레드 종료를 먼저 확인한 뒤 송수신 스레드 종료 여부를 대기 없이 확인
	HANDLE* threads[] = { &net.connectThread, &net.recvThread, &net.sendThread };
	for (HANDLE* thread : threads) {
		if (*thread != NULL && WaitForSingleObject(*thread, 0) != WAIT_OBJECT_0)
			return false;
	}

	// 종료된 스레드와 이벤트 핸들, 소켓, 임계 영역 정리
	HANDLE* handles[] = {
		&net.connectThread, &net.connectDoneEvent,
		&net.recvThread, &net.sendThread,
		&net.sendEvent, &net.quitEvent
	};
	for (HANDLE* handle : handles) {
		if (*handle != NULL) {
			CloseHandle(*handle);
			*handle = NULL;
		}
	}
	if (net.sock != INVALID_SOCKET) {
		closesocket(net.sock);
		net.sock = INVALID_SOCKET;
	}
	if (net.sendCSInitialized) {
		DeleteCriticalSection(&net.sendCS);
		net.sendCSInitialized = false;
	}
	if (net.queueCSInitialized) {
		DeleteCriticalSection(&net.queueCS);
		net.queueCSInitialized = false;
	}

	// 수신 큐, 송신 버퍼, 원격 플레이어와 연결 상태 초기화
	std::queue<ReceivedPacket>().swap(net.packets);
	net.sendBuf.clear();
	net.pendingBlockRequests.clear();
	net.blockSyncStates.clear();
	net.nextBlockSeq = 1;
	for (int i = 0; i < MAX_PLAYERS; ++i) {
		delete net.remotes[i];
		net.remotes[i] = nullptr;
		net.remoteStates[i] = RemotePlayer{};
	}
	net.playerId = MAX_PLAYERS;
	net.initialPacketsApplied = 0;
	net.lastSnapshotTick = 0;
	net.lastSnapshotTime = 0;
	net.hasSnapshot = false;
	net.disconnected = false;
	net.joinResult = {};
	net.closing = false;
	return true;
}

const std::vector<Character*>& Remotes()
{
	return net.remotes;
}

void UpdateRemotes()
{
	// 갱신할 수 있는 상태인지 확인
	if (!net.hasSnapshot ||
		net.disconnected.load() ||
		net.joinResult.tickRate == 0)
	{
		return;
	}

	// lastSnapshotTime과 동일한 시간 기준을 사용한다.
	// 마지막 스냅샷 처리 후 경과 시간 계산
	const ULONGLONG now = GetTickCount64();

	const double elapsedSeconds =
		static_cast<double>(now - net.lastSnapshotTime) / 1000.0;

	// 현재 서버 틱 계산
	// 마지막 스냡샷 + 경과 시간 * 서버 속도
	const double estimatedServerTick =
		static_cast<double>(net.lastSnapshotTick) +
		elapsedSeconds * static_cast<double>(net.joinResult.tickRate);

	// HTML 설계: 서버보다 2틱 이전 상태를 표시한다.
	// 20 TPS에서는 100ms에 해당한다.
	const double renderTick = estimatedServerTick - 2.0;


	for (int id = 0; id < MAX_PLAYERS; ++id)
	{
		if (id == net.playerId)
			continue;

		// 원격 플레이어 마다 보간된 상태를 구함
		Character* remote = net.remotes[id];

		if (remote == nullptr)
			continue;

		PlayerState state{};

		if (!net.remoteStates[id].Sample(renderTick, state))
			continue;

		// 계산한 상태를 캐릭터에 적용
		remote->ApplyRemoteState(
			glm::vec3(state.x, state.y, state.z),
			state.yaw,
			state.pitch,
			state.block_kind,
			state.flags
		);
	}
}

// 내 플레이어의 위치, 시선, 든 블록 정보를 서버로 전송
void SendMove(const Character* player)
{
	// 기존 호출도 송신 큐를 거쳐 SendThread에서 전송한다.
	QueueMove(player);
}

// 이동·블록 패킷의 바이트를 송신 버퍼에 복사하고 SendThread를 깨운다.
// 메인 스레드에서 호출하며, true는 버퍼 등록과 이벤트 통지가 성공했다는 뜻이다.
static bool QueuePacketBytes(const void* packet, std::size_t size)
{
	// 접속 스레드가 자원을 준비 중이거나 종료 정리가 시작됐으면 등록하지 않는다.
	// 접속 스레드가 사용하는 자원을 읽기 전에 connectThread부터 확인한다.
	if (net.connectThread != NULL || net.closing ||
		net.disconnected.load() || net.sock == INVALID_SOCKET ||
		net.sendThread == NULL || !net.sendCSInitialized ||
		net.sendEvent == NULL || net.quitEvent == NULL)
	{
		return false;
	}

	// 대기 시간 0으로 종료 이벤트를 확인한다.
	// WAIT_TIMEOUT이면 아직 종료 신호가 없으므로 등록을 계속한다.
	if (WaitForSingleObject(net.quitEvent, 0) != WAIT_TIMEOUT)
		return false;

	const char* bytes = static_cast<const char*>(packet);

	// SendThread도 sendBuf를 가져가므로 복사하는 동안만 잠근다.
	// 호출자가 만든 지역 패킷은 함수가 끝나면 사라지지만, 복사한 바이트는 남는다.
	EnterCriticalSection(&net.sendCS);
	try {
		net.sendBuf.insert(net.sendBuf.end(), bytes, bytes + size);
	}
	catch (...) {
		// vector 확장 중 예외가 나도 임계영역이 잠긴 채 남지 않게 한다.
		LeaveCriticalSection(&net.sendCS);
		throw;
	}
	LeaveCriticalSection(&net.sendCS);

	// 버퍼 등록을 마친 뒤 SendThread에 알린다.
	// SendThread는 버퍼를 가져와 임계영역 밖에서 소켓으로 전송한다.
	if (!SetEvent(net.sendEvent)) {
		net.disconnected = true;
		SetEvent(net.quitEvent);
		return false;
	}

	return true;
}

// 내 캐릭터의 현재 상태를 수집하고, 마지막 등록 상태와 달라졌을 때만 큐에 넣는다.
void QueueMove(const Character* player)
{
	if (player == nullptr)
		return;

	CS_MOVE_PLAYER_PACKET packet{};
	PlayerState& s = packet.state;

	// 위치는 캐릭터의 발 위치, 시선은 카메라의 각도를 사용한다.
	s.x = player->Position.x;
	s.y = player->Position.y;
	s.z = player->Position.z;
	s.yaw = player->camera.Yaw;
	s.pitch = player->camera.Pitch;

	// 패킷에 넣기 전에 좌표·각도와 슬롯·이동 모드의 유효 범위를 확인한다.
	const int mode = player->GetMoveState();
	if (!std::isfinite(s.x) || !std::isfinite(s.y) ||
		!std::isfinite(s.z) || !std::isfinite(s.yaw) ||
		!std::isfinite(s.pitch) || s.pitch < -89.0f || s.pitch > 89.0f ||
		player->block_kind < 0 || player->block_kind >= 9 ||
		mode < 0 || mode > 2)
	{
		return;
	}

	// 이동 패킷의 block_kind에는 손에 든 슬롯 번호(0~8)가 들어간다.
	s.block_kind = static_cast<uint8_t>(player->block_kind);
	s.flags = static_cast<uint8_t>(mode);

	// 제자리에 있어도 시선·슬롯·이동 모드가 바뀌면 서버에 알려야 한다.
	// 그래서 위치만 비교하지 않고 패킷에 들어가는 모든 필드를 비교한다.
	const PlayerState& prev = net.lastQueuedMove;
	if (net.hasQueuedMove &&
		s.x == prev.x && s.y == prev.y && s.z == prev.z &&
		s.yaw == prev.yaw && s.pitch == prev.pitch &&
		s.block_kind == prev.block_kind && s.flags == prev.flags)
	{
		return;
	}

	// 등록에 성공했을 때만 비교 기준을 갱신한다.
	// 실패했다면 다음 호출에서 같은 상태를 다시 등록할 수 있다.
	if (QueuePacketBytes(&packet, sizeof(packet))) {
		net.lastQueuedMove = s;
		net.hasQueuedMove = true;
	}
}

// 멀티플레이에서 블록 변경을 로컬 월드에 선반영하고 송신 버퍼에 등록 후 처리 여부 반환
bool QueueBlockChange(World* world, int x, int y, int z, uint8_t blockType)
{
	// 멀티플레이 연결 상태가 아니면 로컬 월드에서 바로 변경하도록 false 반환
	if (net.sock == INVALID_SOCKET || net.closing)
		return false;

	// 기존 수신 처리와 같은 월드 좌표 범위를 사용한다. 상한은 포함하지 않는다.
	const int minCoord = -(WORLD_MAX - 1) * ChunkWidth;
	const int maxCoord = WORLD_MAX * ChunkWidth;

	if (world == nullptr ||
		x < minCoord || x >= maxCoord ||
		z < minCoord || z >= maxCoord ||
		y < 0 || y >= ChunkHeight ||
		blockType > BlockType::BRICK)
	{
		return true;
	}

	// 예측 전 청크에 저장된 현재 블록 조회
	const int localX = (x % ChunkWidth + ChunkWidth) % ChunkWidth;
	const int localZ = (z % ChunkWidth + ChunkWidth) % ChunkWidth;
	const auto chunkIt = world->chunks.find({ (x - localX) / ChunkWidth, (z - localZ) / ChunkWidth });
	if (chunkIt == world->chunks.end())
		return true;

	const BlockType currentType = chunkIt->second->blocks[localX][y][localZ];

	CS_BLOCK_CHANGE_PACKET packet{};
	packet.x = x;
	packet.y = y;
	packet.z = z;
	packet.block_type = blockType;
	packet.seq = net.nextBlockSeq;

	// 송신 버퍼 등록에 성공한 요청만 대기 상태 기록 및 로컬 월드 선반영
	if (!QueuePacketBytes(&packet, sizeof(packet)))
		return true;

	++net.nextBlockSeq;
	const auto pos = std::make_tuple(x, y, z);
	auto stateIt = net.blockSyncStates.find(pos);
	if (stateIt == net.blockSyncStates.end()) {
		BlockSyncState syncState{};
		syncState.confirmed = currentType;
		syncState.pendingCount = 1;
		net.blockSyncStates.emplace(pos, syncState);
	}
	else {
		++stateIt->second.pendingCount;
	}
	net.pendingBlockRequests.push_back({ packet.seq, x, y, z });

	world->SetBlock(x, y, z, static_cast<BlockType>(blockType), true);
	return true;
}

bool ConnectServer(const char* ipv4, uint8_t& outPlayerId, int& outSeed, HANDLE cancelEvent)
{
	// 서버 주소가 없거나 이미 연결된 경우 접속 요청 거절
	if (ipv4 == nullptr || net.sock != INVALID_SOCKET || net.recvThread != NULL ||
		net.pendingJoinSocket != INVALID_SOCKET)
		return false;

	if (cancelEvent != NULL && WaitForSingleObject(cancelEvent, 0) == WAIT_OBJECT_0)
		return false;

	// IPv4 입력값 확인 및 서버 포트를 포함한 접속 주소 구성
	sockaddr_in address{};
	address.sin_family = AF_INET;
	address.sin_port = htons(SERVER_PORT);
	if (inet_pton(AF_INET, ipv4, &address.sin_addr) != 1)
		return false;

	// Winsock 초기화
	if (!net.winsockStarted) {
		WSADATA data{};
		if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
			return false;
		net.winsockStarted = true;
	}

	// TCP 소켓 생성
	const SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (sock == INVALID_SOCKET)
		return false;

	const WSAEVENT socketEvent = WSACreateEvent();
	if (socketEvent == WSA_INVALID_EVENT ||
		WSAEventSelect(sock, socketEvent, FD_CONNECT) == SOCKET_ERROR) {
		closesocket(sock);
		if (socketEvent != WSA_INVALID_EVENT)
			WSACloseEvent(socketEvent);
		return false;
	}

	const HANDLE events[] = { socketEvent, cancelEvent };
	const DWORD eventCount = cancelEvent == NULL ? 1 : 2;

	// 서버에 TCP 연결 요청
	bool connected = connect(sock, (const sockaddr*)&address, sizeof(address)) == 0;
	if (!connected && WSAGetLastError() == WSAEWOULDBLOCK &&
		WaitForMultipleObjects(eventCount, events, FALSE, INFINITE) == WAIT_OBJECT_0) {
		WSANETWORKEVENTS socketEvents{};
		connected = WSAEnumNetworkEvents(sock, socketEvent, &socketEvents) == 0 &&
			(socketEvents.lNetworkEvents & FD_CONNECT) &&
			socketEvents.iErrorCode[FD_CONNECT_BIT] == 0;
	}

	// 작은 패킷의 전송 지연을 줄이기 위한 TCP_NODELAY 설정
	BOOL nodelay = TRUE;
	SC_JOIN_OK_PACKET packet{};
	const int packetSize = sizeof(packet);
	int received = 0;

	if (connected &&
		WSAEventSelect(sock, socketEvent, FD_READ | FD_CLOSE) == 0 &&
		setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char*)&nodelay, sizeof(nodelay)) == 0) {
		// 서버 입장 제한 시간 10초 적용
		const ULONGLONG deadline = GetTickCount64() + 10000;
		while (received < packetSize) {
			const ULONGLONG now = GetTickCount64();
			if (now >= deadline)
				break;

			const int bytes = recv(sock, (char*)&packet + received, packetSize - received, 0);
			if (bytes > 0) {
				received += bytes;
				continue;
			}
			if (bytes == 0 || WSAGetLastError() != WSAEWOULDBLOCK)
				break;

			WSANETWORKEVENTS socketEvents{};
			if (WaitForMultipleObjects(eventCount, events, FALSE, (DWORD)(deadline - now)) != WAIT_OBJECT_0 ||
				WSAEnumNetworkEvents(sock, socketEvent, &socketEvents) == SOCKET_ERROR)
				break;
		}
	}

	// 입장 허가 패킷을 확인한 뒤 수신 스레드에서 쓰는 블로킹 모드로 복구
	u_long nonblocking = 0;
	const bool joined = received == packetSize && packet.header.type == SC_JOIN_OK &&
		packet.header.size == packetSize && packet.id < MAX_PLAYERS &&
		(cancelEvent == NULL || WaitForSingleObject(cancelEvent, 0) == WAIT_TIMEOUT) &&
		WSAEventSelect(sock, NULL, 0) == 0 &&
		ioctlsocket(sock, FIONBIO, &nonblocking) == 0;

	if (!joined)
		closesocket(sock);
	WSACloseEvent(socketEvent);
	if (!joined)
		return false;

	// 서버 입장 결과 보관
	net.pendingJoinSocket = sock;
	net.pendingJoinPlayerId = packet.id;
	if (cancelEvent == NULL && !FinishServerJoin(true))
		return false;

	outPlayerId = packet.id;
	outSeed = packet.seed;
	return true;
}

bool FinishServerJoin(bool acceptJoin)
{
	if (net.pendingJoinSocket == INVALID_SOCKET)
		return false;

	const SOCKET sock = net.pendingJoinSocket;
	net.pendingJoinSocket = INVALID_SOCKET;
	if (!acceptJoin) {
		closesocket(sock);
		return false;
	}

	// 임계 영역 초기화
	if (!InitializeCriticalSectionAndSpinCount(&net.queueCS, 0)) {
		closesocket(sock);
		return false;
	}
	net.queueCSInitialized = true;

	// 수신 스레드에서 사용할 소켓과 연결 상태 준비
	net.sock = sock;
	net.playerId = net.pendingJoinPlayerId;
	net.disconnected = false;

	// 서버의 후속 패킷을 받을 수신 스레드 생성
	net.recvThread = CreateThread(NULL, 0, RecvThread, &net, 0, NULL);
	if (net.recvThread == NULL) {
		// 스레드 생성 실패 시 이번 접속의 소켓과 임계 영역 정리
		closesocket(sock);
		net.sock = INVALID_SOCKET;
		net.playerId = MAX_PLAYERS;
		DeleteCriticalSection(&net.queueCS);
		net.queueCSInitialized = false;
		return false;
	}

	return true;
}

