#include "world.h"
#include "../chunk/chunk.h"
#include "../character/character.h"


World::World() { }

World::World(int seed) 
{
	this->seed = seed;
	perlin.reseed(seed);
	//player = Character(this);
}

World::~World()
{
	// 실제 청크를 소유하는 chunks에서만 삭제한다.
	for (const auto& entry : chunks)
	{
		delete entry.second;
	}
}

void World::GenerateWorld()
{
	activeChunks.clear();
	for (int x = -ViewDistance; x <= ViewDistance; ++x)
	{
		for (int z = -ViewDistance; z <= ViewDistance; ++z)
		{
			CreateNewChunk(x, z);
			activeChunks.push_back(chunks.find({ x, z })->second);
		}
	}
}

void World::CreateNewChunk(int x, int z)
{
	const std::pair<int, int> chunkPos{ x, z };

	// 이미 만들어진 청크는 다시 생성하지 않는다.
	if (chunks.find(chunkPos) != chunks.end())
		return;

	Chunk* newChunk = new Chunk(x, z, this);
	newChunk->SetTerrainHeight();
	newChunk->PopulateVoxelMap();

	// 기본 지형 생성 후, 서버에서 받은 변경을 덮어쓴다.
	auto pending = pendingBlocks.find(chunkPos);
	if (pending != pendingBlocks.end())
	{
		for (const auto& entry : pending->second)
		{
			const int localX = std::get<0>(entry.first);
			const int y = std::get<1>(entry.first);
			const int localZ = std::get<2>(entry.first);

			newChunk->blocks[localX][y][localZ] = entry.second;
		}

		pendingBlocks.erase(pending);
	}

	// 이웃 청크가 새 청크의 blocks를 조회할 수 있게 먼저 등록한다.
	chunks.emplace(chunkPos, newChunk);

	// 변경된 blocks를 기준으로 메시를 만든다.
	newChunk->ChangeMeshData();

	// 새 청크 생성으로 달라진 이웃 청크의 경계면도 갱신한다.
	auto refreshNeighbor = [this](int cx, int cz)
		{
			auto neighbor = chunks.find({ cx, cz });
			if (neighbor != chunks.end())
				neighbor->second->ChangeMeshData();
		};

	refreshNeighbor(x - 1, z);
	refreshNeighbor(x + 1, z);
	refreshNeighbor(x, z - 1);
	refreshNeighbor(x, z + 1);
}

bool World::IsBlockInWorld(int world_x, int world_y, int world_z)
{
	if (world_x < -(WORLD_MAX - 1) * ChunkWidth || world_x > WORLD_MAX * ChunkWidth)
		return false;
	if (world_y < 0 || world_y >= ChunkHeight)
		return false;
	if (world_z < -(WORLD_MAX - 1) * ChunkWidth || world_z > WORLD_MAX * ChunkWidth)
		return false;

	return true;
}

BlockType World::GetBlockType(int x, int y, int z)
{
	if (!IsBlockInWorld(x, y, z))
		return BlockType::AIR;

	int terrainHeight;
	std::pair<int, int> chunkPos = GetChunkPosFromWorldPos(glm::vec3(x, y, z));

	if (chunks.find({ chunkPos.first, chunkPos.second }) == chunks.end()) {
		terrainHeight = GetTerrainHeight(x, z);
	}
	else {
		Chunk* chunk = chunks.find({ chunkPos.first, chunkPos.second })->second;
		std::pair<int, int> blockPos = GetBlockPosFromWorldPos(glm::vec3(x, y, z));
		terrainHeight = chunk->terrainHeight[blockPos.first][blockPos.second];
	}

	
	if (y < terrainHeight - 5) {
		return BlockType::STONE;
	}
	else if (y <= terrainHeight) {
		return BlockType::GRASS;
	}
	else {
		return BlockType::AIR;
	}
}

