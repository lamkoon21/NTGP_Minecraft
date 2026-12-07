#ifndef WORLD_H
#define WORLD_H


#include "glm/glm.hpp"
#include "../block/blocktype.h"
#include <map>
#include <vector>
#include <set>
#include "../PerlinNoise-master/PerlinNoise.hpp"
#include "../skybox/skybox.h"
#include <tuple>

class Chunk;
class Character;


const int ViewDistance = 5;
const int WORLD_MAX = 20;


class World
{
private:
	int seed;
	glm::vec3 prevPlayerPos = glm::vec3(0.0f);
	glm::vec3 currentPlayerPos = glm::vec3(0.0f);
	
	void CreateNewChunk(int x, int z);
	bool IsBlockInWorld(int world_x, int world_y, int world_z);
	// 미생성 청크의 대기 블록 변경 저장 (청크 좌표 -> 로컬 좌표별 최종 블록)
	std::map<std::pair<int, int>, 
		std::map<std::tuple<int, int, int>, 
		BlockType>> pendingBlocks;
	std::set<Chunk*> changedChunks;
public:
	std::map<std::pair<int, int>, Chunk*> chunks;
	std::vector<Chunk*> activeChunks;
	siv::PerlinNoise perlin;
	Skybox skybox;
	std::pair<int, int> GetChunkPosFromWorldPos(glm::vec3 pos);
	std::pair<int, int> GetBlockPosFromWorldPos(glm::vec3 pos);

	World();
	World(int seed);
	~World();

	void Init();
	void GenerateWorld();
	void Update();
	void SetPlayerPos(glm::vec3 pos);
	BlockType GetBlockType(int x, int y, int z);
	int GetTerrainHeight(int x, int z);
	glm::vec3 GetStartPos();
	int WorldPosIsSolid(glm::vec3 pos);
	// 월드 좌표가 속한 청크의 활성 상태 반환
	bool IsChunkActive(glm::vec3 pos);
	// updateMesh가 false이면 UpdateChangedMeshes() 호출까지 메시 갱신 보류
	void SetBlock(int x, int y, int z, BlockType type, bool updateMesh = true);
	void UpdateChangedMeshes();
};


#endif