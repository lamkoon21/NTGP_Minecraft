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

typedef struct ReceivedPacket
{
	char data[MAX_PACKET_SIZE];
} ReceivedPacket;

struct PendingBlockRequest
{
	uint32_t seq = 0;
	int x = 0;
	int y = 0;
	int z = 0;
};

// 예측 중인 좌표의 서버 확정 블록과 남은 대기 요청 수
struct BlockSyncState
{
	BlockType confirmed = BlockType::AIR;
	uint32_t pendingCount = 0;
};

typedef struct NetClient
{
	SOCKET sock = INVALID_SOCKET;
	HANDLE recvThread = NULL;
	std::vector<Character*> remotes;
	std::vector<RemotePlayer> remoteStates;
	uint32_t initialPacketsApplied = 0;
	bool winsockStarted = false;

	std::queue<ReceivedPacket> packets;
	CRITICAL_SECTION queueCS;
	bool queueCSInitialized = false;
	std::atomic<bool> disconnected{};
	uint8_t playerId = INVALID_PLAYER_ID;
	HANDLE quitEvent = NULL; // 수동 리셋 종료 이벤트
	HANDLE sendEvent = NULL; // 자동 리셋 송신 알림 이벤트
	CRITICAL_SECTION sendCS;
	bool sendCSInitialized = false;
	std::vector<char> sendBuf;

	PlayerState lastQueuedMove{};
	bool hasQueuedMove = false;
	std::deque<PendingBlockRequest> pendingBlockRequests;
	std::map<std::tuple<int, int, int>, BlockSyncState> blockSyncStates;
	uint32_t nextBlockSeq = 1;

	char connectIp[INET_ADDRSTRLEN]{};
	HANDLE connectThread = NULL;
	HANDLE connectDoneEvent = NULL;
	HANDLE sendThread = NULL;
	JoinResult joinResult;
	bool closing = false;
} NetClient;

static NetClient net{};

bool BeginConnect(const char* ipv4)
{
	if (net.connectThread != NULL || net.closing ||
		net.recvThread != NULL || net.sendThread != NULL || net.quitEvent != NULL)
		return false;
	if (ipv4 == nullptr || ipv4[0] == '\0' || strlen(ipv4) >= sizeof(net.connectIp) ||
		net.sock != INVALID_SOCKET)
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
	if (WaitForSingleObject(net.connectThread, 0) != WAIT_OBJECT_0)
		return false;

	outResult = net.joinResult;
	if (outResult.success) {
		net.initialPacketsApplied = 0;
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

	if (client->quitEvent == NULL || client->connectDoneEvent == NULL ||
		client->sock != INVALID_SOCKET || client->recvThread != NULL ||
		client->sendThread != NULL || client->sendEvent != NULL ||
		client->queueCSInitialized || client->sendCSInitialized) {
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

	do {
		DWORD quitStatus = WaitForSingleObject(client->quitEvent, 0);
		if (quitStatus != WAIT_TIMEOUT) {
			error = quitStatus == WAIT_OBJECT_0 ? "Connection cancelled" : "Cancel event failed";
			break;
		}

		if (!client->winsockStarted) {
			WSADATA data{};
			if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
				error = "Winsock initialization failed";
				break;
			}
			client->winsockStarted = true;
		}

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

		socketEvent = WSACreateEvent();
		if (socketEvent == WSA_INVALID_EVENT ||
			WSAEventSelect(sock, socketEvent, FD_CONNECT) == SOCKET_ERROR)
			break;

		// 취소 이벤트를 먼저 배치해 동시 신호 시 취소 우선
		const HANDLE events[2] = { client->quitEvent, socketEvent };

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

		BOOL nodelay = TRUE;
		if (setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, (const char*)&nodelay, sizeof(nodelay)) == SOCKET_ERROR ||
			WSAEventSelect(sock, socketEvent, FD_READ | FD_WRITE | FD_CLOSE) == SOCKET_ERROR) {
			error = "Socket setup failed";
			break;
		}

		// CS_HELLO 전송부터 입장 응답 수신까지 제한 시간 적용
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
					// 뒤따르는 초기 패킷을 남기기 위해 입장 응답 크기만큼만 수신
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

		if (header.type == SC_JOIN_REJECT) {
			SC_JOIN_REJECT_PACKET reject{};
			memcpy(&reject, buffer, sizeof(reject));
			result.rejectReason = reject.reason;
			error = reject.reason == JOIN_REJECT_FULL ? "Server is full" :
				reject.reason == JOIN_REJECT_VERSION ? "Protocol version mismatch" : "Join rejected";
			break;
		}

		SC_JOIN_OK_PACKET packet{};
		memcpy(&packet, buffer, sizeof(packet));
		if (packet.id == INVALID_PLAYER_ID || packet.tick_rate == 0) {
			error = "Invalid join response";
			break;
		}
		quitStatus = WaitForSingleObject(client->quitEvent, 0);
		if (quitStatus != WAIT_TIMEOUT) {
			error = quitStatus == WAIT_OBJECT_0 ? "Connection cancelled" : "Cancel event failed";
			break;
		}

		// 접속용 소켓 이벤트 등록 해제 (논블로킹 유지)
		if (WSAEventSelect(sock, NULL, 0) == SOCKET_ERROR) {
			error = "Socket setup failed";
			break;
		}
		WSACloseEvent(socketEvent);
		socketEvent = WSA_INVALID_EVENT;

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

		client->recvThread = CreateThread(NULL, 0, RecvThread, client, 0, NULL);
		if (client->recvThread == NULL)
			break;
		client->sendThread = CreateThread(NULL, 0, SendThread, client, 0, NULL);
		if (client->sendThread == NULL)
			break;

		quitStatus = WaitForSingleObject(client->quitEvent, 0);
		if (quitStatus != WAIT_TIMEOUT) {
			error = quitStatus == WAIT_OBJECT_0 ? "Connection interrupted" : "Cancel event failed";
			break;
		}
		if (client->disconnected.load()) {
			error = "Connection interrupted";
			break;
		}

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
		client->playerId = INVALID_PLAYER_ID;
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

		const int received = recv(sock, buf + len, BUF_SIZE - len, 0);
		if (received == SOCKET_ERROR && WSAGetLastError() == WSAEWOULDBLOCK)
			continue;
		if (received <= 0)
			break;
		len += received;

		while (client->quitEvent == NULL || WaitForSingleObject(client->quitEvent, 0) == WAIT_TIMEOUT)
		{
			ReceivedPacket packet{};
			const ExtractResult result = ExtractPacket(buf, len, packet.data);
			if (result == EXTRACT_INCOMPLETE)
				break;

			if (result == EXTRACT_INVALID)
			{
				receiving = false;
				break;
			}

			EnterCriticalSection(&client->queueCS);
			client->packets.push(packet);
			LeaveCriticalSection(&client->queueCS);
		}
	}

	client->disconnected = true;
	if (client->quitEvent != NULL)
		SetEvent(client->quitEvent);

	return 0;
}