std::pair<int, int> World::GetChunkPosFromWorldPos(glm::vec3 pos)
{
	return {
		static_cast<int>(std::floor(pos.x / ChunkWidth)),
		static_cast<int>(std::floor(pos.z / ChunkWidth))
	};
}

std::pair<int, int> World::GetBlockPosFromWorldPos(glm::vec3 pos)
{
	int x = static_cast<int>(std::floor(pos.x));
	int z = static_cast<int>(std::floor(pos.z));
	return { (x % ChunkWidth + ChunkWidth) % ChunkWidth, (z % ChunkWidth + ChunkWidth) % ChunkWidth };
}

void World::Update()
{
	std::pair<int, int> pos = GetChunkPosFromWorldPos(currentPlayerPos);

	if (pos != GetChunkPosFromWorldPos(prevPlayerPos)) {
		activeChunks.clear();
		int minX = pos.first - ViewDistance;
		int maxX = pos.first + ViewDistance;
		int minZ = pos.second - ViewDistance;
		int maxZ = pos.second + ViewDistance;
		for (int x = minX; x <= maxX; ++x)
		{
			for (int z = minZ; z <= maxZ; ++z)
			{
				// in view distance
				if ((pos.first - x) * (pos.first - x) + (pos.second - z) * (pos.second - z) <= ViewDistance * ViewDistance + 10) {
					// can not find chunk
					if (chunks.find({ x, z }) == chunks.end()) {
						// check world max
						if (x > -WORLD_MAX && x < WORLD_MAX && z > -WORLD_MAX && z < WORLD_MAX) {
							CreateNewChunk(x, z);
							activeChunks.push_back(chunks.find({ x, z })->second);
						}
					}
					// can find chunk
					else {
						activeChunks.push_back(chunks.find({ x, z })->second);
					}
				}
			}
		}
	}
	
	prevPlayerPos = currentPlayerPos;
}

void World::SetPlayerPos(glm::vec3 pos)
{
	currentPlayerPos = pos;
}

int World::GetTerrainHeight(int x, int z)
{
	float noise = perlin.octave2D_01(x * 0.001, z * 0.001, 8);
	return static_cast<int>(ChunkHeight / 4 + noise * 80);
}

// 스폰 열의 높이 y에 캐릭터(키 2칸)가 설 수 있는지 검사
static bool CanStandAt(const Chunk* chunk, int x, int y, int z)
{
	if (y < 1 || y > ChunkHeight)
		return false;
	if (chunk->blocks[x][y - 1][z] == BlockType::AIR)
		return false;
	if (y < ChunkHeight && chunk->blocks[x][y][z] != BlockType::AIR)
		return false;
	if (y + 1 < ChunkHeight && chunk->blocks[x][y + 1][z] != BlockType::AIR)
		return false;
	return true;
}

glm::vec3 World::GetStartPos()
{
	const int spawnX = ChunkWidth / 2;
	const int spawnZ = ChunkWidth / 2;
	Chunk* startChunk = chunks.find({ 0, 0 })->second;

	int baseY = startChunk->terrainHeight[spawnX][spawnZ] + 1;
	if (baseY < 1)
		baseY = 1;
	if (baseY > ChunkHeight)
		baseY = ChunkHeight;

	// 원래 지형 바닥이 파여 있으면 아래에서 먼저 설 수 있는 바닥 탐색
	if (startChunk->blocks[spawnX][baseY - 1][spawnZ] == BlockType::AIR) {
		for (int y = baseY - 1; y >= 1; --y) {
			if (CanStandAt(startChunk, spawnX, y, spawnZ))
				return glm::vec3(static_cast<float>(spawnX) + 0.5f, static_cast<float>(y), static_cast<float>(spawnZ) + 0.5f);
		}
	}

	// 원래 지형 높이부터 위로 올라가며 가장 먼저 설 수 있는 공간 탐색
	for (int y = baseY; y <= ChunkHeight; ++y) {
		if (CanStandAt(startChunk, spawnX, y, spawnZ))
			return glm::vec3(static_cast<float>(spawnX) + 0.5f, static_cast<float>(y), static_cast<float>(spawnZ) + 0.5f);
	}

	// 설 수 있는 바닥이 없으면 기본 지형 높이 반환
	return glm::vec3(static_cast<float>(spawnX) + 0.5f, static_cast<float>(baseY), static_cast<float>(spawnZ) + 0.5f);
}

