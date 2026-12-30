#pragma once

#include <vector>
#include <array>
#include "NavigationMesh.h"

class dtTileCache;
struct dtTileCacheAlloc;
struct dtTileCacheCompressor;
struct dtTileCacheMeshProcess;

class Obstacle;
class CrowdManager;
class CrowdAgent;

class DynamicNavigationMesh : public NavigationMesh {

	friend struct MeshProcess;
	struct TileCacheData;

public:
	DynamicNavigationMesh();
	~DynamicNavigationMesh() override;

	void OnRenderDebug();
	bool allocate();
	bool allocate(const NavBounds& boundingBox, unsigned int maxTiles) override;
	bool allocate(const NavBounds& boundingBox, unsigned int tilesX, unsigned int tilesZ);
	void releaseNavigationMesh() override;
	bool build() override;

	bool removeTile(const std::array<int, 2>& tile) override;
	bool addTile(const std::vector<unsigned char>& tileData) override;
	bool addTile(int x, int z);
	std::vector<unsigned char> getTileData(const std::array<int, 2>& tile) const override;
	std::vector<unsigned char> getTileData(int x, int z);

	void update(float dt);
	void wait();

	void writeTiles(std::vector<unsigned char>& dest, int x, int z) const;
	bool readTiles(const std::vector<unsigned char>& source);
	void releaseTileCache();

	void addObstacle(Obstacle* obstacle, bool force = true);
	void obstacleChanged(Obstacle* obstacle);
	void removeObstacle(Obstacle* obstacle, bool force = true);
	void addObstacles();
	void removeObstacles();
	bool isObstacleInTile(Obstacle* obstacle, const std::array<int, 2>& tile) const;

	const std::vector<CrowdAgent*>& getAgentsToReset() const;
	std::vector<CrowdAgent*>& agentsToReset();
	void setCrowdManager(CrowdManager* crowdManager);
	void setDrawObstacles(bool enable);
	bool getDrawObstacles() const;
	void initObstacles();

private:
	int buildTile(std::vector<NavGeometryInfo>& geometryList, int x, int z, TileCacheData* tiles);

	dtTileCache* m_tileCache;
	dtTileCacheAlloc* m_allocator;
	dtTileCacheCompressor* m_compressor;
	dtTileCacheMeshProcess* m_meshProcessor;

	CrowdManager* m_crowdManager;
	std::vector<CrowdAgent*> m_agentsToReset;
	std::vector<Obstacle*> m_obstacles;
	std::vector<std::array<int, 2>> m_tileQueue;
	std::vector<std::vector<unsigned char>> m_tileData;

	unsigned int m_maxObstacles;
	unsigned int m_maxLayers;
	unsigned int m_numTiles;

	bool m_drawObstacles;

	std::vector<NavVec3> m_buildOffMeshVerts;
	std::vector<float> m_buildOffMeshRadii;
	std::vector<unsigned short> m_buildOffMeshFlags;
	std::vector<unsigned char> m_buildOffMeshAreas;
	std::vector<unsigned char> m_buildOffMeshDir;
};