static bool SendNonBlocking(SOCKET sock, HANDLE quitEvent, const char* data, int len)
{
	int sent = 0;
	ULONGLONG deadline = GetTickCount64() + SEND_TIMEOUT_MS;
	while (sent < len)
	{
		if (WaitForSingleObject(quitEvent, 0) != WAIT_TIMEOUT || GetTickCount64() >= deadline)
			return false;

		const int bytes = send(sock, data + sent, len - sent, 0);
		if (bytes > 0)
		{
			sent += bytes;
			deadline = GetTickCount64() + SEND_TIMEOUT_MS;
			continue;
		}
		if (bytes == 0 || WSAGetLastError() != WSAEWOULDBLOCK)
			return false;

		fd_set writeset;
		FD_ZERO(&writeset);
		FD_SET(sock, &writeset);
		timeval timeout = { 0, SELECT_TIMEOUT_MS * 1000 };
		if (select(0, NULL, &writeset, NULL, &timeout) == SOCKET_ERROR)
			return false;
	}
	return true;
}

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

		if (GetTickCount64() >= nextPing)
		{
			CS_PING_PACKET ping{};
			const char* data = reinterpret_cast<const char*>(&ping);
			buffer.insert(buffer.end(), data, data + sizeof(ping));
			nextPing = GetTickCount64() + PING_INTERVAL_MS;
		}

		if (!buffer.empty() &&
			!SendNonBlocking(client->sock, client->quitEvent, buffer.data(), static_cast<int>(buffer.size())))
			break;
		buffer.clear();
	}

	client->disconnected = true;
	SetEvent(client->quitEvent);
	return 0;
}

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

	auto isValidState = [](const PlayerState& state) {
		return std::isfinite(state.x) && std::isfinite(state.y) && std::isfinite(state.z) &&
			std::isfinite(state.yaw) && std::isfinite(state.pitch) &&
			std::abs(state.x) <= 10000.0f && std::abs(state.z) <= 10000.0f &&
			state.y >= -200.0f && state.y <= 10000.0f &&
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
			if (packet.id == INVALID_PLAYER_ID || packet.has_moved > 1) {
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

			if (packet.id >= net.remotes.size()) {
				net.remotes.resize(packet.id + 1, nullptr);
				net.remoteStates.resize(packet.id + 1);
			}
			if (net.remotes[packet.id] == nullptr) {
				net.remotes[packet.id] = new Character(world);
				net.remotes[packet.id]->Init();
			}
			// has_moved가 설정된 경우 서버의 최초 상태 적용
			if (packet.has_moved != 0) {
				Character* remote = net.remotes[packet.id];
				const PlayerState& state = packet.state;
				remote->ApplyRemoteState(glm::vec3(state.x, state.y, state.z),
					state.yaw, state.pitch, state.block_kind, state.flags, state.swing_seq);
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
			if (packet.id == INVALID_PLAYER_ID) {
				packetError = true;
				break;
			}
			if (packet.id == net.playerId || packet.id >= net.remotes.size())
				break;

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
			if (packet.count > MAX_SNAPSHOT_PLAYERS ||
				header.size != SNAPSHOT_BASE_SIZE + packet.count * sizeof(SnapshotEntry)) {
				packetError = true;
				break;
			}
			for (int i = 0; i < packet.count; ++i) {
				const SnapshotEntry& entry = packet.players[i];
				if (entry.id == INVALID_PLAYER_ID || !isValidState(entry.state)) {
					packetError = true;
					break;
				}
			}
			if (packetError)
				break;
			for (int i = 0; i < packet.count; ++i) {
				const SnapshotEntry& entry = packet.players[i];
				if (entry.id != net.playerId && entry.id < net.remotes.size() && net.remotes[entry.id] != nullptr)
					net.remoteStates[entry.id].Push(packet.tick, entry.state);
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

	world->UpdateChangedMeshes();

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

	HANDLE* threads[] = { &net.connectThread, &net.recvThread, &net.sendThread };
	for (HANDLE* thread : threads) {
		if (*thread != NULL && WaitForSingleObject(*thread, 0) != WAIT_OBJECT_0)
			return false;
	}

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

	std::queue<ReceivedPacket>().swap(net.packets);
	net.sendBuf.clear();
	net.pendingBlockRequests.clear();
	net.blockSyncStates.clear();
	net.nextBlockSeq = 1;
	for (Character* remote : net.remotes)
		delete remote;
	net.remotes.clear();
	net.remoteStates.clear();
	net.playerId = INVALID_PLAYER_ID;
	net.initialPacketsApplied = 0;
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
	if (net.disconnected.load())
		return;

	for (std::size_t id = 0; id < net.remotes.size(); ++id)
	{
		if (id == net.playerId)
			continue;

		Character* remote = net.remotes[id];
		if (remote == nullptr)
			continue;

		PlayerState state{};
		if (!net.remoteStates[id].Step(state))
			continue;

		remote->ApplyRemoteState(
			glm::vec3(state.x, state.y, state.z),
			state.yaw,
			state.pitch,
			state.block_kind,
			state.flags,
			state.swing_seq
		);
	}
}

// 패킷 바이트를 송신 버퍼에 추가하고 송신 스레드 알림
static bool QueuePacketBytes(const void* packet, std::size_t size)
{
	if (net.connectThread != NULL || net.closing ||
		net.disconnected.load() || net.sock == INVALID_SOCKET ||
		net.sendThread == NULL || !net.sendCSInitialized ||
		net.sendEvent == NULL || net.quitEvent == NULL)
	{
		return false;
	}

	if (WaitForSingleObject(net.quitEvent, 0) != WAIT_TIMEOUT)
		return false;

	const char* bytes = static_cast<const char*>(packet);

	EnterCriticalSection(&net.sendCS);
	try {
		net.sendBuf.insert(net.sendBuf.end(), bytes, bytes + size);
	}
	catch (...) {
		LeaveCriticalSection(&net.sendCS);
		throw;
	}
	LeaveCriticalSection(&net.sendCS);

	if (!SetEvent(net.sendEvent)) {
		net.disconnected = true;
		SetEvent(net.quitEvent);
		return false;
	}

	return true;
}

void QueueMove(const Character* player)
{
	if (player == nullptr)
		return;

	CS_MOVE_PLAYER_PACKET packet{};
	PlayerState& s = packet.state;

	s.x = player->Position.x;
	s.y = player->Position.y;
	s.z = player->Position.z;
	s.yaw = player->camera.Yaw;
	s.pitch = player->camera.Pitch;

	const int mode = player->GetMoveState();
	if (!std::isfinite(s.x) || !std::isfinite(s.y) ||
		!std::isfinite(s.z) || !std::isfinite(s.yaw) ||
		!std::isfinite(s.pitch) || s.pitch < -89.0f || s.pitch > 89.0f ||
		player->block_kind < 0 || player->block_kind >= 9 ||
		mode < 0 || mode > 2)
	{
		return;
	}

	s.block_kind = static_cast<uint8_t>(player->block_kind);
	s.flags = static_cast<uint8_t>(mode);
	s.swing_seq = player->GetSwingSeq();

	const PlayerState& prev = net.lastQueuedMove;
	if (net.hasQueuedMove &&
		s.x == prev.x && s.y == prev.y && s.z == prev.z &&
		s.yaw == prev.yaw && s.pitch == prev.pitch &&
		s.block_kind == prev.block_kind && s.flags == prev.flags &&
		s.swing_seq == prev.swing_seq)
	{
		return;
	}

	if (QueuePacketBytes(&packet, sizeof(packet))) {
		net.lastQueuedMove = s;
		net.hasQueuedMove = true;
	}
}

bool QueueBlockChange(World* world, int x, int y, int z, uint8_t blockType)
{
	// 싱글플레이에서는 로컬 월드가 직접 처리하도록 false 반환
	if (net.sock == INVALID_SOCKET || net.closing)
		return false;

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