void World::Init()
{
	skybox.Init();
}

int World::WorldPosIsSolid(glm::vec3 pos)
{
	int x = static_cast<int>(std::floor(pos.x));
	int y = static_cast<int>(std::floor(pos.y));
	int z = static_cast<int>(std::floor(pos.z));

	if (!IsBlockInWorld(x, y, z))
		return 0; // AIR

	std::pair<int, int> chunkPos = GetChunkPosFromWorldPos(pos);

	// can not find chunk
	if (chunks.find({ chunkPos.first, chunkPos.second }) == chunks.end()) {
		return 0; // AIR
	}
	else {	// can find chunk
		Chunk* chunk = chunks.find({ chunkPos.first, chunkPos.second })->second;
		std::pair<int, int> blockPos = GetBlockPosFromWorldPos(pos);
		BlockType blocktype = chunk->blocks[blockPos.first][y][blockPos.second];
		if (blocktype == BlockType::AIR) {
			return 0; // AIR
		}
		else {
			return 2; // SOLID
		}
	}
}

void World::SetBlock(int x, int y, int z, BlockType type, bool updateMesh)
{
	// 청크 -19~19, 월드 좌표 -304~319, 높이 0~127
	const int minCoord = -(WORLD_MAX - 1) * ChunkWidth;
	const int maxCoord = WORLD_MAX * ChunkWidth; // 상한은 포함하지 않음

	if (x < minCoord || x >= maxCoord ||
		z < minCoord || z >= maxCoord ||
		y < 0 || y >= ChunkHeight)
	{
		return;
	}

	// 현재 BlockType은 AIR부터 BRICK까지 연속된 값이다.
	if (type < BlockType::AIR || type > BlockType::BRICK)
		return;

	// 음수 좌표도 청크 내부 좌표가 0~15가 되도록 계산한다.
	const int localX = (x % ChunkWidth + ChunkWidth) % ChunkWidth;
	const int localZ = (z % ChunkWidth + ChunkWidth) % ChunkWidth;
	const int chunkX = (x - localX) / ChunkWidth;
	const int chunkZ = (z - localZ) / ChunkWidth;

	const std::pair<int, int> chunkPos{ chunkX, chunkZ };
	auto it = chunks.find(chunkPos);

	if (it == chunks.end())
	{
		// 같은 칸이 여러 번 변경되면 마지막 값만 보관한다.
		pendingBlocks[chunkPos][std::make_tuple(localX, y, localZ)] = type;
		return;
	}

	Chunk* chunk = it->second;

	// 이미 같은 블록이면 메시를 다시 만들지 않는다.
	if (chunk->blocks[localX][y][localZ] == type)
		return;

	chunk->blocks[localX][y][localZ] = type;
	changedChunks.insert(chunk);

	// 경계 블록 변경으로 메시 갱신이 필요한 이웃 청크 등록
	auto markNeighbor = [this](int cx, int cz)
		{
			auto neighbor = chunks.find({ cx, cz });
			if (neighbor != chunks.end())
				changedChunks.insert(neighbor->second);
		};

	if (localX == 0)
		markNeighbor(chunkX - 1, chunkZ);

	if (localX == ChunkWidth - 1)
		markNeighbor(chunkX + 1, chunkZ);

	if (localZ == 0)
		markNeighbor(chunkX, chunkZ - 1);

	if (localZ == ChunkWidth - 1)
		markNeighbor(chunkX, chunkZ + 1);

	if (updateMesh)
		UpdateChangedMeshes();
}

void World::UpdateChangedMeshes()
{
	for (Chunk* chunk : changedChunks)
		chunk->ChangeMeshData();
	changedChunks.clear();
}